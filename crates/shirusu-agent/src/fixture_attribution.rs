//! Opt-in counters for the owned sustained-load fixture; not a trace feature.
//! Counts are readable only after the fixture has joined its measured workers.

use shirusu_transport::descriptor::EventKind;
use std::sync::atomic::{AtomicU64, AtomicU8, Ordering};

pub const API_IDS: [u32; 4] = [38, 72, 73, 17]; // GetCurrentProcessId, HeapAlloc, HeapFree, Sleep
pub const EVENT_COUNTERS: usize = API_IDS.len() * 2 * 3;
pub const COUNTERS: usize = EVENT_COUNTERS + 2;
const IDLE: u8 = 0;
const ACTIVE: u8 = 1;
const FROZEN: u8 = 2;
pub const UNAVAILABLE: u64 = u64::MAX; // outside the fixture's bounded operation count

#[derive(Clone, Copy)]
#[repr(usize)]
pub enum MissReason {
    NoThreadState,
    NoOwnerLiveness,
    AfterDetach,
}

struct Ledger {
    state: AtomicU8,
    counts: [AtomicU64; COUNTERS],
}

impl Ledger {
    const fn new() -> Self {
        Self {
            state: AtomicU8::new(IDLE),
            counts: [const { AtomicU64::new(0) }; COUNTERS],
        }
    }

    fn begin(&self) -> bool {
        self.state
            .compare_exchange(IDLE, ACTIVE, Ordering::AcqRel, Ordering::Relaxed)
            .is_ok()
    }

    fn finish(&self) -> bool {
        self.state
            .compare_exchange(ACTIVE, FROZEN, Ordering::AcqRel, Ordering::Relaxed)
            .is_ok()
    }

    // The fixture calls finish only after joining its worker threads. There
    // are no in-flight fixture increments when its snapshot is read.
    fn add(&self, index: usize) {
        if self.state.load(Ordering::Acquire) == ACTIVE {
            self.counts[index].fetch_add(1, Ordering::Relaxed);
        }
    }

    fn event(&self, api_id: u32, phase: EventKind, reason: MissReason) {
        let Some(api) = API_IDS.iter().position(|id| *id == api_id) else {
            return;
        };
        let phase = match phase {
            EventKind::CallEnter => 0,
            EventKind::CallLeave => 1,
            _ => return,
        };
        self.add(6 * api + 3 * phase + reason as usize);
    }

    fn get(&self, index: usize) -> u64 {
        if self.state.load(Ordering::Acquire) == FROZEN {
            self.counts.get(index).map_or(UNAVAILABLE, |counter| {
                counter.load(Ordering::Acquire)
            })
        } else {
            UNAVAILABLE
        }
    }
}

#[cfg(not(test))]
static LEDGER: Ledger = Ledger::new();
#[cfg(test)]
thread_local! {
    // The Agent unit suite creates other agents concurrently; their
    // unrelated registrations must not leak into the fixture's unit test.
    static LEDGER: Ledger = const { Ledger::new() };
}
const _: () = assert!(std::mem::size_of::<Ledger>() <= 224);

#[inline]
fn with_ledger<T>(f: impl FnOnce(&Ledger) -> T) -> T {
    #[cfg(not(test))]
    return f(&LEDGER);
    #[cfg(test)]
    LEDGER.with(f)
}

pub fn begin() -> bool {
    with_ledger(Ledger::begin)
}

pub fn finish() -> bool {
    with_ledger(Ledger::finish)
}

pub fn counter(index: usize) -> u64 {
    with_ledger(|ledger| ledger.get(index))
}

pub fn missed_event(api_id: u32, kind: EventKind, reason: MissReason) {
    with_ledger(|ledger| ledger.event(api_id, kind, reason));
}

pub fn unavailable_registration() {
    with_ledger(|ledger| ledger.add(EVENT_COUNTERS));
}

