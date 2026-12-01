#!/usr/bin/env python3
"""Check a zero-target UART workload run; see examples/08_current_torque/README.md."""
import argparse
import re
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("log", type=Path)
parser.add_argument("--max-gap-us", type=int, default=5000)
parser.add_argument("--max-apply-us", type=int)
parser.add_argument("--expected-seq", type=int)
args = parser.parse_args()
# Reset can leave partial ROM UART bytes before the UTF-8 application log.
text = args.log.read_text(encoding="utf-8", errors="replace")
periods = [int(value) for value in re.findall(r"timing period avg=\d+ max=(\d+)", text)]
failures = [int(value) for value in re.findall(r"M0 I2C .*failures=(\d+)", text)]
if len(periods) != 2 or len(failures) != 2:
    raise SystemExit("FAIL: expected both idle and UART workload timing/I2C observations")
if text.count("Iq_set=") < 1:
    raise SystemExit("FAIL: no status reply")
if any(failures):
    raise SystemExit(f"FAIL: I2C read errors: {failures}")
if max(periods) >= args.max_gap_us:
    raise SystemExit(f"FAIL: control gaps {periods} us exceed test limit {args.max_gap_us} us")
applied = re.findall(r"target_apply avg=\d+ max=(\d+) us samples=\d+ seq=(\d+).*accepted=(\d+)", text)
if args.max_apply_us is not None or args.expected_seq is not None:
    if len(applied) < 2:
        raise SystemExit("FAIL: missing target application diagnostics")
    latency, sequence, accepted = map(int, applied[-1])
    if sequence != accepted or (args.expected_seq is not None and sequence != args.expected_seq):
        raise SystemExit(f"FAIL: latest target not applied: seq={sequence}, accepted={accepted}")
    if args.max_apply_us is not None and latency >= args.max_apply_us:
        raise SystemExit(f"FAIL: target application latency {latency} us")
    print(f"PASS: target seq={sequence}, max application latency={latency} us")
targets = re.findall(r"M0 target=([\d.eE+-]+) A applied=([\d.eE+-]+)", text)
if not targets or tuple(map(float, targets[-1])) != (0.0, 0.0):
    raise SystemExit("FAIL: final target is not zero")
print(f"PASS: idle/load max control gaps {periods} us; status received; no I2C read failures")
