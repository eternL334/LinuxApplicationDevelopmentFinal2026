"""Verify every supported strength and cap against unscaled corpus weights.

An optional command emits the C implementation's little-endian cumulative
uint32 endpoints (for example: ./test_ergopw --dump-profiles).
"""

import io
import struct
import subprocess
import sys
from itertools import accumulate
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import build_model as model


def source_rows(inputs):
    """Derive counts and comfort directly from the CSV values, independently of scaling."""
    starts, transitions = model.prepare(inputs)
    start_counts = [inputs.pairs[p] if p in transitions else 0 for p in model.PAIRS]
    start_scores = [inputs.pair_scores[p] for p in model.PAIRS]
    yield "start", start_counts, start_scores, model.SCALE, model.START_CAP, starts
    for pair in sorted(transitions):
        triples = [pair + letter for letter in model.LETTERS]
        counts = [inputs.triples.get(t, 0) if t[1:] in transitions else 0 for t in triples]
        scores = [inputs.pair_scores[t[1:]] + model.SCALE * inputs.order_scores[t] for t in triples]
        yield pair, counts, scores, 2 * model.SCALE, model.NEXT_CAP, transitions[pair]


def check(command):
    rows = list(source_rows(model.load_inputs()))
    actual = None
    if command:
        actual = io.BytesIO(subprocess.check_output(command))
    for strength in range(model.MAX_STRENGTH + 1):
        for name, counts, scores, scale, cap, coefficients in rows:
            # The common denominator divides out. All subsequent arithmetic,
            # including largest-remainder tie resolution, uses exact integers.
            raw = [n * (100 * scale + strength * score) for n, score in zip(counts, scores)]
            fixed = [a + strength * b for a, b in coefficients]
            for limit in (model.TICKS, cap):
                expected = model.distribute(raw, limit)
                if model.distribute(fixed, limit) != expected:
                    raise ValueError(f"scaled model mismatch, row={name}, k={strength}, cap={limit}")
                if actual is not None:
                    packed = struct.pack(f"<{len(expected)}I", *accumulate(expected))
                    if actual.read(len(packed)) != packed:
                        raise ValueError(f"C model mismatch, row={name}, k={strength}, cap={limit}")
    if actual is not None and actual.read(1):
        raise ValueError("unexpected extra bytes in C model dump")


if __name__ == "__main__":
    check(sys.argv[1:])
    print("All 201 strengths and four cap combinations match the original corpus weights.")
