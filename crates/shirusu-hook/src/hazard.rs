//! Per-thread hazard slots for Detour runtime references.
//!
//! A recorded call used to pay four atomic read-modify-write operations on
//! shared cache lines: the runtime `Arc` upgrade and drop, and the in-flight
//! counter's add and subtract. Each is a locked instruction even uncontended.
//! A thread that holds a hazard slot instead publishes the runtime it uses
//! with a plain store, under the asymmetric handshake of
//! [`shirusu_transport_win::asymmetric_fence_light`]:
//!
//! - entry: store the runtime pointer in the slot, light fence, then re-check
//!   the slot revision and the recording gate.
//! - reclaimer / shutdown: change the revision or the gate, heavy fence, then
//!   scan every slot.
//!
//! Either the entering thread sees the change and backs off, or the scan sees
//! its hazard. A published hazard therefore keeps the runtime allocated (the
//! slot defers freeing it) and counts as in flight (shutdown waits for it).
//! Threads without a slot (the table is full, or their thread-local cache is
//! gone) keep the `Arc` and counter path.
//!
//! The handshake is model-checked with store→load reordering in
//! `tla/AsymmetricHandshake.tla` (`HazardSafe`).
//!
//! Forced termination (review P0): a thread ended by `TerminateThread` inside
//! a Detour never clears its hazard. Each slot keeps its owner's
//! [`ThreadKey`] in an atomic (no lock: a thread terminated while claiming
//! must not leave one held, review 2026-11-16 P1); a scan that finds a hazard whose owner has terminated
//! withdraws it and frees the slot. That is safe because a terminated thread
//! never runs again, so it can no longer dereference the runtime. A hazard of
//! a live thread (even one suspended for ever) is always counted.

use std::sync::atomic::{AtomicPtr, AtomicU64, Ordering};

use shirusu_transport_win::ThreadKey;

use crate::runtime::HookRuntime;

/// Slots in the process. A thread holds one from its first cached Detour
/// entry until its thread-local runtime cache is destroyed.
pub(crate) const HAZARD_SLOTS: usize = 1024;

// Only FREE can be claimed. CLAIMED -> RETIRING reserves teardown, and
// RETIRING -> next FREE publishes completion. The last generation retires to
// EXHAUSTED forever instead of wrapping to a token a delayed scanner holds.
const PHASE_MASK: u64 = 3;
const FREE: u64 = 0;
const CLAIMED: u64 = 1;
const RETIRING: u64 = 2;

/// One thread's published runtime. Padded so threads do not share lines.
#[repr(align(128))]
pub(crate) struct HazardSlot {
    runtime: AtomicPtr<HookRuntime>,
    /// Monotonic claim generation and phase (low two bits). A scanner reserves
    /// exactly the claim it inspected, not a reusable OS thread key.
    claim_state: AtomicU64,
    /// The claiming thread's key bits (cold paths only). 0: unknown, the
    /// owner is treated as alive.
    owner: AtomicU64,
}

impl HazardSlot {
    const fn new() -> Self {
        Self {
            runtime: AtomicPtr::new(std::ptr::null_mut()),
            claim_state: AtomicU64::new(FREE),
            owner: AtomicU64::new(0),
        }
    }

    fn try_claim(&self) -> bool {
        let free = self.claim_state.load(Ordering::Relaxed);
        free & PHASE_MASK == FREE
            && self
                .claim_state
                .compare_exchange(free, free + CLAIMED, Ordering::AcqRel, Ordering::Relaxed)
                .is_ok()
    }

    /// Reserve precisely this claim before clearing anything. An old thread
    /// key can be recycled (including its truncated birth time), but the claim
    /// token cannot. Neither a claimant nor another scanner can enter while
    /// RETIRING is published.
    fn reserve_retirement(&self, token: u64) -> bool {
        token & PHASE_MASK == CLAIMED
            && self
                .claim_state
                .compare_exchange(
                    token,
                    token + (RETIRING - CLAIMED),
                    Ordering::AcqRel,
                    Ordering::Relaxed,
                )
                .is_ok()
    }

