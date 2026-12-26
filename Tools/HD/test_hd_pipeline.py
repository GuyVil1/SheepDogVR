"""Focused HD pipeline checks without running Real-ESRGAN or Rewooled."""

import sys

sys.dont_write_bytecode = True

from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from PIL import Image, ImageOps

from hd_atlases import NEAREST, comparison_sheet, edge_padding, read_png, restore_alpha
from hd_pipeline import ROOT, Run, load_manifest, options, run_lock, select, workspace_path


class PipelineTests(unittest.TestCase):
    def test_select_deduplicates_between_levels(self):
        args = options(["--level", "lvl-01", "--level", "Lvl-02", "--image", "Ending_p11_r0055.png",
                        "--category", "mesh", "--min-width", "64", "--max-width", "64", "--dry-run"])
        jobs, pages = select(load_manifest(), args)
        self.assertEqual(list(jobs), ["Ending_p11_r0055.png"])
        self.assertEqual(list(pages), ["Lvl-01/page_06.png", "Lvl-02/page_08.png"])
        self.assertGreater(len(jobs["Ending_p11_r0055.png"]["levels"]), 2)

    def test_alpha_is_exact_and_rgb_is_preserved(self):
        source = Image.new("RGBA", (2, 1))
        source.putdata([(1, 2, 3, 0), (4, 5, 6, 105)])
        raw = Image.new("RGBA", (8, 4), (11, 12, 13, 42))
        result = restore_alpha(source, raw, 4)
        self.assertEqual(result.getchannel("A").tobytes(), source.getchannel("A").resize(raw.size, NEAREST).tobytes())
        self.assertEqual(result.convert("RGB").tobytes(), raw.convert("RGB").tobytes())
        with self.assertRaisesRegex(ValueError, "dimensions"):
            restore_alpha(source, raw.crop((0, 0, 7, 4)), 4)

    def test_gutter_leaves_rectangles_alpha_and_conflicts_unchanged(self):
        atlas = Image.new("RGBA", (5, 1), (32, 64, 96, 0))
        occupied = Image.new("L", atlas.size)
        tiles = []
        for x, color in [(1, (255, 0, 0, 255)), (3, (0, 0, 255, 255))]:
            box = (x, 0, x + 1, 1)
            tile = Image.new("RGBA", (1, 1), color)
            atlas.paste(tile, box)
            occupied.paste(255, box)
            tiles.append((box, tile))
        alpha = atlas.getchannel("A").tobytes()
        # A one-pixel tile extends as a solid color in every direction.
        edge_padding(atlas, tiles, occupied, 1, lambda tile, gutter: ImageOps.pad(
            tile, (3, 3), method=NEAREST))
        self.assertEqual(atlas.getchannel("A").tobytes(), alpha)
        self.assertEqual(atlas.getpixel((0, 0)), (255, 0, 0, 0))
        self.assertEqual(atlas.getpixel((1, 0)), (255, 0, 0, 255))
        self.assertEqual(atlas.getpixel((2, 0)), (32, 64, 96, 0))
        self.assertEqual(atlas.getpixel((4, 0)), (0, 0, 255, 0))

    def test_workspace_rejects_outside_and_relative_paths(self):
        for path in (ROOT / ".." / "outside", Path("relative"), ROOT):
            with self.assertRaises(ValueError):
                workspace_path(path)

    def test_identical_source_and_reference_have_identical_previews(self):
        source = Image.new("RGBA", (2, 1))
        source.putdata([(0, 0, 0, 0), (0, 255, 0, 255)])
        sheet = comparison_sheet([("source", source, source)], "original", (100, 90), 1)
        self.assertEqual(sheet.crop((7, 51, 13, 54)).tobytes(), sheet.crop((53, 51, 59, 54)).tobytes())

    def test_checkpoint_recovers_from_interruption_and_invalidates_dependencies(self):
        temp = TemporaryDirectory(prefix="hd42-test-", dir=workspace_path(ROOT / "05_Temp"))
        directory = workspace_path(Path(temp.name))

        def cleanup():
            workspace_path(directory)
            temp.cleanup()

        self.addCleanup(cleanup)

        def finish(path, color="red"):
            Image.new("RGBA", (2, 2), color).save(path)

        def interrupted(path):
            path.write_bytes(b"incomplete png")
            raise KeyboardInterrupt

        with run_lock(directory):
            first = Run(directory)
            raw = first.artifact("raw/sample.png", finish)
            with self.assertRaises(KeyboardInterrupt):
                first.artifact("checked/sample.png", interrupted, ["raw/sample.png"])
        with run_lock(directory):
            resumed = Run(directory)
            resumed.artifact("raw/sample.png", lambda path: self.fail("Raw checkpoint was not reused"))
            checked = resumed.artifact("checked/sample.png", finish, ["raw/sample.png"])
            self.assertEqual(resumed.counts["raw_cached"], 1)
            self.assertEqual(read_png(checked, (2, 2)).getpixel((0, 0)), (255, 0, 0, 255))
            with self.assertRaises(ValueError):
                read_png(checked, (3, 2))
            raw.write_bytes(b"corrupt png")
            resumed.artifact("raw/sample.png", lambda path: finish(path, "blue"))
            resumed.artifact("checked/sample.png", lambda path: finish(path, "blue"), ["raw/sample.png"])
            self.assertEqual(read_png(checked).getpixel((0, 0)), (0, 0, 255, 255))


if __name__ == "__main__":
    unittest.main()
