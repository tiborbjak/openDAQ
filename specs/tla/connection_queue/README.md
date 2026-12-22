# Connection queue model

A PlusCal model of the lock-free packet queue in `ConnectionImpl` (`core/opendaq/signal/src/connection_impl.cpp`), checked with TLC.
Line references are to the code next to this spec; `check_refs.py` checks them. The facts the model rests on are in `model-notes.md`.

## Scope

Modelled, one step per atomic operation:

- The producer: the creation seed (descriptor event), then `N` data packets. Each enqueue is the tracker enter, the `closedFlag` check, the CAS push onto the inbox, `queueEmptyFlag.exchange(false)`, the tracker exit and the notification.
- `SchedulerQueueWasEmpty` notification: data packets schedule a task only when the exchange read `true`. The seed always schedules one.
- Workers: a set of scheduler threads. Each takes a pending task, takes the function block's acquisition lock and calls `dequeue` until it returns null. `dequeue` is the tracker enter, the closed check, the front-descriptor exchange, the inbox drain, then the empty check with `queueEmptyFlag.store(true)` and, with `FixFlag`, the inbox re-check.
- Optional:
  - an early exit from the consumer loop (`EarlyExit`);
  - `enqueueLastDescriptor` from `setListener` (`FrontDescriptor`);
  - `closeQueue` from a disconnect (`Close`);
  - the lost-wakeup fix (`FixFlag`, see *The fix*). `FixFlag = TRUE` models the current code, `FixFlag = FALSE` the code before the fix.

Left out:

- `enqueueMultiple`. It pushes a chain through the same CAS and exchange.
- `pendingDrainChain` and the gap check. The early exit stands in for a gap-check throw.
- The SameThread and Scheduler notification modes. They notify on every enqueue.
- `setDescriptor` racing `sendPacket` on `nodeCache`. That's a memory-safety issue, not an interleaving one.
- More than one producer, and more than one `enqueueLastDescriptor` call.
- Data packets dropped on an inactive port (connection_impl.cpp:152-157).
- Memory ordering. TLC assumes sequential consistency, and the code doesn't use seq_cst everywhere: the tracker exit is a release `fetch_sub`, and the load at :119 is relaxed.
  Before the fix, SC was faithful: the flag's only reader was the exchange at :125, the inbox's only reader the exchange at :304, and a read-modify-write always reads the latest value.
  The fix adds a seq_cst load (not a read-modify-write) of the inbox (:381). It is faithful because the accesses it races with are seq_cst; see *The fix*.

## Running

```bash
TLA=~/tools/tla/tla2tools.jar
JAVA=~/tools/jdk21/bin/java
$JAVA -cp $TLA pcal.trans -nocfg ConnectionQueue.tla   # after editing the algorithm
$JAVA -XX:+UseParallelGC -cp $TLA tlc2.TLC -workers 1 -deadlock -config ConnectionQueue.cfg ConnectionQueue.tla
```

Workers wait for a task forever, so every end state is a deadlock in TLC's sense. Run TLC with `-deadlock`. The liveness properties detect a stuck queue.
Use `-workers 1` for shortest traces. Add `-metadir <dir>` and `-noGenerateSpecTE` to keep `states/` and trace files out of this directory.

## Checking the line references

```bash
python3 specs/tla/connection_queue/check_refs.py   # from the repo root
python3 check_refs.py                              # from this directory
```

The table in `check_refs.py` lists each modelled step: its label, the code lines it models and anchors, short pieces of code that must appear there.
The script checks the anchors against the code, checks that the `\* file:line` comments of each label in `ConnectionQueue.tla` equal the table, and checks the `file:line` refs in this file and `model-notes.md`.
`--root <dir>` checks the C++ sources of another tree.

When it fails, it prints the step, the expected location and anchor, and where the anchor is now.
Re-check that the step's code still does what the model says, not only that it moved.
Then update the table and the comment in `ConnectionQueue.tla` together, and the refs in the docs.
If the code changed in substance, update the model too.

## Properties

| Name | Kind | Checks |
|---|---|---|
| `TypeOK` | invariant | Types. |
| `Conservation` | invariant | Every sent packet is delivered, queued, dropped or in the producer's hands. |
| `NoDuplicates` | invariant | No packet is queued or delivered twice, or both delivered and dropped. |
| `DescriptorFirst` | invariant | The first delivered packet is the seed or the front descriptor. |
| `InOrder` | invariant | Apart from the front descriptor, packets are delivered in send order. |
| `FrontAhead` | invariant | The front descriptor is delivered before every packet that was queued when the consumer took it. |
| `ClosedStaysEmpty` | action | After `closeQueue` drops the queue, it stays empty and nothing more is delivered. |
| `AllDelivered` | liveness | Once the producer is done, the queue eventually empties. |
| `AllDeliveredUnlessStop` | liveness | `AllDelivered`, for behaviours without an early exit. |
| `FrontDelivered` | liveness | A front descriptor that was set is eventually delivered. |

