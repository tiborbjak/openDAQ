#!/usr/bin/env python3
"""Check that the code references of the connection queue model still point at the modelled code.

STEPS lists every modelled step: its PlusCal label, the code it models and anchors that must appear there.
The script checks that:
- each step's anchors appear at its lines in the C++ sources;
- the refs in the comments of each label in ConnectionQueue.tla equal the refs of the label in STEPS;
- each file:line ref in README.md and model-notes.md exists and has its anchors (from STEPS or DOC_ANCHORS).

An anchor is a literal string, or a regex when it starts with "re:".
The anchors of a ref must appear in their listed order; several can share a line.
A step's `prev` anchor must appear within `within` lines before its first line.
It identifies lines with no distinctive text of their own, such as the closing brace that ends a scope.
"""

import argparse
import re
import sys
from collections import namedtuple
from pathlib import Path

FILES = {
    "connection_impl.cpp": "core/opendaq/signal/src/connection_impl.cpp",
    "connection_impl.h": "core/opendaq/signal/include/opendaq/connection_impl.h",
    "input_port_impl.h": "core/opendaq/signal/include/opendaq/input_port_impl.h",
    "signal_impl.h": "core/opendaq/signal/include/opendaq/signal_impl.h",
    "scheduler_impl.cpp": "core/opendaq/scheduler/src/scheduler_impl.cpp",
    "scaling_fb_impl.cpp": "examples/modules/ref_fb_module/modules/ref_fb_module/src/scaling_fb_impl.cpp",
}

Step = namedtuple("Step", "label file lines anchors prev within", defaults=(None, 1))

TRACKER = "ActiveOperationTracker::Scope op(activeOps)"
CLOSE_BRACE = r"re:^\s*\}\s*$"

