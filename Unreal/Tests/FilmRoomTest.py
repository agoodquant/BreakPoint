"""Exercise the film editor with temporary strike logs. No GPU or movies required."""

import csv
import importlib.util
from pathlib import Path
import re
from tempfile import TemporaryDirectory
import unittest

editor = Path(__file__).resolve().parents[1] / "Tools" / "FilmRoom" / "build.py"
spec = importlib.util.spec_from_file_location("film_player", editor)
room = importlib.util.module_from_spec(spec)
spec.loader.exec_module(room)


class TestFilmRoom(unittest.TestCase):
    def setUp(self):
        scratch = TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.root = Path(scratch.name)
        self.rows = {}
        for number, (markers, _) in room.RALLIES.items():
            self.rows[number] = [self.contact(101 + 90 * n, n) for n in range(1, markers[-1] + 1)]
        hitters = {3: 4, 4: 0, 6: 3, 41: 4, 33: 10, 34: 10, 35: 5,
                   37: 4, 38: 3, 40: 11, 42: 0, 43: 7}
        for number, n in room.FEATURED.items():
            shots = [6, 7] if number == 40 else [n]
            self.rows[number] = [self.contact(301 - 60 * (n - shot), shot) for shot in shots]
            self.rows[number][-1]["player"] = hitters[number]
        for point, angles in room.ANGLES.items():
            for n, camera in angles.items():
                second = next(r for r in self.rows[camera] if r["hit"] == n)
                self.rows[point][n - 1]["player"] = second["player"]
        for number in self.rows:
            self.save(number)

    @staticmethod
    def contact(tick, hit):
        return dict(tick=tick, hit=hit, side=0, player=6, wing=1, stroke=0, kmh=118, rpm=1614,
                    height_cm=94, net_cm=817, prep_ms=242, goal_ms=320, blocked=0, rise=0,
                    volley=0, smash=0)

    def save(self, number):
        folder = self.root / f"{number:02d}-60"
        folder.mkdir(exist_ok=True)
        (folder / "Frames.txt").write_text("1350 60 2700 22")
        rows = self.rows[number]
        with (folder / "Contacts.csv").open("w", newline="") as sink:
            writer = csv.DictWriter(sink, rows[0])
            writer.writeheader()
            writer.writerows(rows)

    def test_recorder_stroke_codes(self):
        flight = Path(__file__).resolve().parents[1] / "Source" / "BreakPoint" / "Flight.h"
        definition = re.search(r"enum class Stroke\s*\{([^}]+)\}", flight.read_text(encoding="utf-8"))
        self.assertIsNotNone(definition)
        names = [field.strip() for field in definition[1].split(",") if field.strip()]
        self.assertEqual({s.name: s.value for s in room.Stroke},
                         {name: i for i, name in enumerate(names)})
        sample = self.contact(3, 1)
        for options, label in (
            (dict(wing=0, stroke=4), "Kick serve"),
            (dict(wing=0, stroke=5), "Kick slice serve"),
            (dict(stroke=2), "Forehand lob"),
            (dict(stroke=3), "Drop shot"),
            (dict(volley=1, stroke=2), "Forehand lob volley"),
            (dict(wing=2, volley=1, stroke=3), "Backhand drop volley"),
            (dict(wing=2, player=4), "One-handed backhand"),
            (dict(wing=2, player=10), "Two-handed backhand"),
            (dict(smash=1, volley=1), "Overhead"),
        ):
            self.assertEqual(room.reading(sample | options)["kind"], label)
        for invalid in (dict(stroke=7), dict(wing=-1), dict(player=-2), dict(wing=0, stroke=2)):
            with self.assertRaises(ValueError):
                room.reading(sample | invalid)

    def test_bidirectional_links(self):
        groups = room.build_collections(self.root)
        total = 0
        for group_index, group in enumerate(groups):
            offset = 0
            for index, clip in enumerate(group["clips"]):
                self.assertEqual(clip["start"], offset)
                offset += clip["count"]
                for link in clip["angles"]:
                    total += 1
                    other = groups[link["tab"]]["clips"][link["index"]]
                    self.assertIn(link["frame"], other["hits"])
                    self.assertIn(link["at"], clip["hits"])
                    back, = [r for r in other["angles"] if r["number"] == link["number"]]
                    self.assertEqual((back["tab"], back["index"]), (group_index, index))
                    self.assertEqual((back["at"], back["frame"]), (link["frame"], link["at"]))
            self.assertEqual(offset, group["frames"])
        self.assertEqual(total, 20)
        self.assertIn("118 km/h", groups[0]["clips"][-1]["notes"][-1])
        page = room.page(groups)
        for marker in ("{{films}}", "{{styles}}", "{{controller}}"):
            self.assertNotIn(marker, page)
        self.assertEqual(page.count("<script>"), 2)

    def test_gap_uses_the_simulation_clock(self):
        for slow in (1, 3):
            records = [self.contact(91, 6), self.contact(91 + 43 * slow, 7)]
            shots = [room.reading(record) for record in records]
            self.assertEqual(room.prepare_notes(["{7[gap]:.3f}"], shots, records, slow),
                             ["0.358"])

    def test_motion_must_match_the_recording(self):
        clips = room.build_collections(self.root)[1]["clips"]
        # A fast pass and a volley appear in the same clip. The selected
        # athlete remains the volleyer throughout both contacts.
        clip = next(c for c in clips if c["id"] == 40)
        mark = clip["impact"]
        readings = []
        for i in range(clip["count"]):
            r = self.rows[40][-1]
            sample = dict(clip=40, frame=i, player=r["player"], slow=clip["slow"],
                          hit=r["hit"] if i == mark else 0, kmh=r["kmh"], rpm=r["rpm"],
                          height_cm=r["height_cm"], racket_kmh=27, path_deg=-8,
                          separation_deg=22, right_lead_cm=-12, hips_cm=84, run_dm_s=35)
            readings.append(sample)
        path = self.root / "Movement.csv"

        def attach(rows):
            with path.open("w", newline="") as sink:
                writer = csv.DictWriter(sink, rows[0])
                writer.writeheader()
                writer.writerows(rows)
            room.attach_movement([clip], path)

        attach(readings)
        self.assertEqual(clip["motion"]["right_lead_cm"][mark], -12)
        self.assertEqual(len(clip["motion"]["racket_kmh"]), clip["count"])
        for change in (dict(player=-1), dict(frame=mark+1), dict(hit=0),
                       dict(slow=1), dict(kmh=60), dict(path_deg=91)):
            edited = readings.copy()
            edited[mark] = edited[mark] | change
            with self.assertRaises(ValueError):
                attach(edited)
        with self.assertRaisesRegex(ValueError, "Wrong frame count"):
            attach(readings[:-1])

    def test_mismatched_ball(self):
        self.rows[42][0]["rpm"] += 1
        self.save(42)
        with self.assertRaisesRegex(ValueError, "Shot 23 differs"):
            room.build_collections(self.root)

    def test_missing_frame(self):
        self.rows[43][0]["tick"] -= 1
        self.save(43)
        with self.assertRaisesRegex(ValueError, "between video frames"):
            room.build_collections(self.root)


if __name__ == "__main__":
    unittest.main()
