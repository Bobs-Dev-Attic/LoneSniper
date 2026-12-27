"""Run with plain Python: python Tests/Editor/test_setup_sounds.py"""

import csv
import os
import re
import sys
import unittest

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
sys.path.insert(0, os.path.join(ROOT, "Content", "Python"))
from setup_sounds import takes_of


def table(name):
    with open(os.path.join(ROOT, "Audio", name), encoding="utf-8") as file:
        return list(csv.DictReader(file))


class SetupSounds(unittest.TestCase):
    def test_takes(self):
        files = ["x/impact_steel_2.wav", "x/impact_steel_far_1.wav", "x/impact_steel_1.wav", "x/impact_steel_10.wav"]
        self.assertEqual(takes_of("impact_steel", files), [files[2], files[0], files[3]])

    def test_every_prompt_has_takes(self):
        self.assertEqual([r["Id"] for r in table("lonesniper-sounds.csv")], [r["Id"] for r in table("takes.csv")])

    def test_code_only_plays_known_sounds(self):
        ids = {r["Id"] for r in table("takes.csv")}
        used = set()
        for folder, _, files in os.walk(os.path.join(ROOT, "Source")):
            for name in files:
                with open(os.path.join(folder, name), encoding="utf-8") as file:
                    used |= set(re.findall(
                        r'TEXT\("((?:rifle|scope|breath|heartbeat|foot|gear|body|player|bullet|impact|ricochet|enemy|amb)_[a-z0-9_]+)"\)',
                        file.read()))
        used |= {f"{kind}_{surface}" for kind, surfaces in
                 {"impact": ("dirt", "wood", "concrete", "steel"), "ricochet": ("dirt", "concrete", "steel")}.items()
                 for surface in surfaces}
        self.assertEqual(used - {"foot_l", "foot_r"}, ids)  # those two are bones


if __name__ == "__main__":
    unittest.main()
