"""Check the measured fit and prevent accidental profile/measurement drift."""
import importlib.util
import json
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[2]

@unittest.skipUnless(importlib.util.find_spec('numpy'), 'NumPy required for optional optics checks')
class OpticalProfileTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        spec = importlib.util.spec_from_file_location('fit_optical_profile', ROOT/'scripts/fit_optical_profile.py')
        cls.module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(cls.module)

    def test_measured_profile_is_reproducible_and_matches_firmware(self):
        import numpy as np
        data = json.loads((ROOT/'calibration/combiner-29904.json').read_text(encoding='utf-8'))
        self.assertEqual(len(data['points']), 40)
        result = self.module.fit(data['points'])
        self.assertLess(result['vertical_held_out_rms'], 2)
        self.assertLess(result['vertical_fitted_rms'], result['vertical_uncorrected_rms']/2)
        header = (ROOT/'components/adapters/lvgl_dashboard/include/tesla_headup/adapters/lvgl_dashboard/vertical_optical_warp.hpp').read_text()
        values = re.search(r'bench_optical_profile\{([^}]+)', header).group(1)
        compiled = [float(x.rstrip('F').strip()) for x in values.split(',')]
        np.testing.assert_allclose(compiled, result['coefficients'], atol=1e-5)
        np.testing.assert_allclose(data['fit']['coefficients'], result['coefficients'], atol=1e-8)

    def test_projected_border_ratio_for_new_housing(self):
        import numpy as np
        data = json.loads((ROOT/'calibration/verification-29906.json').read_text())
        points = data['points']
        h = self.module.homography(np.array([p['source'] for p in points]),
                                   np.array([p['photo'] for p in points]))
        header = (ROOT/'components/adapters/lvgl_dashboard/include/tesla_headup/adapters/lvgl_dashboard/vertical_optical_warp.hpp').read_text()
        scale = float(re.search(r'housing_top_width = ([0-9.]+)F', header).group(1))
        def projected_width(y, factor):
            half = 294.5 * factor
            ends = np.array([[299.5-half, y], [299.5+half, y]])
            left, right = self.module.project(h, ends)
            return np.linalg.norm(right-left)
        self.assertAlmostEqual(projected_width(444, 1) / projected_width(5, scale), 1.03, places=6)

    def test_projective_perspective_alone_does_not_create_a_curvature_profile(self):
        import numpy as np
        source = np.array([[20+80*c,25+80*r] for r in range(6) for c in range(8)])
        h = np.array([[.64,.10,379],[-.017,.80,351],[0,.00017,1]])
        observed = self.module.project(h, source)
        points = [dict(source=p.tolist(),photo=q.tolist()) for p,q in zip(source,observed)]
        result = self.module.fit(points)
        np.testing.assert_allclose(result['coefficients'], 0, atol=1e-8)
        self.assertLess(result['vertical_held_out_rms'], 1e-8)
