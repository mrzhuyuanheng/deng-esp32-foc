"""Ensure batched commands keep legacy synchronous query/reset semantics."""
import subprocess
import sys

output = subprocess.check_output([sys.argv[1]], text=True)
assert "target=0.010000 V applied=0.000000" in output, output
assert "timing period avg=0 max=0 us n=0; step max=0 us; command max=0 us" in output, output
assert "reads=0 failures=0" in output, output
assert "seq=0" in output and "accepted=0" in output, output
