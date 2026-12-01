"""Check production telemetry against the host scheduler's injected target timing."""
import re
import subprocess
import sys

run = subprocess.run([sys.argv[1]], capture_output=True, text=True, check=True)
match = re.search(r"target_apply avg=\d+ max=(\d+) us samples=(\d+)", run.stdout)
assert match and int(match[2]) > 0, run.stdout
latency = int(match[1])
# Host RX dispatches at the end of a control period. A post-move target must
# wait a further period for loopFOC; the same-cycle mode need not wait it.
if sys.argv[2] == "deferred":
    assert latency >= 1000, f"FOC application reported too early: {latency} us"
else:
    assert 0 < latency < 1000, f"same-cycle target unexpectedly delayed: {latency} us"
