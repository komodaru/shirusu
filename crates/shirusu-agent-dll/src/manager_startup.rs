//! Registration manager startup barrier, used only by the dedicated init
//! thread outside Loader Lock. A spawned handle is not proof of service.
use shirusu_agent::Agent;
use shirusu_hook::runtime::HookRuntime;
use std::sync::mpsc::{Receiver, SyncSender};
use std::thread::Thread;
use std::time::Duration;

// The Host's existing init deadline is 30 s. Bound this additional startup
// handshake independently; never extend a Detour's per-request wait.
pub(super) const MANAGER_STARTUP_WAIT: Duration = Duration::from_secs(2);

/// The manager can serve pending identities before manager_running is set.
/// Signal only after the entire first pass returns, never merely on spawn.
pub(super) fn first_manager_pass(rt: &HookRuntime, ready: SyncSender<()>) -> usize {
    let served = rt.manage();
    let _ = ready.send(());
    served
}

/// Only the serialized init owner can publish the manager. Consume the
/// receiver even on timeout; a late worker can still poll and serve, but
/// cannot enable waits in this or a subsequent runtime after init returns.
pub(super) fn publish_ready_manager(
    agent: &Agent,
    thread: Thread,
    ready: Receiver<()>,
    timeout: Duration,
) -> bool {
    ready.recv_timeout(timeout).is_ok() && agent.set_manager_thread(thread)
}

#[cfg(test)]
mod tests {
    use super::*;
    use shirusu_agent::{cold_sidecar, ColdReason, RecordResult, Registration};
    use shirusu_transport::{
        context::HostMonitor, ring::RingReader, slot::SlotPool, RingConfig,
    };
    use shirusu_transport_win::ThreadKey;
    use std::sync::{atomic::{AtomicU64, Ordering}, mpsc, Arc};

    const CFG: RingConfig = RingConfig::new(512, 4096);

    fn runtime(session: u64) -> (Arc<HookRuntime>, &'static cold_sidecar::MappingWords) {
        let words = Box::leak(Box::new(std::array::from_fn(|_| AtomicU64::new(0))));
        cold_sidecar::initialize(words, session, 9);
        let a = Arc::new(Agent::new(
            Arc::new(SlotPool::new(2)), CFG, Arc::new(HostMonitor::always_alive()),
        ).with_registration(Registration::Managed).with_cold_diagnostic(Some(words)));
        (Arc::new(HookRuntime::new(a, Vec::new(), None)), words)
    }

    fn tid() -> u64 {
        u64::from(ThreadKey::current().unwrap().id())
    }

    fn receipts(words: &cold_sidecar::MappingWords) -> Vec<(u64, u64)> {
        let n = words[5].load(Ordering::Acquire) as usize;
        assert_eq!(words[6].load(Ordering::Acquire), 0);
        (0..n).map(|i| {
            let at = cold_sidecar::HEADER_WORDS + i * cold_sidecar::ROW_WORDS;
            assert_eq!(words[at].load(Ordering::Acquire), i as u64 + 1);
            (words[at + 1].load(Ordering::Relaxed), words[at + 3].load(Ordering::Relaxed))
        }).collect()
    }

    fn delayed_manager(
        rt: Arc<HookRuntime>,
    ) -> (mpsc::Sender<()>, Receiver<()>, std::thread::JoinHandle<usize>) {
        let (go_tx, go_rx) = mpsc::channel();
        let (ready_tx, ready_rx) = mpsc::sync_channel(1);
        let worker = std::thread::spawn(move || {
            let _guard = shirusu_hook::runtime::ReentrancyGuard::try_enter();
            go_rx.recv().unwrap();
            first_manager_pass(&rt, ready_tx)
        });
        (go_tx, ready_rx, worker)
    }

