"""Verify the shipped fixed-point Markov model and its measured score."""

import hashlib
import math
import struct
import sys
import unittest
from collections import defaultdict
from fractions import Fraction
from itertools import accumulate
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import build_model as model


def expected_comfort(inputs, distributions, length):
    """Propagate exact probabilities to measure the mean over L-2 transitions."""
    starts, transitions = distributions
    mass = {p: n for p, n in zip(model.PAIRS, starts) if n}
    total_score = 0
    for _ in range(length - 2):
        next_mass = defaultdict(int)
        total_score *= model.TICKS
        for pair, mass_at_pair in mass.items():
            for letter, ticks in zip(model.LETTERS, transitions[pair]):
                if ticks:
                    suffix = pair[1] + letter
                    probability = mass_at_pair * ticks
                    next_mass[suffix] += probability
                    pair_score = inputs.pair_scores[suffix]
                    order_score = inputs.order_scores[pair + letter] * model.SCALE
                    total_score += probability * (pair_score + order_score)
        mass = next_mass
    denominator = model.TICKS ** (length - 1) * (length - 2) * 2 * model.SCALE
    return Fraction(total_score, denominator)


class ModelTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.inputs = model.load_inputs()
        cls.coefficients = model.prepare(cls.inputs)
        cls.weighted = model.build(cls.coefficients)
        cls.capped = model.build(cls.coefficients, 100, model.START_CAP, model.NEXT_CAP)

    def test_upstream_values(self):
        self.assertEqual(len(self.inputs.pairs), 669)
        self.assertEqual(len(self.inputs.triples), 8653)
        self.assertEqual(self.inputs.pairs["th"], 100273000000)
        self.assertEqual(self.inputs.triples["the"], 69221160871)
        self.assertEqual(self.inputs.pair_scores["fd"], 944750)
        self.assertEqual(self.inputs.order_scores["fds"], 1)
        self.assertEqual(self.inputs.order_scores["fsd"], 0)

    def test_proportional_allocation(self):
        # Saturating the dominant choice leaves 25536 ticks to divide 2:1.
        self.assertEqual(model.distribute([1000, 2, 1, 0], 40000),
                         [40000, 17024, 8512, 0])
        self.assertEqual(model.distribute([1, 1, 1], 30000), [21846, 21845, 21845])
        self.assertEqual(model.distribute([1000, 1], 32768), [32768, 32768])
        with self.assertRaises(ValueError):
            model.distribute([1, 1, 0], 32000)

    def test_caps_and_closed_graph(self):
        starts, transitions = self.capped
        self.assertEqual(len(starts), 676)
        self.assertEqual(len(transitions), 417)
        self.assertEqual(sum(starts), model.TICKS)
        self.assertGreaterEqual(min(starts), 0)
        self.assertLessEqual(max(starts), model.TICKS // 64)
        for pair, ticks in zip(model.PAIRS, starts):
            if ticks:
                self.assertIn(pair, self.inputs.pairs)
                self.assertIn(pair, transitions)
        for pair, row in transitions.items():
            self.assertEqual(len(row), 26)
            self.assertEqual(sum(row), model.TICKS)
            self.assertGreaterEqual(min(row), 0)
            self.assertLessEqual(max(row), model.TICKS // 8)
            for letter, ticks in zip(model.LETTERS, row):
                if ticks:
                    self.assertIn(pair + letter, self.inputs.triples)
                    self.assertIn(pair[1] + letter, transitions)

    def test_header_matches_inputs(self):
        self.assertEqual(model.HEADER.read_bytes(), model.render(self.coefficients).encode("ascii"))

    def test_previous_capped_model(self):
        # SHA-256 of all little-endian uint32 CDF endpoints in the original
        # strength=1.00, both-caps model, including its 259 all-zero rows.
        starts, transitions = self.capped
        digest = hashlib.sha256(struct.pack("<676I", *accumulate(starts)))
        for pair in model.PAIRS:
            row = transitions.get(pair, [0] * len(model.LETTERS))
            digest.update(struct.pack("<26I", *accumulate(row)))
        self.assertEqual(digest.hexdigest(),
                         "36a9abbf42ce38483385fa4d90152c3a27c0e24df8f6c30acfa794efb9099ff8")

    def test_entropy_at_default_length(self):
        expected = [(model.TICKS, model.TICKS, 17.85078),
                    (model.START_CAP, model.TICKS, 17.73530),
                    (model.TICKS, model.NEXT_CAP, 64.73087),
                    (model.START_CAP, model.NEXT_CAP, 66.00000)]
        for start_cap, next_cap, bits in expected:
            starts, transitions = model.build(self.coefficients, 100, start_cap, next_cap)
            # Maximize the path probability without retaining any password.
            best = {p: n for p, n in zip(model.PAIRS, starts) if n}
            for _ in range(20):
                following = defaultdict(int)
                for pair, prefix_weight in best.items():
                    for letter, ticks in zip(model.LETTERS, transitions[pair]):
                        if ticks:
                            suffix = pair[1] + letter
                            following[suffix] = max(following[suffix], prefix_weight * ticks)
                best = following
            entropy = math.log2(model.TICKS ** 21) - math.log2(max(best.values()))
            self.assertAlmostEqual(entropy, bits, places=5)

    def test_comfort_improves_at_default_length(self):
        baseline = model.build(self.coefficients, 0)
        ordinary = expected_comfort(self.inputs, baseline, 22)
        weighted = expected_comfort(self.inputs, self.weighted, 22)
        self.assertGreater(weighted, ordinary + Fraction(2, 100))
        self.assertAlmostEqual(float(ordinary), 0.73086605, places=7)
        self.assertAlmostEqual(float(weighted), 0.78115777, places=7)
        self.assertAlmostEqual(float(expected_comfort(self.inputs, self.capped, 22)),
                               0.76500974, places=7)


if __name__ == "__main__":
    unittest.main()
