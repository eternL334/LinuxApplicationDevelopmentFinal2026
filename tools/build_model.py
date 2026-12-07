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


def build(inputs, rows, ergonomic=True):
    """Return tick counts. The baseline uses identically pruned and capped rows."""
    start_weights = [inputs.pairs[p] if p in rows else 0 for p in PAIRS]
    if ergonomic:
        start_weights = [weight * (SCALE + inputs.pair_scores[pair])
                         for pair, weight in zip(PAIRS, start_weights)]
    start = distribute(start_weights, START_CAP)
    transitions = {}
    for pair, letters in rows.items():
        weights = [0] * len(LETTERS)
        for c in letters:
            triple = pair + c
            weight = inputs.triples[triple]
            if ergonomic:
                pair_score = inputs.pair_scores[triple[1:]]
                order_score = SCALE * inputs.order_scores[triple]
                weight *= 2 * SCALE + pair_score + order_score
            weights[ord(c) - ord("a")] = weight
        transitions[pair] = distribute(weights, NEXT_CAP)
    return start, transitions


def render(start, transitions):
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
    lines.append("};\n")
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="check the committed header without writing")
    args = parser.parse_args()
    try:
        inputs = load_inputs()
        content = render(*build(inputs, prune(inputs))).encode("ascii")
        if args.check:
            if HEADER.read_bytes() != content:
                raise ValueError("src/model.inc differs from the model built from the pinned inputs")
        else:
            HEADER.write_bytes(content)
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