pub fn low_memory_skip() {
    with_ledger(|ledger| ledger.add(EVENT_COUNTERS + 1));
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn counts_only_fixed_phases_during_one_armed_interval() {
        let seen = Ledger::new();
        // No result before freeze, and disabled misses are not carried over.
        seen.event(38, EventKind::CallEnter, MissReason::NoThreadState);
        assert_eq!(seen.get(0), UNAVAILABLE);
        assert!(seen.begin());
        assert!(!seen.begin());
        seen.event(38, EventKind::CallEnter, MissReason::NoThreadState);
        seen.event(38, EventKind::CallLeave, MissReason::NoOwnerLiveness);
        seen.event(73, EventKind::CallLeave, MissReason::AfterDetach);
        seen.event(200, EventKind::CallEnter, MissReason::AfterDetach);
        seen.event(38, EventKind::CallCompleted, MissReason::NoThreadState);
        seen.add(EVENT_COUNTERS);
        seen.add(EVENT_COUNTERS + 1);
        assert_eq!(seen.get(0), UNAVAILABLE);
        assert!(seen.finish());
        assert!(!seen.finish());
        assert!(!seen.begin());
        seen.event(38, EventKind::CallEnter, MissReason::NoThreadState);
        let counters: Vec<_> = (0..COUNTERS).map(|i| seen.get(i)).collect();
        assert_eq!(counters.iter().sum::<u64>(), 5);
        for index in [0, 4, 17, EVENT_COUNTERS, EVENT_COUNTERS + 1] {
            assert_eq!(counters[index], 1);
        }
        assert_eq!(seen.get(COUNTERS), UNAVAILABLE);
    }

    #[test]
    fn production_ledger_shape_conserves_joined_workers() {
        let ledger = Ledger::new();
        assert!(ledger.begin());
        std::thread::scope(|scope| {
            for api in API_IDS {
                let ledger = &ledger;
                scope.spawn(move || {
                    for _ in 0..1024 {
                        ledger.event(api, EventKind::CallEnter, MissReason::NoThreadState);
                        ledger.event(api, EventKind::CallLeave, MissReason::NoThreadState);
                    }
                });
            }
        });
        assert!(ledger.finish());
        for (index, actual) in (0..COUNTERS).map(|i| (i, ledger.get(i))) {
            assert_eq!(actual, if index < EVENT_COUNTERS && index % 3 == 0 { 1024 } else { 0 });
        }
    }

    // Actual Agent paths (not a synthetic accounting wrapper): one delayed
    // managed adoption, two independent writer exclusions, expected skips
    // and an ordinary ring overflow.
    #[test]
    fn agent_misses_are_typed_once_without_counting_ring_loss_or_skips() {
        use crate::{Agent, RecordResult, Registration};
        use shirusu_transport::{
            context::{CallOrigin, HostMonitor, PublishGuard},
            descriptor::CaptureState,
            ring::{EventInput, RingReader, WriteOutcome, WriterPolicy},
            slot::SlotPool,
            RingConfig,
        };
        use shirusu_transport_win::ThreadKey;
        use std::sync::Arc;
        use std::time::Duration;

        let cfg = RingConfig::new(16, 512);
        let pool = Arc::new(SlotPool::new(1).with_ring_config(cfg));
        let agent = Agent::new(pool.clone(), cfg, Arc::new(HostMonitor::always_alive()))
            .with_registration(Registration::Managed);
        let tid = u64::from(ThreadKey::current().unwrap().id());
        let app = CallOrigin::Application;
        let enter = EventKind::CallEnter;
        let leave = EventKind::CallLeave;
        let record = |agent: &Agent, t, origin, api_id, call_id, kind| {
            agent.record(t, origin, EventInput {
                api_id,
                schema_id: 1,
                call_id,
                parent_call_id: 0,
                kind,
                capture_state: CaptureState::Captured,
                payload: b"x",
                global_order: 0,
            })
        };
        assert_eq!(record(&agent, tid, app, 38, 0, enter), RecordResult::NoSlot);
        assert!(begin());
        assert!(agent.thread_begin(tid).is_none());
        assert_eq!(record(&agent, tid, app, 38, 1, enter), RecordResult::NoSlot);
        assert_eq!(record(&agent, tid, app, 38, 1, leave), RecordResult::NoSlot);
        assert_eq!(record(&agent, tid, app, 73, 2, enter), RecordResult::NoSlot);
        assert_eq!(pool.missing_calls(), 5, "one unarmed miss + registration + three typed misses");
        assert_eq!(pool.free_count(), 1);
        assert_eq!(agent.serve_managed(|_, _| {}), 1);
        assert_eq!(pool.free_count(), 0);
        for (api, phase, call) in [(73, leave, 2), (72, enter, 3), (72, leave, 3)] {
            assert!(matches!(record(&agent, tid, app, api, call, phase), RecordResult::Written(WriteOutcome::Published { .. })));
        }
        let region = agent.thread_region(tid).unwrap();
        // SAFETY: only this test reads this successful Agent's Ring.
        let mut reader = unsafe { RingReader::new(region, cfg) }.unwrap();
        let recorded = reader.drain_all().events.into_iter()
            .map(|e| (e.descriptor.api_id, e.descriptor.kind_enum(), e.descriptor.call_id))
            .collect::<Vec<_>>();
        assert_eq!(recorded, [(73, Some(leave), 2), (72, Some(enter), 3), (72, Some(leave), 3)]);
        assert_eq!(record(&agent, tid, CallOrigin::AgentInternal, 38, 4, enter), RecordResult::SkippedAgentInternal);
        {
            let _guard = PublishGuard::enter();
            assert_eq!(record(&agent, tid, app, 38, 4, enter), RecordResult::SkippedAgentInternal);
        }

        let overflow = Agent::new(Arc::new(SlotPool::new(1)), cfg, Arc::new(HostMonitor::always_alive()))
            .with_policy(WriterPolicy { max_wait: Duration::ZERO, ..Default::default() });
        let mut saw_ring_drop = false;
        for call in 1..=32 {
            let observed = record(&overflow, 7, app, 38, call, enter);
            saw_ring_drop |= matches!(observed, RecordResult::Written(WriteOutcome::Dropped { .. }));
        }
        assert!(saw_ring_drop);
        assert!(overflow.thread_detach(7));
        assert_eq!(record(&overflow, 7, app, 38, 33, enter), RecordResult::AfterDetach);
        overflow.host_monitor().force_dead();
        assert_eq!(record(&overflow, 7, app, 38, 34, enter), RecordResult::PassthroughHostStopped);

        let unclaimed = Agent::new(Arc::new(SlotPool::new(1)), cfg, Arc::new(HostMonitor::always_alive()));
        crate::writer_cell::refuse_test_owner_liveness(true);
        let no_owner = record(&unclaimed, 8, app, 17, 1, leave);
        crate::writer_cell::refuse_test_owner_liveness(false);
        assert_eq!(no_owner, RecordResult::NoSlot);
        assert_eq!(unclaimed.pool().missing_calls(), 1);
        assert!(matches!(record(&unclaimed, 8, app, 17, 2, leave), RecordResult::Written(WriteOutcome::Published { .. })));

        // Untyped detour-only low-memory counter is separate by construction.
        low_memory_skip();
        assert!(finish());
        assert_eq!(record(&overflow, 7, app, 38, 35, enter), RecordResult::PassthroughHostStopped);
        assert_eq!(counter(COUNTERS), UNAVAILABLE);
        let totals: Vec<_> = (0..COUNTERS).map(counter).collect();
        for (index, count) in totals.into_iter().enumerate() {
            assert_eq!(count, u64::from([0, 2, 3, 12, 22, 24, 25].contains(&index)), "counter {index}");
        }
        for (api_index, api) in API_IDS.into_iter().take(3).enumerate() {
            for (phase_index, phase) in [enter, leave].into_iter().enumerate() {
                let actual = recorded.iter().filter(|(id, p, _)| *id == api && *p == Some(phase)).count();
                assert_eq!(actual as u64 + counter(6 * api_index + 3 * phase_index), 1,
                           "managed phase conservation for {api}/{phase:?}");
            }
        }
    }
}
