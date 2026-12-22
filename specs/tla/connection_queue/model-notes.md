# Connection queue model: facts from the code

All references are to the code next to this spec; `check_refs.py` checks them.

## The lost wakeup
- `drainInbox` takes the inbox with `inboxTop.exchange(nullptr)` (`core/opendaq/signal/src/connection_impl.cpp:304`).
- `dequeue` then checks `packets` and, when it's empty, does `queueEmptyFlag.store(true)` (`:374-378`). This is a separate step.
- `pushChain` pushes with a CAS (`:123`), then does `queueEmptyFlag.exchange(false)` (`:125`). The port notifies only if that exchange read true (`input_port_impl.h:433-438`).
- Before the fix, a push between `:304` and `:378` read false, so no notification was sent. The consumer then stored true, and the packet stayed in the inbox until the next push.
- The fix: after the store, `dequeue` loads `inboxTop` (`:381`). If it's non-empty and `queueEmptyFlag.exchange(false)` reads true, it drains again (`:388`).
- The bug came in with #1259 (ad1b3bb68, "Remove mutexes from the data path"). Before it, the flag read, the enqueue and the empty check with the flag set all ran under one lock.
- Every contended step is a single atomic exchange, CAS or seq_cst access, so an interleaving model under sequential consistency is faithful.

## Consumer
- Only `SchedulerQueueWasEmpty` mode depends on the flag. SameThread and Scheduler notify on every enqueue, and `enqueueOnThisThread` and `enqueueWithScheduler` notify in every mode.
- Users of the mode: scaling and struct decoder (in `ref_fb_module`), and passthrough (in `licensing_module`). All are examples, but the mode is public and bound in Python and C.
- On a notification, `scheduleWork` runs a task on the taskflow pool (`scheduler_impl.cpp:262`). There is no coalescing, so several tasks can be pending or running.
- Each function block takes its acquisition mutex and calls `dequeue` until it returns null. This makes consumption mutually exclusive per connection.
- Every consumer op goes through `consumerOp`: tracker scope, then the `closedFlag` check, then `drainInbox`. Only `dequeue` on an empty queue sets the flag to true. Only `pushChain` (`:125`) and the reclaim in `dequeue` (`:381`) set it to false. It starts as true.
- **Early exit stall:** if a consumer leaves its loop early, the flag stays false and nothing notifies again.
  - Pre-existing causes: a function block throws, or the consumer uses `dequeueAll` or `dequeueUpTo`.
  - New with #1259: a gap-check throw in `drainInbox` (`:336`).

## Producer
- A single producer per connection is a rule written in a comment only (`connection_impl.h:37-39`).
- `setDescriptor` enqueues through `sendPacketInternal` under the config lock and walks `connections`, not the snapshot (`signal_impl.h:494-500`, `:1023-1050`). It could race a lock-free `sendPacket` on `nodeCache`, which is a memory-safety bug. That's out of scope for TLC.
- The creation seed (the descriptor event) is enqueued through the inbox before the connection is published (`signal_impl.h:984-1001`).
- `pendingFrontDescriptor` is set only by `enqueueLastDescriptor` from `setListener`. It never notifies or touches the flag, and `drainInbox` puts it at the front of `packets`.

## Close
- `listenerDisconnected` unpublishes the snapshot, then calls `closeQueue` (`signal_impl.h:1124-1126`). `removed()` calls `clearConnections` (`:1304`, which calls `closeQueue` at `:1295`) before it unpublishes (`:1306`).
- `closeQueue` sets `closedFlag` (seq_cst), then waits until the `ActiveOperationTracker` count is 0, then drops everything. Ops that read `closed == false` finish first. Later ops run only `closedBody`. The flag is never reset.

## Tests
- `DataPathTest.LostWakeupLiveness` uses SameThread on a `NullContext`, which has no scheduler, so the mode would fall back to SameThread anyway. It can't hit the window.
- `test_ref_fb_module.cpp` and `test_licensing_module.cpp` use the mode with a real scheduler, but send only a few packets.

## Model consequences
- The producer sends N packets and stops. A producer that never stops passes liveness, because the next push rescues the stranded packet.
- The bad final state: inbox non-empty, flag TRUE, no pending task, lock free.
- Workers are a set of processes with a lock. A task can also be a no-op.
- Optional branches:
  - early exit at the empty check (the stall);
  - a front-descriptor step (by design, it never notifies);
  - a Closer.
