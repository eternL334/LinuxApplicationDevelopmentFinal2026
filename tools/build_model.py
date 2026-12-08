#!/usr/bin/env python3
"""Build the US QWERTY ergopw model from the pinned Engram CSV files."""

import argparse
import csv
import hashlib
from dataclasses import dataclass
from decimal import Decimal
from itertools import accumulate, product
from pathlib import Path
from string import ascii_lowercase


ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / "data"
HEADER = ROOT / "src" / "model.inc"
LETTERS = ascii_lowercase
PAIRS = tuple(a + b for a, b in product(LETTERS, repeat=2))
TICKS = 65536
START_CAP = TICKS // 64
NEXT_CAP = TICKS // 8
SCALE = 1000000  # The most precise Engram pair scores have six decimal places.
MAX_STRENGTH = 200  # Hundredths of the Engram multiplier.
COEFFICIENT_SCALE = 1 << 47

SHA256 = {
    "english-letter-pair-counts-google-ngrams.csv":
        "47ae139a57364af29568cb75d51a1a4dcf2b5b166109b1ad0b7b967b820fab1e",
    "english-letter-triple-counts-google-ngrams.csv":
        "459039a55bfdc02842e8f0fab7ac8c90f9449abd8dd59fce037e605b65581e1c",
    "engram_2key_scores.csv":
        "aa05911e034efc3f17235d550d5dc88690644278b47232e874253381a231a3ff",
    "engram_3key_order_scores.csv":
        "d9edcd4616cfe2342c61f80a7b9004e873f756ce4df0d7be9e3a67897303734a",
}


def read_table(filename, key_field, value_field, scale=1):
    path = DATA / filename
    if hashlib.sha256(path.read_bytes()).hexdigest() != SHA256[filename]:
        raise ValueError(f"{filename}: SHA-256 differs from the pinned source")

    values = {}
    with path.open(encoding="utf-8-sig", newline="") as stream:
        for row in csv.DictReader(stream):
            key = row[key_field].lower()
            if any(letter not in LETTERS for letter in key):
                continue  # Physical position tables include punctuation.
            value = Decimal(row[value_field]) * scale
            if value != int(value) or value < 0 or key in values:
                raise ValueError(f"{filename}: invalid or duplicate entry for {key}")
            values[key] = int(value)
    return values


@dataclass
class Inputs:
    pairs: dict
    triples: dict
    pair_scores: dict
    order_scores: dict


def load_inputs():
    return Inputs(
        read_table("english-letter-pair-counts-google-ngrams.csv", "item_pair", "score"),
        read_table("english-letter-triple-counts-google-ngrams.csv", "item_triple", "score"),
        read_table("engram_2key_scores.csv", "position_pair", "engram_avg4_score", SCALE),
        read_table("engram_3key_order_scores.csv", "position_triple", "engram_order"),
    )


def prune(inputs):
    """Keep the largest closed set of pairs with at least eight continuations."""
    active = set(inputs.pairs)
    while True:
        rows = {pair: [] for pair in active}
        for triple in inputs.triples:
            if triple[:2] in active and triple[1:] in active:
                rows[triple[:2]].append(triple[2])
        retained = {pair for pair, letters in rows.items() if len(letters) * NEXT_CAP >= TICKS}
        if active == retained:
            return rows
        active = retained


def distribute(weights, cap):
    """Quantize a capped proportional distribution, breaking ties by index."""
    pending = [i for i, weight in enumerate(weights) if weight > 0]
    if cap * len(pending) < TICKS:
        raise ValueError("too few positive weights for the probability cap")

    ticks = [0] * len(weights)
    remaining = TICKS
    while pending:
        total = sum(weights[i] for i in pending)
        saturated = {i for i in pending if remaining * weights[i] >= cap * total}
        if saturated:
            for i in saturated:
                ticks[i] = cap
            remaining -= cap * len(saturated)
            pending = [i for i in pending if i not in saturated]
        else:
            # The remaining exact shares are strictly below the cap. Even a
            # largest-remainder award can only round them up to that cap.
            remainders = []
            for i in pending:
                ticks[i], remainder = divmod(remaining * weights[i], total)
                remainders.append((remainder, i))
            leftovers = TICKS - sum(ticks)
            remainders.sort(key=lambda row: (-row[0], row[1]))
            for _, i in remainders[:leftovers]:
                ticks[i] += 1
            break
    if sum(ticks) != TICKS or max(ticks) > cap:
        raise ValueError("invalid quantized distribution")
    return ticks


