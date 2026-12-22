--------------------------- MODULE ConnectionQueue ---------------------------
EXTENDS Integers, Sequences, FiniteSets

CONSTANTS N, Workers, EarlyExit, FrontDescriptor, Close, FixFlag

Seed == 0
FrontPkt == N + 1
NoPacket == -1
Packets == 0..(N + 1)

Range(s) == {s[k] : k \in DOMAIN s}

(* --algorithm ConnectionQueue {

variables
    inbox = <<>>,
    pkts = <<>>,
    queueEmptyFlag = TRUE,
    tasks = 0,
    locked = FALSE,
    closedFlag = FALSE,
    activeOps = 0,
    pendingFront = NoPacket,
    latched = FALSE,
    published = FALSE,
    sent = {},
    delivered = <<>>,
    dropped = {},
    behindFront = {};

fair process (Producer = "producer")
variables i = Seed, wasEmpty = FALSE;
{
p_enter:    \* connection_impl.cpp:102 (latch: connection_impl.cpp:157)
    while (i <= N)
    {
        activeOps := activeOps + 1;
        sent := sent \cup {i};
        if (i = Seed)
            latched := TRUE;
p_closed:   \* connection_impl.cpp:105-110
        if (closedFlag)
        {
            dropped := dropped \cup {i};
            activeOps := activeOps - 1;
            i := i + 1;
        }
        else
        {
p_push:     \* connection_impl.cpp:112-116
            inbox := Append(inbox, i);
p_xchg:     \* connection_impl.cpp:118
            wasEmpty := queueEmptyFlag;
            queueEmptyFlag := FALSE;
p_exit:     \* connection_impl.cpp:120
            activeOps := activeOps - 1;
p_notify:   \* connection_impl.cpp:173; seed: signal_impl.h:984-991, input_port_impl.h:451-489; data: input_port_impl.h:433-439
            if (i = Seed \/ wasEmpty)
                tasks := tasks + 1;
            if (i = Seed)
                published := TRUE;  \* signal_impl.h:1000-1001
            i := i + 1;
        }
    }
}

fair process (Worker \in Workers)
variables result = "none";
{
w_wait:     \* input_port_impl.h:180-184 (task scheduled at input_port_impl.h:411)
    await tasks > 0;
    tasks := tasks - 1;
w_lock:     \* scaling_fb_impl.cpp:188
    await ~locked;
    locked := TRUE;
w_enter:    \* connection_impl.cpp:345
    while (TRUE)
    {
        activeOps := activeOps + 1;
w_closed:   \* connection_impl.cpp:348-349, 360-363
        if (closedFlag)
        {
            activeOps := activeOps - 1;
            goto w_unlock;
        };
w_front:    \* connection_impl.cpp:289-293
        if (pendingFront # NoPacket)
        {
            behindFront := Range(pkts) \cup Range(inbox);
            pkts := <<pendingFront>> \o pkts;
            pendingFront := NoPacket;
        };
w_drain:    \* connection_impl.cpp:297
        pkts := pkts \o inbox;
        inbox := <<>>;
w_check:    \* connection_impl.cpp:367-376
        if (pkts = <<>>)
        {
            queueEmptyFlag := TRUE;
            result := "empty";
            if (FixFlag)
                goto w_recheck;
        }
        else
        {
            delivered := Append(delivered, Head(pkts));
            pkts := Tail(pkts);
            either
                result := "packet";
            or
            {
                await EarlyExit;  \* scaling_fb_impl.cpp:197-214 throws, or a dequeueAll/dequeueUpTo consumer
                result := "stop";
            };
        };
w_exit:     \* connection_impl.cpp:352
        activeOps := activeOps - 1;
        if (result # "packet")
            goto w_unlock;
    };
w_recheck:  \* proposed fix after connection_impl.cpp:367-369: re-read the inbox
    if (inbox = <<>>)
        goto w_exit;
w_reclaim:  \* proposed fix: queueEmptyFlag.exchange(false); TRUE reclaims the notification
    if (queueEmptyFlag)
    {
        queueEmptyFlag := FALSE;
        goto w_front;
    }
    else
        goto w_exit;
w_unlock:   \* scaling_fb_impl.cpp:218
    locked := FALSE;
    goto w_wait;
}

fair process (FrontSetter \in (IF FrontDescriptor THEN {"front"} ELSE {}))
{
f_wait:     \* input_port_impl.h:496-499, 678
    await latched;
f_enter:    \* connection_impl.cpp:894
    activeOps := activeOps + 1;
f_closed:   \* connection_impl.cpp:895-896
    if (closedFlag)
    {
        activeOps := activeOps - 1;
        goto Done;
    };
f_set:      \* connection_impl.cpp:900
    pendingFront := FrontPkt;
    sent := sent \cup {FrontPkt};
f_exit:     \* connection_impl.cpp:902
    activeOps := activeOps - 1;
}

fair process (Closer \in (IF Close THEN {"closer"} ELSE {}))
{
cl_wait:    \* signal_impl.h:1114-1126, 1295
    await published;
cl_set:     \* connection_impl.cpp:645
    closedFlag := TRUE;
cl_idle:    \* connection_impl.cpp:646
    await activeOps = 0;
cl_drop:    \* connection_impl.cpp:648-653
    dropped := dropped \cup Range(inbox) \cup Range(pkts)
                       \cup (IF pendingFront # NoPacket THEN {pendingFront} ELSE {});
    inbox := <<>>;
    pkts := <<>>;
    pendingFront := NoPacket;
}

} *)
\* BEGIN TRANSLATION
VARIABLES pc, inbox, pkts, queueEmptyFlag, tasks, locked, closedFlag, 
          activeOps, pendingFront, latched, published, sent, delivered, 
          dropped, behindFront, i, wasEmpty, result

vars == << pc, inbox, pkts, queueEmptyFlag, tasks, locked, closedFlag, 
           activeOps, pendingFront, latched, published, sent, delivered, 
           dropped, behindFront, i, wasEmpty, result >>

ProcSet == {"producer"} \cup (Workers) \cup ((IF FrontDescriptor THEN {"front"} ELSE {})) \cup ((IF Close THEN {"closer"} ELSE {}))

Init == (* Global variables *)
        /\ inbox = <<>>
        /\ pkts = <<>>
        /\ queueEmptyFlag = TRUE
        /\ tasks = 0
        /\ locked = FALSE
        /\ closedFlag = FALSE
        /\ activeOps = 0
        /\ pendingFront = NoPacket
        /\ latched = FALSE
        /\ published = FALSE
        /\ sent = {}
        /\ delivered = <<>>
        /\ dropped = {}
        /\ behindFront = {}
        (* Process Producer *)
        /\ i = Seed
        /\ wasEmpty = FALSE
        (* Process Worker *)
        /\ result = [self \in Workers |-> "none"]
        /\ pc = [self \in ProcSet |-> CASE self = "producer" -> "p_enter"
                                        [] self \in Workers -> "w_wait"
                                        [] self \in (IF FrontDescriptor THEN {"front"} ELSE {}) -> "f_wait"
                                        [] self \in (IF Close THEN {"closer"} ELSE {}) -> "cl_wait"]

p_enter == /\ pc["producer"] = "p_enter"
           /\ IF i <= N
                 THEN /\ activeOps' = activeOps + 1
                      /\ sent' = (sent \cup {i})
                      /\ IF i = Seed
                            THEN /\ latched' = TRUE
                            ELSE /\ TRUE
                                 /\ UNCHANGED latched
                      /\ pc' = [pc EXCEPT !["producer"] = "p_closed"]
                 ELSE /\ pc' = [pc EXCEPT !["producer"] = "Done"]
                      /\ UNCHANGED << activeOps, latched, sent >>
           /\ UNCHANGED << inbox, pkts, queueEmptyFlag, tasks, locked, 
                           closedFlag, pendingFront, published, delivered, 
                           dropped, behindFront, i, wasEmpty, result >>

p_closed == /\ pc["producer"] = "p_closed"
            /\ IF closedFlag
                  THEN /\ dropped' = (dropped \cup {i})
                       /\ activeOps' = activeOps - 1
                       /\ i' = i + 1
                       /\ pc' = [pc EXCEPT !["producer"] = "p_enter"]
                  ELSE /\ pc' = [pc EXCEPT !["producer"] = "p_push"]
                       /\ UNCHANGED << activeOps, dropped, i >>
            /\ UNCHANGED << inbox, pkts, queueEmptyFlag, tasks, locked, 
                            closedFlag, pendingFront, latched, published, sent, 
                            delivered, behindFront, wasEmpty, result >>

p_push == /\ pc["producer"] = "p_push"
          /\ inbox' = Append(inbox, i)
          /\ pc' = [pc EXCEPT !["producer"] = "p_xchg"]
          /\ UNCHANGED << pkts, queueEmptyFlag, tasks, locked, closedFlag, 
                          activeOps, pendingFront, latched, published, sent, 
                          delivered, dropped, behindFront, i, wasEmpty, result >>

p_xchg == /\ pc["producer"] = "p_xchg"
          /\ wasEmpty' = queueEmptyFlag
          /\ queueEmptyFlag' = FALSE
          /\ pc' = [pc EXCEPT !["producer"] = "p_exit"]
          /\ UNCHANGED << inbox, pkts, tasks, locked, closedFlag, activeOps, 
                          pendingFront, latched, published, sent, delivered, 
                          dropped, behindFront, i, result >>

p_exit == /\ pc["producer"] = "p_exit"
          /\ activeOps' = activeOps - 1
          /\ pc' = [pc EXCEPT !["producer"] = "p_notify"]
          /\ UNCHANGED << inbox, pkts, queueEmptyFlag, tasks, locked, 
                          closedFlag, pendingFront, latched, published, sent, 
                          delivered, dropped, behindFront, i, wasEmpty, result >>

p_notify == /\ pc["producer"] = "p_notify"
            /\ IF i = Seed \/ wasEmpty
                  THEN /\ tasks' = tasks + 1
                  ELSE /\ TRUE
                       /\ tasks' = tasks
            /\ IF i = Seed
                  THEN /\ published' = TRUE
                  ELSE /\ TRUE
                       /\ UNCHANGED published
            /\ i' = i + 1
            /\ pc' = [pc EXCEPT !["producer"] = "p_enter"]
            /\ UNCHANGED << inbox, pkts, queueEmptyFlag, locked, closedFlag, 
                            activeOps, pendingFront, latched, sent, delivered, 
                            dropped, behindFront, wasEmpty, result >>

Producer == p_enter \/ p_closed \/ p_push \/ p_xchg \/ p_exit \/ p_notify

w_wait(self) == /\ pc[self] = "w_wait"
                /\ tasks > 0
                /\ tasks' = tasks - 1
                /\ pc' = [pc EXCEPT ![self] = "w_lock"]
                /\ UNCHANGED << inbox, pkts, queueEmptyFlag, locked, 
                                closedFlag, activeOps, pendingFront, latched, 
                                published, sent, delivered, dropped, 
                                behindFront, i, wasEmpty, result >>

w_lock(self) == /\ pc[self] = "w_lock"
                /\ ~locked
                /\ locked' = TRUE
                /\ pc' = [pc EXCEPT ![self] = "w_enter"]
                /\ UNCHANGED << inbox, pkts, queueEmptyFlag, tasks, closedFlag, 
                                activeOps, pendingFront, latched, published, 
                                sent, delivered, dropped, behindFront, i, 
                                wasEmpty, result >>

w_enter(self) == /\ pc[self] = "w_enter"
                 /\ activeOps' = activeOps + 1
                 /\ pc' = [pc EXCEPT ![self] = "w_closed"]
                 /\ UNCHANGED << inbox, pkts, queueEmptyFlag, tasks, locked, 
                                 closedFlag, pendingFront, latched, published, 
                                 sent, delivered, dropped, behindFront, i, 
                                 wasEmpty, result >>

w_closed(self) == /\ pc[self] = "w_closed"
                  /\ IF closedFlag
                        THEN /\ activeOps' = activeOps - 1
                             /\ pc' = [pc EXCEPT ![self] = "w_unlock"]
                        ELSE /\ pc' = [pc EXCEPT ![self] = "w_front"]
                             /\ UNCHANGED activeOps
                  /\ UNCHANGED << inbox, pkts, queueEmptyFlag, tasks, locked, 
                                  closedFlag, pendingFront, latched, published, 
                                  sent, delivered, dropped, behindFront, i, 
                                  wasEmpty, result >>

w_front(self) == /\ pc[self] = "w_front"
                 /\ IF pendingFront # NoPacket
                       THEN /\ behindFront' = (Range(pkts) \cup Range(inbox))
                            /\ pkts' = <<pendingFront>> \o pkts
                            /\ pendingFront' = NoPacket
                       ELSE /\ TRUE
                            /\ UNCHANGED << pkts, pendingFront, behindFront >>
                 /\ pc' = [pc EXCEPT ![self] = "w_drain"]
                 /\ UNCHANGED << inbox, queueEmptyFlag, tasks, locked, 
                                 closedFlag, activeOps, latched, published, 
                                 sent, delivered, dropped, i, wasEmpty, result >>

w_drain(self) == /\ pc[self] = "w_drain"
                 /\ pkts' = pkts \o inbox
                 /\ inbox' = <<>>
                 /\ pc' = [pc EXCEPT ![self] = "w_check"]
                 /\ UNCHANGED << queueEmptyFlag, tasks, locked, closedFlag, 
                                 activeOps, pendingFront, latched, published, 
                                 sent, delivered, dropped, behindFront, i, 
                                 wasEmpty, result >>

w_check(self) == /\ pc[self] = "w_check"
                 /\ IF pkts = <<>>
                       THEN /\ queueEmptyFlag' = TRUE
                            /\ result' = [result EXCEPT ![self] = "empty"]
                            /\ IF FixFlag
                                  THEN /\ pc' = [pc EXCEPT ![self] = "w_recheck"]
                                  ELSE /\ pc' = [pc EXCEPT ![self] = "w_exit"]
                            /\ UNCHANGED << pkts, delivered >>
                       ELSE /\ delivered' = Append(delivered, Head(pkts))
                            /\ pkts' = Tail(pkts)
                            /\ \/ /\ result' = [result EXCEPT ![self] = "packet"]
                               \/ /\ EarlyExit
                                  /\ result' = [result EXCEPT ![self] = "stop"]
                            /\ pc' = [pc EXCEPT ![self] = "w_exit"]
                            /\ UNCHANGED queueEmptyFlag
                 /\ UNCHANGED << inbox, tasks, locked, closedFlag, activeOps, 
                                 pendingFront, latched, published, sent, 
                                 dropped, behindFront, i, wasEmpty >>

w_exit(self) == /\ pc[self] = "w_exit"
                /\ activeOps' = activeOps - 1
                /\ IF result[self] # "packet"
                      THEN /\ pc' = [pc EXCEPT ![self] = "w_unlock"]
                      ELSE /\ pc' = [pc EXCEPT ![self] = "w_enter"]
                /\ UNCHANGED << inbox, pkts, queueEmptyFlag, tasks, locked, 
                                closedFlag, pendingFront, latched, published, 
                                sent, delivered, dropped, behindFront, i, 
                                wasEmpty, result >>

w_recheck(self) == /\ pc[self] = "w_recheck"
                   /\ IF inbox = <<>>
                         THEN /\ pc' = [pc EXCEPT ![self] = "w_exit"]
                         ELSE /\ pc' = [pc EXCEPT ![self] = "w_reclaim"]
                   /\ UNCHANGED << inbox, pkts, queueEmptyFlag, tasks, locked, 
                                   closedFlag, activeOps, pendingFront, 
                                   latched, published, sent, delivered, 
                                   dropped, behindFront, i, wasEmpty, result >>

w_reclaim(self) == /\ pc[self] = "w_reclaim"
                   /\ IF queueEmptyFlag
                         THEN /\ queueEmptyFlag' = FALSE
                              /\ pc' = [pc EXCEPT ![self] = "w_front"]
                         ELSE /\ pc' = [pc EXCEPT ![self] = "w_exit"]
                              /\ UNCHANGED queueEmptyFlag
                   /\ UNCHANGED << inbox, pkts, tasks, locked, closedFlag, 
                                   activeOps, pendingFront, latched, published, 
                                   sent, delivered, dropped, behindFront, i, 
                                   wasEmpty, result >>

w_unlock(self) == /\ pc[self] = "w_unlock"
                  /\ locked' = FALSE
                  /\ pc' = [pc EXCEPT ![self] = "w_wait"]
                  /\ UNCHANGED << inbox, pkts, queueEmptyFlag, tasks, 
                                  closedFlag, activeOps, pendingFront, latched, 
                                  published, sent, delivered, dropped, 
                                  behindFront, i, wasEmpty, result >>

Worker(self) == w_wait(self) \/ w_lock(self) \/ w_enter(self)
                   \/ w_closed(self) \/ w_front(self) \/ w_drain(self)
                   \/ w_check(self) \/ w_exit(self) \/ w_recheck(self)
                   \/ w_reclaim(self) \/ w_unlock(self)

f_wait(self) == /\ pc[self] = "f_wait"
                /\ latched
                /\ pc' = [pc EXCEPT ![self] = "f_enter"]
                /\ UNCHANGED << inbox, pkts, queueEmptyFlag, tasks, locked, 
                                closedFlag, activeOps, pendingFront, latched, 
                                published, sent, delivered, dropped, 
                                behindFront, i, wasEmpty, result >>

f_enter(self) == /\ pc[self] = "f_enter"
                 /\ activeOps' = activeOps + 1
                 /\ pc' = [pc EXCEPT ![self] = "f_closed"]
                 /\ UNCHANGED << inbox, pkts, queueEmptyFlag, tasks, locked, 
                                 closedFlag, pendingFront, latched, published, 
                                 sent, delivered, dropped, behindFront, i, 
                                 wasEmpty, result >>

f_closed(self) == /\ pc[self] = "f_closed"
                  /\ IF closedFlag
                        THEN /\ activeOps' = activeOps - 1
                             /\ pc' = [pc EXCEPT ![self] = "Done"]
                        ELSE /\ pc' = [pc EXCEPT ![self] = "f_set"]
                             /\ UNCHANGED activeOps
                  /\ UNCHANGED << inbox, pkts, queueEmptyFlag, tasks, locked, 
                                  closedFlag, pendingFront, latched, published, 
                                  sent, delivered, dropped, behindFront, i, 
                                  wasEmpty, result >>

f_set(self) == /\ pc[self] = "f_set"
               /\ pendingFront' = FrontPkt
               /\ sent' = (sent \cup {FrontPkt})
               /\ pc' = [pc EXCEPT ![self] = "f_exit"]
               /\ UNCHANGED << inbox, pkts, queueEmptyFlag, tasks, locked, 
                               closedFlag, activeOps, latched, published, 
                               delivered, dropped, behindFront, i, wasEmpty, 
                               result >>

f_exit(self) == /\ pc[self] = "f_exit"
                /\ activeOps' = activeOps - 1
                /\ pc' = [pc EXCEPT ![self] = "Done"]
                /\ UNCHANGED << inbox, pkts, queueEmptyFlag, tasks, locked, 
                                closedFlag, pendingFront, latched, published, 
                                sent, delivered, dropped, behindFront, i, 
                                wasEmpty, result >>

FrontSetter(self) == f_wait(self) \/ f_enter(self) \/ f_closed(self)
                        \/ f_set(self) \/ f_exit(self)

cl_wait(self) == /\ pc[self] = "cl_wait"
                 /\ published
                 /\ pc' = [pc EXCEPT ![self] = "cl_set"]
                 /\ UNCHANGED << inbox, pkts, queueEmptyFlag, tasks, locked, 
                                 closedFlag, activeOps, pendingFront, latched, 
                                 published, sent, delivered, dropped, 
                                 behindFront, i, wasEmpty, result >>

cl_set(self) == /\ pc[self] = "cl_set"
                /\ closedFlag' = TRUE
                /\ pc' = [pc EXCEPT ![self] = "cl_idle"]
                /\ UNCHANGED << inbox, pkts, queueEmptyFlag, tasks, locked, 
                                activeOps, pendingFront, latched, published, 
                                sent, delivered, dropped, behindFront, i, 
                                wasEmpty, result >>

cl_idle(self) == /\ pc[self] = "cl_idle"
                 /\ activeOps = 0
                 /\ pc' = [pc EXCEPT ![self] = "cl_drop"]
                 /\ UNCHANGED << inbox, pkts, queueEmptyFlag, tasks, locked, 
                                 closedFlag, activeOps, pendingFront, latched, 
                                 published, sent, delivered, dropped, 
                                 behindFront, i, wasEmpty, result >>

cl_drop(self) == /\ pc[self] = "cl_drop"
                 /\ dropped' = (dropped \cup Range(inbox) \cup Range(pkts)
                                        \cup (IF pendingFront # NoPacket THEN {pendingFront} ELSE {}))
                 /\ inbox' = <<>>
                 /\ pkts' = <<>>
                 /\ pendingFront' = NoPacket
                 /\ pc' = [pc EXCEPT ![self] = "Done"]
                 /\ UNCHANGED << queueEmptyFlag, tasks, locked, closedFlag, 
                                 activeOps, latched, published, sent, 
                                 delivered, behindFront, i, wasEmpty, result >>

Closer(self) == cl_wait(self) \/ cl_set(self) \/ cl_idle(self)
                   \/ cl_drop(self)

(* Allow infinite stuttering to prevent deadlock on termination. *)
Terminating == /\ \A self \in ProcSet: pc[self] = "Done"
               /\ UNCHANGED vars

Next == Producer
           \/ (\E self \in Workers: Worker(self))
           \/ (\E self \in (IF FrontDescriptor THEN {"front"} ELSE {}): FrontSetter(self))
           \/ (\E self \in (IF Close THEN {"closer"} ELSE {}): Closer(self))
           \/ Terminating

Spec == /\ Init /\ [][Next]_vars
        /\ WF_vars(Producer)
        /\ \A self \in Workers : WF_vars(Worker(self))
        /\ \A self \in (IF FrontDescriptor THEN {"front"} ELSE {}) : WF_vars(FrontSetter(self))
        /\ \A self \in (IF Close THEN {"closer"} ELSE {}) : WF_vars(Closer(self))

Termination == <>(\A self \in ProcSet: pc[self] = "Done")

\* END TRANSLATION

TypeOK ==
    /\ inbox \in Seq(Packets)
    /\ pkts \in Seq(Packets)
    /\ queueEmptyFlag \in BOOLEAN
    /\ tasks \in Nat
    /\ locked \in BOOLEAN
    /\ closedFlag \in BOOLEAN
    /\ activeOps \in Nat
    /\ pendingFront \in Packets \cup {NoPacket}
    /\ latched \in BOOLEAN
    /\ published \in BOOLEAN
    /\ sent \subseteq Packets
    /\ delivered \in Seq(Packets)
    /\ dropped \subseteq Packets
    /\ behindFront \subseteq Packets
    /\ i \in 0..(N + 1)
    /\ wasEmpty \in BOOLEAN
    /\ result \in [Workers -> {"none", "empty", "packet", "stop"}]


Queued == Range(inbox) \cup Range(pkts) \cup (IF pendingFront # NoPacket THEN {pendingFront} ELSE {})

InFlight == IF pc["producer"] \in {"p_closed", "p_push"} THEN {i} ELSE {}

Conservation == Range(delivered) \cup Queued \cup dropped \cup InFlight = sent

Count(s, x) == Cardinality({k \in DOMAIN s : s[k] = x})

Occurrences(x) == Count(delivered, x) + Count(inbox, x) + Count(pkts, x)
                  + (IF pendingFront = x THEN 1 ELSE 0)

NoDuplicates ==
    /\ \A x \in Packets : Occurrences(x) <= 1
    /\ Range(delivered) \cap dropped = {}

DescriptorFirst == delivered # <<>> => delivered[1] \in {Seed, FrontPkt}

InOrder == LET d == SelectSeq(delivered, LAMBDA x : x # FrontPkt) IN \A k \in DOMAIN d : d[k] = k - 1

FrontAhead ==
    \A k \in DOMAIN delivered :
        delivered[k] \in behindFront => \E j \in 1..(k - 1) : delivered[j] = FrontPkt

CloserDone == "closer" \in DOMAIN pc /\ pc["closer"] = "Done"

ClosedStaysEmpty ==
    [][CloserDone => /\ inbox' = <<>>
                     /\ pkts' = <<>>
                     /\ pendingFront' = NoPacket
                     /\ delivered' = delivered]_vars

\* Lost wakeup; with EarlyExit also the early-exit stall.
AllDelivered == <>(pc["producer"] = "Done" /\ inbox = <<>> /\ pkts = <<>>)

\* Lost wakeup only: excludes the early-exit stall.
AllDeliveredUnlessStop == [](\A w \in Workers : result[w] # "stop") => AllDelivered

\* Treated as by design for now: setting the front descriptor never notifies.
\* Not confirmed whether the code intends that.
FrontDelivered == (pendingFront = FrontPkt) ~> (FrontPkt \in Range(delivered))

=============================================================================