    /// Only the successful reservation holder calls this. Publishing FREE
    /// after clearing both fields orders the old claim's cleanup before the
    /// next claim. A scanner that acquires the new claim cannot read the old
    /// owner. If the scanner's token is old, its reservation CAS fails.
    fn finish_retirement(&self, token: u64) {
        self.owner.store(0, Ordering::Relaxed);
        self.runtime.store(std::ptr::null_mut(), Ordering::Release);
        let next = token.saturating_add(4 - CLAIMED);
        self.claim_state.store(next, Ordering::Release);
    }
}

static SLOTS: [HazardSlot; HAZARD_SLOTS] = [const { HazardSlot::new() }; HAZARD_SLOTS];

/// Claim a free slot for the calling thread (management path).
pub(crate) fn claim() -> Option<u32> {
    let index = SLOTS.iter().position(HazardSlot::try_claim)?;
    // Before the first publication: a scan that sees this thread's hazard
    // (after its heavy fence) finds its key. A key it misses reads as alive.
    let key = ThreadKey::current().map_or(0, ThreadKey::to_bits);
    SLOTS[index].owner.store(key, Ordering::Release);
    Some(index as u32)
}

/// Give a slot back. Its owner must not be publishing through it.
pub(crate) fn release(index: u32) {
    let slot = &SLOTS[index as usize];
    // Only the living owner may release, and it is no longer publishing.
    // Reserve before clearing, just as a reaper does. An unexpected failure
    // retains the slot rather than clearing a claim we did not reserve.
    let token = slot.claim_state.load(Ordering::Acquire);
    if slot.reserve_retirement(token) {
        slot.finish_retirement(token);
    }
}

/// Withdraw `slot`'s hazard and free the slot if its owner has terminated.
/// Returns whether it did.
#[cold]
fn reap_if_terminated(slot: &HazardSlot) -> bool {
    // Read the claim token BEFORE the owner identity. The acquire pairs with
    // the claim's publication, including the previous retirement's cleanup.
    let token = slot.claim_state.load(Ordering::Acquire);
    if token & PHASE_MASK != CLAIMED {
        return false;
    }
    let bits = slot.owner.load(Ordering::Acquire);
    if !ThreadKey::from_bits(bits).is_some_and(ThreadKey::has_terminated) {
        return false;
    }
    // The proof belongs to this exact claim. If the OS key was reused, or
    // another scanner already retired this claim, the token no longer matches.
    if !slot.reserve_retirement(token) {
        return false;
    }
    slot.finish_retirement(token);
    true
}

/// The runtime this thread's slot currently publishes (owner only).
#[inline(always)]
pub(crate) fn published(index: u32) -> *const HookRuntime {
    SLOTS[index as usize].runtime.load(Ordering::Relaxed)
}

/// Publish `rt` and order the store before the caller's re-checks.
#[inline(always)]
pub(crate) fn publish(index: u32, rt: *const HookRuntime) {
    SLOTS[index as usize]
        .runtime
        .store(rt as *mut HookRuntime, Ordering::Relaxed);
    shirusu_transport_win::asymmetric_fence_light();
}

/// Withdraw this thread's hazard (Release: its uses of the runtime happen
/// before a scan that no longer sees it).
#[inline(always)]
pub(crate) fn clear(index: u32) {
    SLOTS[index as usize]
        .runtime
        .store(std::ptr::null_mut(), Ordering::Release);
}

/// Slots that publish `rt`. The caller has already changed the revision or
/// the gate that entering threads re-check; the heavy fence makes every
/// hazard stored before their re-check visible here.
pub(crate) fn count(rt: *const HookRuntime) -> usize {
    shirusu_transport_win::asymmetric_fence_heavy();
    count_published(rt)
}