    #[test]
    fn spawned_but_unready_manager_preserves_wait_budget_and_serves_before_exercise() {
        let (rt, words) = runtime(71);
        let a = rt.agent();
        let (go, ready, worker) = delayed_manager(Arc::clone(&rt));
        let owner = tid();
        // Actual native shape: previously live thread hits installed hooks
        // before the manager runs. Registration/Enter/Leave are separate.
        for call in 1..=46 {
            assert!(a.thread_begin(owner).is_none());
            assert_eq!(a.record_enter(owner, 38, 1, call, 0, b""), RecordResult::NoSlot);
            assert_eq!(a.record_leave(owner, 38, 1, call, 0, b""), RecordResult::NoSlot);
        }
        let before = receipts(words);
        assert_eq!(before.len(), 138);
        assert_eq!(before[0], (owner, ColdReason::ManagerUnavailable as u64));
        assert!(before[1..].iter().all(|&(_, reason)| reason == ColdReason::RetryNotDue as u64));
        go.send(()).unwrap();
        assert!(publish_ready_manager(a, worker.thread().clone(), ready, MANAGER_STARTUP_WAIT));
        // The same actual first pass has already served the pending request.
        assert_eq!(worker.join().unwrap(), 1);
        assert!(a.thread_begin(owner).is_some());
        for call in 47..147 {
            assert!(matches!(a.record_enter(owner, 38, 1, call, 0, b""), RecordResult::Written(_)));
            assert!(matches!(a.record_leave(owner, 38, 1, call, 0, b""), RecordResult::Written(_)));
        }
        // SAFETY: the test is the only consumer of this local Ring.
        let mut reader = unsafe { RingReader::new(a.thread_region(owner).unwrap(), CFG) }.unwrap();
        let batch = reader.drain_all();
        assert_eq!(batch.events.len(), 200);
        assert_eq!(batch.sequence_gaps, 0);
        for (i, e) in batch.events.iter().enumerate() {
            assert_eq!(e.descriptor.sequence, i as u64 + 1);
            assert_eq!(e.descriptor.call_id, i as u64 / 2 + 47);
            assert_eq!(e.descriptor.api_id, 38);
            use shirusu_transport::descriptor::EventKind;
            assert_eq!(e.descriptor.kind_enum(), Some(if i % 2 == 0 { EventKind::CallEnter } else { EventKind::CallLeave }));
        }
        assert_eq!(receipts(words), before);
        a.manager_stopped();
    }

    // Non-Windows uses the deterministic safe loader probe. On Windows
    // the actual loader probe may legitimately deny waiting; the existing
    // Agent tests inject both outcomes and the native fixture tests reality.
    #[cfg(not(windows))]
    #[test]
    fn publishing_spawned_handle_before_first_pass_reproduces_spent_deadline() {
        let (rt, words) = runtime(72);
        let a = rt.agent();
        let (go, ready, worker) = delayed_manager(Arc::clone(&rt));
        let owner = tid();
        assert!(a.thread_begin(owner).is_none());
        // Deliberate old-order mutation: mark running while worker is
        // blocked. No pass can advance, so the real deadline is consumed.
        assert!(a.set_manager_thread(worker.thread().clone()));
        assert!(a.thread_begin(owner).is_none());
        assert_eq!(a.record_enter(owner, 38, 1, 1, 0, b""), RecordResult::NoSlot);
        assert_eq!(a.record_leave(owner, 38, 1, 1, 0, b""), RecordResult::NoSlot);
        let permits = receipts(words);
        assert_eq!(permits, vec![
            (owner, ColdReason::ManagerUnavailable as u64),
            (owner, ColdReason::WaitDeadline as u64),
            (owner, ColdReason::RetryNotDue as u64),
            (owner, ColdReason::RetryNotDue as u64),
        ]);
        go.send(()).unwrap();
        ready.recv_timeout(MANAGER_STARTUP_WAIT).unwrap();
        assert_eq!(worker.join().unwrap(), 1);
        assert!(a.thread_begin(owner).is_some());
        a.manager_stopped();
    }

    #[test]
    fn startup_timeout_consumes_receiver_but_late_poll_still_serves_without_enabling_waits() {
        let (rt, words) = runtime(73);
        let a = rt.agent();
        let (go, ready, worker) = delayed_manager(Arc::clone(&rt));
        assert!(!publish_ready_manager(a, worker.thread().clone(), ready, Duration::ZERO));
        let owner = tid();
        assert!(a.thread_begin(owner).is_none());
        assert_eq!(receipts(words), vec![(owner, ColdReason::ManagerUnavailable as u64)]);
        go.send(()).unwrap();
        assert_eq!(worker.join().unwrap(), 1);
        // Closed ack receiver does not stop eventual ordinary adoption.
        assert!(a.thread_begin(owner).is_some());
        let other = Arc::clone(&rt);
        let another_tid = std::thread::spawn(move || {
            let thread = tid();
            assert!(other.agent().thread_begin(thread).is_none());
            thread
        }).join().unwrap();
        // A late worker acknowledgement did not publish manager_running.
        assert_eq!(receipts(words).last().copied(), Some((another_tid, ColdReason::ManagerUnavailable as u64)));
        a.manager_stopped();
    }

    #[test]
    fn disconnected_first_pass_cannot_publish_ready() {
        let (rt, words) = runtime(74);
        let (ready_tx, ready_rx) = mpsc::sync_channel(1);
        drop(ready_tx);
        assert!(!publish_ready_manager(rt.agent(), std::thread::current(), ready_rx, Duration::ZERO));
        let owner = tid();
        assert!(rt.agent().thread_begin(owner).is_none());
        assert_eq!(receipts(words), vec![(owner, ColdReason::ManagerUnavailable as u64)]);
    }
}