STEPS = [
    Step("p_enter", "connection_impl.cpp", "109", [TRACKER], prev="ConnectionImpl::pushChain(", within=2),
    Step("p_enter", "connection_impl.cpp", "164", ["latchDescriptors(eventPacket)"]),
    Step("p_closed", "connection_impl.cpp", "112-117", ["closedFlag.load(", "destroyChain(first)"]),
    Step("p_push", "connection_impl.cpp", "119-123", ["inboxTop.load(", "inboxTop.compare_exchange_weak("]),
    Step("p_xchg", "connection_impl.cpp", "125", ["queueEmptyFlag.exchange(false"]),
    Step("p_exit", "connection_impl.cpp", "127", [CLOSE_BRACE], prev="queueEmptyFlag.exchange(false", within=2),
    Step("p_notify", "connection_impl.cpp", "180", ["f(queueWasEmpty)"]),
    Step("p_notify", "signal_impl.h", "984-991",
         ["connectionPtr.enqueueOnThisThread(packet)", "connectionPtr.enqueueWithScheduler(packet)"]),
    Step("p_notify", "input_port_impl.h", "451-489",
         ["::notifyPacketEnqueuedOnThisThread()", "::notifyPacketEnqueuedWithScheduler()"]),
    Step("p_notify", "input_port_impl.h", "433-439",
         ["case PacketReadyNotification::SchedulerQueueWasEmpty:", "if (!queueWasEmpty)",
          "notifyPacketEnqueuedScheduler()"]),
    Step("p_notify", "signal_impl.h", "1000-1001", ["connections.push_back(connectionPtr)", "publishConnectionsSnapshot()"]),
    Step("w_wait", "input_port_impl.h", "180-184", ["notifySchedulerCallback = Work(", "notifyPacketEnqueuedSameThread()"]),
    Step("w_wait", "input_port_impl.h", "411", ["scheduler->scheduleWork(notifySchedulerCallback)"]),
    Step("w_lock", "scaling_fb_impl.cpp", "188", ["getAcquisitionLock()"]),
    Step("w_enter", "connection_impl.cpp", "352", [TRACKER], prev="daqTry([this, &closedBody, &body]", within=2),
    Step("w_closed", "connection_impl.cpp", "355-356", ["closedFlag.load(", "return closedBody()"]),
    Step("w_closed", "connection_impl.cpp", "367-370", ["*packet = nullptr", "OPENDAQ_NO_MORE_ITEMS"]),
    Step("w_front", "connection_impl.cpp", "296-300", ["pendingFrontDescriptor.exchange(nullptr", "packets.emplace_front("]),
    Step("w_drain", "connection_impl.cpp", "304", ["inboxTop.exchange(nullptr"]),
    Step("w_check", "connection_impl.cpp", "374-378", ["if (packets.empty())", "queueEmptyFlag.store(true"]),
    Step("w_check", "connection_impl.cpp", "391-392", ["packets.front().detach()", "packets.pop_front()"]),
    Step("w_check", "scaling_fb_impl.cpp", "197-214", ["while (packet.assigned())", "packet = connection.dequeue()"]),
    Step("w_exit", "connection_impl.cpp", "359", [r"re:^\s*\}\);\s*$"], prev="return body()", within=1),
    Step("w_recheck", "connection_impl.cpp", "381", ["inboxTop.load("]),
    Step("w_reclaim", "connection_impl.cpp", "381", ["queueEmptyFlag.exchange(false"]),
    Step("w_reclaim", "connection_impl.cpp", "388", ["drainInbox()"]),
    Step("w_unlock", "scaling_fb_impl.cpp", "218", [CLOSE_BRACE], prev="outputDomainSignal.sendPackets(", within=1),
    Step("f_wait", "input_port_impl.h", "496-499", ["enqueueLastDescriptor()"]),
    Step("f_wait", "input_port_impl.h", "678", ["connectionRef = connection;"]),
    Step("f_enter", "connection_impl.cpp", "910", [TRACKER],
         prev="if (valueDescriptor.assigned() || domainDescriptor.assigned())", within=2),
    Step("f_closed", "connection_impl.cpp", "911-912", ["closedFlag.load(", "return OPENDAQ_IGNORED"]),
    Step("f_set", "connection_impl.cpp", "916", ["pendingFrontDescriptor.exchange(dataDescriptorEventPacket.detach()"]),
    Step("f_exit", "connection_impl.cpp", "918", [CLOSE_BRACE], prev="old->releaseRef()", within=1),
    Step("cl_wait", "signal_impl.h", "1114-1126", ["publishConnectionsSnapshot()", "internal->closeQueue()"]),
    Step("cl_wait", "signal_impl.h", "1295", ["internal->closeQueue()"]),
    Step("cl_set", "connection_impl.cpp", "661", ["closedFlag.store(true"]),
    Step("cl_idle", "connection_impl.cpp", "662", ["activeOps.waitUntilIdle()"]),
    Step("cl_drop", "connection_impl.cpp", "664-669",
         ["pendingFrontDescriptor.exchange(nullptr", "destroyChain(inboxTop.exchange(nullptr", "packets.clear()"]),
]

# Labels that model no code.
NO_REF_LABELS = set()

# Anchors for doc refs that no step cites.
DOC_ANCHORS = {
    ("connection_impl.cpp", "119"): ["inboxTop.load(std::memory_order_relaxed)"],
    ("connection_impl.cpp", "123"): ["inboxTop.compare_exchange_weak("],
    ("connection_impl.cpp", "152-157"): ["port.getActive()", "data packet dropped"],
    ("connection_impl.cpp", "332-337"): ["catch (...)", "pendingDrainChain = chain", "throw;"],
    ("connection_impl.cpp", "336"): ["pendingDrainChain = chain"],
    ("connection_impl.cpp", "378"): ["queueEmptyFlag.store(true"],
    ("connection_impl.cpp", "910-918"): [TRACKER, "pendingFrontDescriptor.exchange(dataDescriptorEventPacket"],
    ("connection_impl.h", "37-39"): ["one producer role"],
    ("input_port_impl.h", "433-438"): ["case PacketReadyNotification::SchedulerQueueWasEmpty:", "if (!queueWasEmpty)"],
    ("input_port_impl.h", "435-436"): ["if (!queueWasEmpty)", "break;"],
    ("scheduler_impl.cpp", "262"): ["executor->silent_async("],
    ("signal_impl.h", "494-500"): ["getRecursiveConfigLock2()", "sendPacketInternal(packet, true)"],
    ("signal_impl.h", "984-1001"): ["enqueueOnThisThread(packet)", "publishConnectionsSnapshot()"],
    ("signal_impl.h", "1023-1050"): ["::sendPacketInternal(", "for (auto& connection : connections)"],
    ("signal_impl.h", "1124-1126"): ["publishConnectionsSnapshot()", "internal->closeQueue()"],
    ("signal_impl.h", "1304"): ["clearConnections(connections)"],
    ("signal_impl.h", "1306"): ["publishConnectionsSnapshot()"],
}

