"""Validate the sole board profile and isolated SDK configuration."""
from pathlib import Path
import subprocess
import tempfile
import unittest
ROOT = Path(__file__).resolve().parents[2]
FIRMWARE = ROOT / "firmware"

class BoardProfileTests(unittest.TestCase):
    def select(self, *settings):
        with tempfile.TemporaryDirectory() as directory:
            script = Path(directory) / "select.cmake"
            script.write_text("cmake_minimum_required(VERSION 3.24)\n" + "\n".join(settings) + "\n" +
                f'include("{FIRMWARE.as_posix()}/cmake/board_profile.cmake")\n' +
                'message("profile=${TESLA_HEADUP_BOARD_PROFILE};target=${IDF_TARGET};sdkconfig=${SDKCONFIG};defaults=${TESLA_HEADUP_BOARD_DEFAULTS}")\n')
            return subprocess.run(["cmake", "-P", str(script)], capture_output=True, text=True)

    def test_default_is_waveshare_v2(self):
        result = self.select()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("profile=waveshare_241_v2;target=esp32s3", result.stderr)
        self.assertIn("boards/waveshare_241_v2/sdkconfig.defaults", result.stderr)
        self.assertIn("/sdkconfig;", result.stderr)

    def test_explicit_sdkconfig_is_preserved(self):
        result = self.select('set(SDKCONFIG "sdkconfig.custom")')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("sdkconfig=sdkconfig.custom;", result.stderr)

    def test_unknown_board_and_wrong_target_are_rejected(self):
        for setting in ('set(TESLA_HEADUP_BOARD_PROFILE "unsupported")',
                        'set(TESLA_HEADUP_BOARD_PROFILE "../other")', 'set(IDF_TARGET "esp32")'):
            self.assertNotEqual(self.select(setting).returncode, 0)

    def test_memory_defaults_match_the_board(self):
        config = (FIRMWARE / "boards/waveshare_241_v2/sdkconfig.defaults").read_text()
        for key in ("ESPTOOLPY_FLASHSIZE_16MB", "ESPTOOLPY_FLASHMODE_QIO", "SPIRAM_MODE_OCT", "SPIRAM_USE_MALLOC"):
            self.assertIn(f"CONFIG_{key}=y", config)

if __name__ == "__main__": unittest.main()