def source_coefficients(inputs, rows):
    """Unscaled weights are intercept + strength * slope, with strength in hundredths."""
    starts = [(0, 0)] * len(PAIRS)
    for i, pair in enumerate(PAIRS):
        if pair in rows:
            count = inputs.pairs[pair]
            starts[i] = (100 * SCALE * count, inputs.pair_scores[pair] * count)
    transitions = {}
    for pair, letters in rows.items():
        row = [(0, 0)] * len(LETTERS)
        for c in letters:
            triple = pair + c
            count = inputs.triples[triple]
            comfort_sum = inputs.pair_scores[triple[1:]] + SCALE * inputs.order_scores[triple]
            row[ord(c) - ord("a")] = (200 * SCALE * count, comfort_sum * count)
        transitions[pair] = row
    return starts, transitions


def scale_row(coefficients):
    """Fit weights and their 65536-tick products in uint64_t for every strength."""
    maximum_sum = sum(a + MAX_STRENGTH * b for a, b in coefficients)

    def rounded(value):
        return (2 * COEFFICIENT_SCALE * value + maximum_sum) // (2 * maximum_sum)

    scaled = [(rounded(a), rounded(b)) for a, b in coefficients]
    # Each coefficient contributes at most half a unit of rounding error.
    # The largest row has 676 entries, so the sum stays well below 2**48.
    if sum(a + MAX_STRENGTH * b for a, b in scaled) * TICKS >= 1 << 64:
        raise ValueError("scaled row exceeds uint64_t at maximum strength")
    return scaled


def row_ticks(coefficients, strength, cap):
    return distribute([a + strength * b for a, b in coefficients], cap)


def build(coefficients, strength=100, start_cap=TICKS, next_cap=TICKS):
    starts, transitions = coefficients
    return (row_ticks(starts, strength, start_cap),
            {pair: row_ticks(row, strength, next_cap) for pair, row in transitions.items()})


def render(coefficients):
    start, transitions = build(coefficients)
    lines = ["/* Generated by tools/build_model.py from the Engram tables. See data/README.md. */",
             "static const uint32_t ergopw_start[676] = {"]
    endpoints = list(accumulate(start))
    for i in range(0, len(endpoints), 13):
        lines.append("    " + ", ".join(map(str, endpoints[i:i + 13])) + ",")
    lines.extend(["};", "", "static const uint32_t ergopw_next[676][26] = {"])
    for i, pair in enumerate(PAIRS):
        if pair in transitions:
            values = ", ".join(map(str, accumulate(transitions[pair])))
            lines.append(f"    [{i}] = {{{values}}}, /* {pair} */")
    lines.extend(["};", "", "static const uint64_t ergopw_start_coeffs[676][2] = {"])
    starts, rows = coefficients
    for i, (a, b) in enumerate(starts):
        if a:
            lines.append(f"    [{i}] = {{{a}, {b}}}, /* {PAIRS[i]} */")
    lines.extend(["};", "", "static const uint64_t ergopw_next_coeffs[676][26][2] = {"])
    for i, pair in enumerate(PAIRS):
        if pair in rows:
            lines.append(f"    [{i}] = {{ /* {pair} */")
            for j, (a, b) in enumerate(rows[pair]):
                if a:
                    lines.append(f"        [{j}] = {{{a}, {b}}},")
            lines.append("    },")
    lines.append("};\n")
    return "\n".join(lines)


def prepare(inputs):
    starts, transitions = source_coefficients(inputs, prune(inputs))
    return scale_row(starts), {pair: scale_row(row) for pair, row in transitions.items()}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="check the committed header without writing")
    args = parser.parse_args()
    try:
        inputs = load_inputs()
        content = render(prepare(inputs)).encode("ascii")
        if args.check:
            if HEADER.read_bytes() != content:
                raise ValueError("src/model.inc differs from the model built from the pinned inputs")
        else:
            HEADER.write_bytes(content)
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