## Configurations

All use `N = 2` and `Workers = {w1, w2}`.
The `Fixed*` cfgs check the current code, the others the code before the fix.

| Cfg | EarlyExit | FrontDescriptor | Close | FixFlag | Properties | Expected |
|---|---|---|---|---|---|---|
| `ConnectionQueue.cfg` | | | | | invariants, `AllDelivered` | `AllDelivered` fails: lost wakeup |
| `EarlyExit.cfg` | ✓ | | | | invariants, `AllDelivered` | `AllDelivered` fails: early-exit stall |
| `EarlyExitLostWakeup.cfg` | ✓ | | | | invariants, `AllDeliveredUnlessStop` | fails: lost wakeup |
| `Front.cfg` | | ✓ | | | invariants, `FrontAhead`, `FrontDelivered` | `FrontDelivered` fails |
| `Safety.cfg` | ✓ | ✓ | ✓ | | invariants, `FrontAhead`, `ClosedStaysEmpty` | passes |
| `Fixed.cfg` | | | | ✓ | invariants, `AllDelivered` | passes |
| `FixedEarlyExit.cfg` | ✓ | | | ✓ | invariants, `AllDelivered` | `AllDelivered` fails: early-exit stall |
| `FixedEarlyExitLostWakeup.cfg` | ✓ | | | ✓ | invariants, `AllDeliveredUnlessStop` | passes |
| `FixedFront.cfg` | | ✓ | | ✓ | invariants, `FrontAhead`, `FrontDelivered` | `FrontDelivered` fails |
| `FixedSafety.cfg` | ✓ | ✓ | ✓ | ✓ | invariants, `FrontAhead`, `ClosedStaysEmpty` | passes |

## Scaled results

TLC with `-workers 1 -deadlock`.
A trace is the number of states before the final stuttering.
Every run took under 15 s.

| Cfg | N | Workers | Result | Distinct states | Depth | Trace |
|---|---|---|---|---|---|---|
| ConnectionQueue | 2 | 1 | `AllDelivered` fails | 835 | 56 | 41 |
| ConnectionQueue | 2 | 2 | `AllDelivered` fails | 2,465 | 62 | 41 |
| ConnectionQueue | 3 | 1 | `AllDelivered` fails | 1,715 | 68 | 53 |
| ConnectionQueue | 3 | 2 | `AllDelivered` fails | 5,847 | 74 | 53 |
| EarlyExit | 2 | 1 | `AllDelivered` fails | 1,018 | 56 | 35 |
| EarlyExit | 2 | 2 | `AllDelivered` fails | 2,963 | 62 | 29 |
| EarlyExit | 3 | 1 | `AllDelivered` fails | 2,105 | 68 | 41 |
| EarlyExit | 3 | 2 | `AllDelivered` fails | 7,035 | 74 | 47 |
| EarlyExitLostWakeup | 2 | 1 | `AllDeliveredUnlessStop` fails | 1,018 | 56 | 41 |
| EarlyExitLostWakeup | 2 | 2 | `AllDeliveredUnlessStop` fails | 2,963 | 62 | 41 |
| EarlyExitLostWakeup | 3 | 1 | `AllDeliveredUnlessStop` fails | 2,105 | 68 | 53 |
| EarlyExitLostWakeup | 3 | 2 | `AllDeliveredUnlessStop` fails | 7,035 | 74 | 53 |
| Front | 2 | 1 | `FrontDelivered` fails | 12,901 | 67 | 52 |
| Front | 2 | 2 | `FrontDelivered` fails | 39,913 | 73 | 52 |
| Front | 3 | 1 | `FrontDelivered` fails | 31,381 | 79 | 64 |
| Front | 3 | 2 | `FrontDelivered` fails | 112,239 | 85 | 64 |
| Safety | 2 | 1 | passes | 65,131 | 71 |  |
| Safety | 2 | 2 | passes | 195,094 | 76 |  |
| Safety | 3 | 1 | passes | 162,074 | 83 |  |
| Safety | 3 | 2 | passes | 556,122 | 88 |  |
| Fixed | 2 | 1 | passes | 927 | 58 |  |
| Fixed | 2 | 2 | passes | 2,813 | 64 |  |
| Fixed | 3 | 1 | passes | 1,879 | 70 |  |
| Fixed | 3 | 2 | passes | 6,643 | 76 |  |
| FixedEarlyExit | 2 | 1 | `AllDelivered` fails | 1,110 | 58 | 35 |
| FixedEarlyExit | 2 | 2 | `AllDelivered` fails | 3,311 | 64 | 29 |
| FixedEarlyExit | 3 | 1 | `AllDelivered` fails | 2,269 | 70 | 47 |
| FixedEarlyExit | 3 | 2 | `AllDelivered` fails | 7,831 | 76 | 41 |
| FixedEarlyExitLostWakeup | 2 | 1 | passes | 1,110 | 58 |  |
| FixedEarlyExitLostWakeup | 2 | 2 | passes | 3,311 | 64 |  |
| FixedEarlyExitLostWakeup | 3 | 1 | passes | 2,269 | 70 |  |
| FixedEarlyExitLostWakeup | 3 | 2 | passes | 7,831 | 76 |  |
| FixedFront | 2 | 1 | `FrontDelivered` fails | 14,235 | 69 | 53 |
| FixedFront | 2 | 2 | `FrontDelivered` fails | (partial) | | 53 |
| FixedFront | 3 | 1 | `FrontDelivered` fails | 34,169 | 81 | 65 |
| FixedFront | 3 | 2 | `FrontDelivered` fails | 126,463 | 87 | 65 |
| FixedSafety | 2 | 1 | passes | 69,191 | 73 |  |
| FixedSafety | 2 | 2 | passes | 211,282 | 78 |  |
| FixedSafety | 3 | 1 | passes | 170,734 | 85 |  |
| FixedSafety | 3 | 2 | passes | 601,090 | 90 |  |