/// [`count`] without the heavy fence, for re-scans after one fenced scan.
/// Once the gate or revision changed and a fenced scan ran, every later entry
/// observes the change and withdraws, so only hazards already counted can
/// remain; their Release clears become visible to these Acquire loads. A
/// polling waiter therefore pays the process-wide fence once, not per poll
/// (review N2).
///
/// A hazard whose owner has terminated is withdrawn instead of counted (see
/// the module notes); a terminated thread can never dereference `rt` again.
pub(crate) fn count_published(rt: *const HookRuntime) -> usize {
    SLOTS
        .iter()
        .filter(|s| std::ptr::eq(s.runtime.load(Ordering::Acquire), rt) && !reap_if_terminated(s))
        .count()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn claimed_slots_are_distinct_and_reusable() {
        let a = claim().unwrap();
        let b = claim().unwrap();
        assert_ne!(a, b);
        release(a);
        release(b);
    }

    /// Review P0: a thread terminated with a published hazard (it skipped
    /// every destructor) no longer holds the runtime or its slot.
    #[test]
    fn terminated_owner_hazard_is_withdrawn() {
        const RT: usize = 0x1000; // compared, never dereferenced
        let rt = RT as *const HookRuntime;
        let index = std::thread::spawn(move || {
            let index = claim().unwrap();
            publish(index, RT as *const HookRuntime);
            index // exits without clear/release, as after TerminateThread
        })
        .join()
        .unwrap();
        assert_eq!(count(rt), 0, "a terminated thread's hazard was counted");
        assert_ne!(
            SLOTS[index as usize].runtime.load(Ordering::Acquire),
            rt.cast_mut()
        );
        // A live publisher is still counted.
        let live = claim().unwrap();
        publish(live, rt);
        assert_eq!(count(rt), 1);
        clear(live);
        release(live);
    }

    #[test]
    fn stale_scanner_cannot_retire_a_new_claim_with_the_same_key() {
        let slot = HazardSlot::new();
        let bits = ThreadKey::from_parts(4, 7).unwrap().to_bits();
        let rt = std::ptr::dangling_mut::<HookRuntime>();
        assert!(slot.try_claim());
        slot.owner.store(bits, Ordering::Release);
        slot.runtime.store(rt, Ordering::Release);
        // Both scanners inspected the old owner. One retires it before the
        // other runs its reservation CAS; the next owner has the same key.
        let stale = slot.claim_state.load(Ordering::Acquire);
        assert!(slot.reserve_retirement(stale));
        assert!(!slot.try_claim());
        slot.finish_retirement(stale);
        assert!(slot.try_claim());
        slot.owner.store(bits, Ordering::Release);
        slot.runtime.store(rt, Ordering::Release);
        let new = slot.claim_state.load(Ordering::Acquire);
        assert_ne!(stale, new);
        assert!(!slot.reserve_retirement(stale));
        assert_eq!(slot.claim_state.load(Ordering::Acquire), new);
        assert_eq!(slot.owner.load(Ordering::Acquire), bits);
        assert_eq!(slot.runtime.load(Ordering::Acquire), rt);
        // A fresh reservation still works; the stale one cannot win again.
        assert!(slot.reserve_retirement(new));
        assert!(!slot.reserve_retirement(stale));
        slot.finish_retirement(new);
        assert_eq!(slot.claim_state.load(Ordering::Acquire), 8);
    }

    /// Exhaustively replay all interleavings of two scanners' (inspect,
    /// lookup, reserve, finish) steps and one new owner's (claim, publish)
    /// steps, through the actual slot reservation methods. Lookup is a model
    /// of a proved-dead old owner or a live same-key new owner, not an OS
    /// lookup; the separate real-thread test below exercises that path.
    #[test]
    fn reused_key_generation_interleavings() {
        #[derive(Clone, Copy)]
        enum Scanner {
            First,
            Second,
        }

        impl Scanner {
            fn index(self) -> usize {
                match self {
                    Self::First => 0,
                    Self::Second => 1,
                }
            }
        }

        #[derive(Clone, Copy)]
        enum Step {
            Inspect(Scanner),
            Lookup(Scanner),
            Reserve(Scanner),
            Finish(Scanner),
            Claim,
            Publish,
        }

        const FIRST: [Step; 4] = [
            Step::Inspect(Scanner::First),
            Step::Lookup(Scanner::First),
            Step::Reserve(Scanner::First),
            Step::Finish(Scanner::First),
        ];
        const SECOND: [Step; 4] = [
            Step::Inspect(Scanner::Second),
            Step::Lookup(Scanner::Second),
            Step::Reserve(Scanner::Second),
            Step::Finish(Scanner::Second),
        ];
        const NEW_OWNER: [Step; 2] = [Step::Claim, Step::Publish];

        fn replay(schedule: &[Step]) -> bool {
            let slot = HazardSlot::new();
            let key = ThreadKey::from_parts(4, 7).unwrap().to_bits();
            let rt = std::ptr::dangling_mut::<HookRuntime>();
            assert!(slot.try_claim());
            slot.owner.store(key, Ordering::Release);
            slot.runtime.store(rt, Ordering::Release);
            let mut observed = [None; 2];
            let mut proved_dead = [false; 2];
            let mut reserved = [false; 2];
            let mut new_claim = None;
            let mut new_published = false;
            for &step in schedule {
                match step {
                    Step::Claim => {
                        // This ordering is feasible only if a scanner has
                        // completed retirement of the old claim.
                        if !slot.try_claim() {
                            return false;
                        }
                        new_claim = Some(slot.claim_state.load(Ordering::Acquire));
                    }
                    Step::Publish => {
                        slot.owner.store(key, Ordering::Release);
                        slot.runtime.store(rt, Ordering::Release);
                        new_published = true;
                    }
                    Step::Inspect(scanner) => {
                        let token = slot.claim_state.load(Ordering::Acquire);
                        if slot.runtime.load(Ordering::Acquire) == rt
                            && token & PHASE_MASK == CLAIMED
                            && slot.owner.load(Ordering::Acquire) == key
                        {
                            observed[scanner.index()] = Some(token);
                        }
                    }
                    Step::Lookup(scanner) => {
                        let i = scanner.index();
                        proved_dead[i] = observed[i].is_some() && new_claim.is_none();
                    }
                    Step::Reserve(scanner) => {
                        let i = scanner.index();
                        if proved_dead[i] {
                            reserved[i] = slot.reserve_retirement(observed[i].unwrap());
                        }
                    }
                    Step::Finish(scanner) => {
                        let i = scanner.index();
                        if reserved[i] {
                            slot.finish_retirement(observed[i].unwrap());
                        }
                    }
                }
                if let Some(new) = new_claim {
                    // A stale reservation must not even take the live
                    // claim's token, much less clear its publication.
                    assert_eq!(slot.claim_state.load(Ordering::Acquire), new);
                    if new_published {
                        assert_eq!(slot.owner.load(Ordering::Acquire), key);
                        assert_eq!(slot.runtime.load(Ordering::Acquire), rt);
                    }
                }
            }
            new_published
        }

        fn schedules(prefix: &mut Vec<Step>, remaining: [&[Step]; 3], counts: &mut (usize, usize)) {
            if remaining.iter().all(|steps| steps.is_empty()) {
                counts.0 += 1;
                counts.1 += usize::from(replay(prefix));
                return;
            }
            for (i, steps) in remaining.iter().enumerate() {
                if let Some((&step, rest)) = steps.split_first() {
                    let mut next = remaining;
                    next[i] = rest;
                    prefix.push(step);
                    schedules(prefix, next, counts);
                    prefix.pop();
                }
            }
        }

        let mut counts = (0, 0);
        schedules(&mut Vec::new(), [&FIRST, &SECOND, &NEW_OWNER], &mut counts);
        assert_eq!(counts, (3150, 310));
    }

    #[test]
    fn unknown_owner_is_not_retired() {
        let slot = HazardSlot::new();
        assert!(slot.try_claim());
        let rt = std::ptr::dangling_mut::<HookRuntime>();
        slot.runtime.store(rt, Ordering::Release);
        assert!(!reap_if_terminated(&slot));
        assert_eq!(slot.claim_state.load(Ordering::Acquire), CLAIMED);
        assert_eq!(slot.owner.load(Ordering::Acquire), 0);
        assert_eq!(slot.runtime.load(Ordering::Acquire), rt);
    }

    #[test]
    fn last_claim_generation_never_wraps() {
        let slot = HazardSlot::new();
        let last_free = !PHASE_MASK;
        slot.claim_state.store(last_free, Ordering::Relaxed);
        assert!(slot.try_claim());
        let last = last_free + CLAIMED;
        assert_eq!(slot.claim_state.load(Ordering::Acquire), last);
        assert!(!slot.reserve_retirement(CLAIMED));
        slot.owner.store(4, Ordering::Release);
        slot.runtime.store(std::ptr::dangling_mut(), Ordering::Release);
        assert!(slot.reserve_retirement(last));
        assert!(!slot.try_claim());
        slot.finish_retirement(last);
        assert_eq!(slot.claim_state.load(Ordering::Acquire), u64::MAX);
        assert_eq!(
            slot.claim_state.load(Ordering::Acquire) & PHASE_MASK,
            PHASE_MASK
        );
        assert_eq!(slot.owner.load(Ordering::Acquire), 0);
        assert!(slot.runtime.load(Ordering::Acquire).is_null());
        assert!(!slot.try_claim());
        assert!(!slot.reserve_retirement(last));
    }

    /// Only one scanner withdraws a terminated owner's publication.
    #[test]
    fn racing_scanners_withdraw_a_dead_hazard_once() {
        for _ in 0..20 {
            // Keep this slot private so another test cannot claim it between
            // two scans and legitimately cause a second withdrawal.
            let slot = HazardSlot::new();
            // Keep the OS thread object alive after join: the key's thread ID
            // must not be recycled by the newly created scanner threads.
            let owner_liveness = std::thread::scope(|scope| {
                scope
                    .spawn(|| {
                        let liveness = shirusu_transport_win::ThreadLiveness::current().unwrap();
                        assert!(slot.try_claim());
                        slot.owner
                            .store(ThreadKey::current().unwrap().to_bits(), Ordering::Release);
                        slot.runtime
                            .store(std::ptr::dangling_mut(), Ordering::Release);
                        liveness
                    })
                    .join()
                    .unwrap()
            });
            assert!(owner_liveness.has_terminated());
            #[cfg(windows)]
            {
                let key = ThreadKey::from_bits(slot.owner.load(Ordering::Acquire)).unwrap();
                assert!(matches!(
                    key.lookup(),
                    shirusu_transport_win::KeyLookup::Opened { signaled: true, .. }
                ));
            }
            let start = std::sync::Barrier::new(4);
            let withdrawn = std::thread::scope(|scope| {
                let scanners: Vec<_> = (0..4)
                    .map(|_| {
                        scope.spawn(|| {
                            start.wait();
                            usize::from(reap_if_terminated(&slot))
                        })
                    })
                    .collect();
                scanners
                    .into_iter()
                    .map(|t| t.join().unwrap())
                    .sum::<usize>()
            });
            assert_eq!(withdrawn, 1);
            assert!(slot.runtime.load(Ordering::Acquire).is_null());
            assert_eq!(slot.claim_state.load(Ordering::Acquire), 4);
            assert_eq!(slot.owner.load(Ordering::Acquire), 0);
            drop(owner_liveness);
        }
    }
}
