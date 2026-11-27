"""Verify imported artwork integrity and the adjacent warning registration."""
import hashlib
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2] / 'assets/vehicles/juniper-stealth-grey'


class JuniperAssetTests(unittest.TestCase):
    def test_source_copies_match_recorded_hashes(self):
        manifest = json.loads((ROOT / 'source-sha256.json').read_text())
        self.assertEqual(len(manifest), 5)
        for name, digest in manifest.items():
            self.assertEqual(hashlib.sha256((ROOT / 'source' / name).read_bytes()).hexdigest(), digest)

    def test_adjacent_variants_share_dimensions_and_are_exact_mirrors(self):
        try:
            from PIL import Image, ImageOps
        except ImportError:
            self.skipTest('Pillow required for artwork checks')
        for suffix in ('', '-grey'):
            with Image.open(ROOT / f'prepared/blind-spot-left{suffix}-wide.png') as left:
                with Image.open(ROOT / f'prepared/blind-spot-right{suffix}-wide.png') as right:
                    self.assertEqual(left.size, (90, 97))
                    self.assertEqual(left.mode, 'RGBA')
                    self.assertEqual(right.tobytes(), ImageOps.mirror(left).tobytes())
                    self.assertEqual(left.getchannel('A').getextrema(), (0, 255))


if __name__ == '__main__':
    unittest.main()