Runs marked partial stopped early: TLC's periodic liveness check found the violation before the state space was exhausted. Whether that happens depends on timing, so the state count of a failing run can vary.
TLC's liveness counterexamples are not guaranteed to be the shortest, and their length can vary between runs.

## The lost wakeup

The code before the fix, `ConnectionQueue.cfg` with `N = 2` and one worker, 41 states.

Setup (states 1-32):
- The seed is pushed. Its exchange reads `true`, and it schedules a task.
- Packet 1 is pushed. Its exchange reads `false`, so it schedules none.
- `w1` takes the task and the lock, and delivers the seed and packet 1.
- The producer has passed the closed check for packet 2.

The window:

| State | Process | Label | Code | Change |
|---|---|---|---|---|
| 33 | w1 | `w_drain` | connection_impl.cpp:304 | Takes the empty inbox: `pkts = <<>>`. |
| 34 | producer | `p_push` | connection_impl.cpp:119-123 | `inbox = <<2>>`. |
| 35 | producer | `p_xchg` | connection_impl.cpp:125 | The exchange reads `queueEmptyFlag = FALSE`, so `wasEmpty = FALSE`. |
| 36 | w1 | `w_check` | connection_impl.cpp:374-378 | `pkts` is empty: `queueEmptyFlag = TRUE`. |

After that, the producer doesn't notify because `wasEmpty` is false (input_port_impl.h:435-436), and it is done. `w1` returns null from `dequeue` and releases the lock (scaling_fb_impl.cpp:218).
The steps after the window can come in a different order between TLC runs. Liveness counterexamples vary, and only the window matters.

End state: `inbox = <<2>>`, `queueEmptyFlag = TRUE`, `tasks = 0`, the lock free.
Packet 2 stays in the inbox until the next enqueue: that exchange reads `true` and schedules a task.
The flag store at :378 runs after the drain at :304 as a separate step, so without the fix a push in between is lost.

## The fix

The empty branch of `dequeue` re-checks the inbox after the flag store. `FixFlag` models it (`w_recheck`, `w_reclaim`):
- After `queueEmptyFlag.store(true)`, it loads `inboxTop` (connection_impl.cpp:381).
- If the inbox is non-empty and `queueEmptyFlag.exchange(false)` reads `true`, the consumer has reclaimed the notification. It drains again (:388) and returns the front packet.
- Otherwise it returns null. If the exchange read `false`, a producer took the flag after the store and notifies.

With the fix, TLC finds no lost wakeup at these bounds.
It doesn't cover the early-exit stall or the front descriptor.
The exchange only saves a redundant task: draining again without it is also correct.

Memory ordering: the flag store (:378) and the inbox load (:381) form the store-buffering pattern with the producer's CAS (:123) and exchange (:125). All four are seq_cst; release on the CAS isn't enough. TLC assumes sequential consistency and can't check that.

## The early-exit stall

A consumer that leaves its `dequeue` loop before `dequeue` returns null leaves `queueEmptyFlag` false. Later enqueues then never notify.
These causes predate #1259: the function block throws while processing a packet, or the consumer uses `dequeueAll` or `dequeueUpTo` and doesn't call `dequeue` until it's empty.
This one is new with #1259: a gap-check throw inside `drainInbox` (connection_impl.cpp:332-337).

## The front descriptor

`enqueueLastDescriptor` sets `pendingFrontDescriptor` but never notifies or touches the flag (connection_impl.cpp:910-918).
If the queue is idle, the descriptor waits until the next enqueue or the next `dequeue` call, so `FrontDelivered` fails.
This is treated as by design for now. It's not confirmed whether the code intends it.
