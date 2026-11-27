"""Geometry contracts for project-created steering and turn indicators."""

import importlib.util
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]


class ProjectIndicatorAssetTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        # Repository tooling checks also run without optional asset dependencies.
        try:
            import PIL  # noqa: F401
        except ImportError:
            raise unittest.SkipTest("Pillow is required for asset geometry checks")
        spec = importlib.util.spec_from_file_location("native_indicator_assets", ROOT / "scripts/prepare_indicator_assets.py")
        cls.module = importlib.util.module_from_spec(spec)
        sys.modules[spec.name] = cls.module
        spec.loader.exec_module(cls.module)

    def test_project_arrows_are_presized_mirrored_and_have_clean_alpha(self) -> None:
        from PIL import Image, ImageOps
        directory = ROOT / "assets/icons/project/prepared"
        with Image.open(directory / "turn-left.png") as source:
            left = source.convert("RGBA")
        with Image.open(directory / "turn-right.png") as source:
            right = source.convert("RGBA")
        self.assertEqual(left.size, (32, 30))
        self.assertEqual(right.tobytes(), ImageOps.mirror(left).tobytes())
        self.assertEqual(left.getpixel((3, 15))[3], 255)  # arrowhead
        self.assertEqual(left.getpixel((29, 15))[3], 255)  # shaft
        self.assertEqual(left.getpixel((2, 2))[3], 0)  # clear corner
        alphas = set(left.getchannel("A").tobytes())
        self.assertIn(0, alphas)
        self.assertIn(255, alphas)
        self.assertGreater(len(alphas), 10)  # antialiased edges
        for pixel in left.get_flattened_data():
            if pixel[3]:
                self.assertEqual(pixel[:3], (53, 215, 116))

    def test_project_arrow_preparation_needs_no_manual_source(self) -> None:
        from unittest.mock import patch
        with patch.object(self.module, "SOURCE_DIRECTORY", ROOT / "unused-manual-input"):
            image = self.module.project_turn_arrow()
        from PIL import Image
        with Image.open(ROOT / "assets/icons/project/prepared/turn-left.png") as prepared:
            self.assertEqual(prepared.convert("RGBA").tobytes(), image.tobytes())


if __name__ == "__main__":
    unittest.main()