# A bare ":N" in a doc names this file, unless a file was named earlier on the same line.
DOC_DEFAULT_FILE = "connection_impl.cpp"
DOCS = ["README.md", "model-notes.md"]
SPEC = "ConnectionQueue.tla"

FILE_RE = r"(?:[\w/]+/)?(" + "|".join(re.escape(f) for f in FILES) + r")"
RANGE_RE = r"\d+(?:-\d+)?"
REF_RE = re.compile(FILE_RE + r":(" + RANGE_RE + r"(?:,\s*" + RANGE_RE + r")*)")
BARE_RE = re.compile(r"(?<![\w.]):(" + RANGE_RE + r")\b")
LABEL_RE = re.compile(r"^\s*([A-Za-z_]\w*):(?!=)")
MAX_SHOWN = 5


def parse_range(text):
    first, _, last = text.partition("-")
    return int(first), int(last or first)


def matches(anchor, line):
    if anchor.startswith("re:"):
        return re.search(anchor[3:], line) is not None
    return anchor in line


class Checker:
    def __init__(self, root, spec_dir):
        self.root = root
        self.spec_dir = spec_dir
        self.sources = {}
        self.errors = []

    def source(self, name):
        if name not in self.sources:
            path = self.root / FILES[name]
            try:
                self.sources[name] = path.read_text(encoding="utf-8", errors="replace").splitlines()
            except OSError as e:
                self.sources[name] = None
                self.errors.append(f"{FILES[name]}: cannot read: {e.strerror}")
        return self.sources[name]

    def where(self, name, anchor, prev=None, within=1):
        lines = self.source(name)
        hits = [n for n, line in enumerate(lines, 1) if matches(anchor, line)]
        if prev:
            hits = [n for n in hits if any(matches(prev, line) for line in lines[max(0, n - 1 - within):n - 1])]
        if not hits:
            return "not found anywhere in the file"
        if len(hits) > MAX_SHOWN:
            return f"matches {len(hits)} lines of the file"
        return "now at " + ", ".join(f"{name}:{n}" for n in hits)

    def check_anchors(self, who, name, lines_text, anchors, prev=None, within=1):
        lines = self.source(name)
        if lines is None:
            return
        first, last = parse_range(lines_text)
        if last > len(lines):
            self.errors.append(f"{who}: {name}:{lines_text}: the file has only {len(lines)} lines")
            return
        body = lines[first - 1:last]
        pos, after = 0, None
        for anchor in anchors:
            found = next((i for i in range(pos, len(body)) if matches(anchor, body[i])), None)
            if found is not None:
                pos, after = found, anchor
            elif any(matches(anchor, line) for line in body):
                self.errors.append(f"{who}: expected {anchor!r} after {after!r} (line {first + pos}) "
                                   f"in {name}:{lines_text}; {self.where(name, anchor, prev, within)}")
            else:
                self.errors.append(f"{who}: expected {anchor!r} at {name}:{lines_text}; "
                                   f"{self.where(name, anchor, prev, within)}")
        if prev:
            before = lines[max(0, first - 1 - within):first - 1]
            if not any(matches(prev, line) for line in before):
                self.errors.append(f"{who}: expected {prev!r} within {within} line(s) before {name}:{lines_text}; "
                                   f"{self.where(name, prev)}")

    def check_steps(self):
        for step in STEPS:
            self.check_anchors(step.label, step.file, step.lines, step.anchors, step.prev, step.within)

    def spec_refs(self):
        text = (self.spec_dir / SPEC).read_text(encoding="utf-8")
        start = text.index("--algorithm")
        end = text.index("*)", start)
        first_line = text.count("\n", 0, start) + 1
        refs = {}
        label = None
        for n, line in enumerate(text[start:end].splitlines(), first_line):
            m = LABEL_RE.match(line)
            if m:
                label = m.group(1)
                refs.setdefault(label, set())
            comment = line.partition("\\*")[2]
            for m in REF_RE.finditer(comment):
                if label is None:
                    self.errors.append(f"{SPEC}:{n}: code ref outside a label")
                    continue
                for part in re.split(r",\s*", m.group(2)):
                    refs[label].add((m.group(1), part))
        return refs

    def check_spec(self):
        spec = self.spec_refs()
        table = {}
        for step in STEPS:
            table.setdefault(step.label, set()).add((step.file, step.lines))
        fmt = lambda refs: ", ".join(f"{f}:{r}" for f, r in sorted(refs)) or "none"
        for label in sorted(set(spec) | set(table) | NO_REF_LABELS):
            if label in NO_REF_LABELS:
                if label not in spec:
                    self.errors.append(f"{label}: in NO_REF_LABELS but not a label in {SPEC}")
                elif spec[label] or label in table:
                    self.errors.append(f"{label}: in NO_REF_LABELS but has refs: spec {fmt(spec[label])}, "
                                       f"table {fmt(table.get(label, ()))}")
                continue
            if label not in spec:
                self.errors.append(f"{label}: in the table but not a label in {SPEC}")
            elif label not in table:
                self.errors.append(f"{label}: label in {SPEC} has no table entry (spec cites {fmt(spec[label])})")
            elif spec[label] != table[label]:
                self.errors.append(f"{label}: {SPEC} cites {fmt(spec[label])}, the table has {fmt(table[label])}")

    def check_docs(self):
        known = {}
        for step in STEPS:
            known.setdefault((step.file, step.lines), (step.label, step.anchors, step.prev, step.within))
        count = 0
        for doc in DOCS:
            path = self.spec_dir / doc
            for n, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                refs = []
                for m in REF_RE.finditer(line):
                    refs += [(m.start(), m.group(1), part) for part in re.split(r",\s*", m.group(2))]
                for m in BARE_RE.finditer(line):
                    named = [r for r in refs if r[0] < m.start()]
                    refs.append((m.start(), max(named)[1] if named else DOC_DEFAULT_FILE, m.group(1)))
                for _, name, lines_text in refs:
                    count += 1
                    who = f"{doc}:{n}"
                    if (name, lines_text) in known:
                        label, anchors, prev, within = known[(name, lines_text)]
                        self.check_anchors(f"{who} ({label})", name, lines_text, anchors, prev, within)
                    elif (name, lines_text) in DOC_ANCHORS:
                        self.check_anchors(who, name, lines_text, DOC_ANCHORS[(name, lines_text)])
                    else:
                        self.check_anchors(who, name, lines_text, [])
                        self.errors.append(f"{who}: {name}:{lines_text} has no anchor; add it to DOC_ANCHORS")
        return count


def main():
    here = Path(__file__).resolve().parent
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--root", type=Path, default=here.parents[2], help="tree with the C++ sources")
    parser.add_argument("--spec-dir", type=Path, default=here, help=f"directory with {SPEC} and the docs")
    args = parser.parse_args()

    checker = Checker(args.root.resolve(), args.spec_dir.resolve())
    checker.check_steps()
    checker.check_spec()
    doc_refs = checker.check_docs()

    if checker.errors:
        for error in dict.fromkeys(checker.errors):
            print(error)
        print(f"{len(checker.errors)} problem(s). Re-check the step's code, then update the table in "
              f"{Path(__file__).name} and the comment in {SPEC} together.")
        return 1
    labels = len({s.label for s in STEPS})
    print(f"OK: {len(STEPS)} refs of {labels} steps, the {SPEC} comments and {doc_refs} doc refs match {args.root}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
