#!/usr/bin/env python3
"""Refresh synthetic Waveshare previews without changing real-world photos."""
import argparse
import os
from pathlib import Path
import subprocess
from PIL import Image
ROOT = Path(__file__).resolve().parents[1]

PREVIEWS = {
    "waveshare-optical-calibration": ("--calibration-grid",),
    "waveshare-optical-trial": ("--calibration-grid", "--optical-correction"),
    "waveshare-minimalistic": ("--preview-minimalistic", "--preview-no-turn-signal", "--preview-no-blind-spots"),
    "waveshare-minimalistic-limit-80": ("--preview-minimalistic", "--preview-no-turn-signal", "--preview-no-blind-spots", "--preview-speed-limit", "80"),
    "waveshare-minimalistic-limit-130": ("--preview-minimalistic", "--preview-no-turn-signal", "--preview-no-blind-spots", "--preview-speed-limit", "130"),
    "waveshare-perspective": ("--preview-perspective", "--preview-no-turn-signal", "--preview-no-blind-spots"),
    "waveshare-perspective-limit-80": ("--preview-perspective", "--preview-no-turn-signal", "--preview-no-blind-spots", "--preview-speed-limit", "80"),
    "waveshare-perspective-limit-130": ("--preview-perspective", "--preview-no-turn-signal", "--preview-no-blind-spots", "--preview-speed-limit", "130"),
    "waveshare-perspective-unrestricted": ("--preview-perspective", "--preview-no-turn-signal", "--preview-no-blind-spots", "--preview-no-speed-limit"),
    "waveshare-minimalistic-unrestricted": ("--preview-minimalistic", "--preview-no-turn-signal", "--preview-no-blind-spots", "--preview-no-speed-limit"),
    "waveshare-perspective-boundaries": ("--preview-perspective", "--preview-no-turn-signal", "--preview-both-blind-spots"),
    "waveshare-perspective-park": ("--preview-perspective", "--preview-park"),
    "dashboard-minimalistic": ("--preview-minimalistic", "--preview-left-turn-signal", "--preview-both-blind-spots"),
    "dashboard-perspective-simulator": ("--preview-perspective", "--preview-left-turn-signal", "--preview-both-blind-spots"),
    "dashboard-perspective-right-signal": ("--preview-perspective", "--preview-right-turn-signal", "--preview-right-blind-spot"),
    "dashboard-perspective-no-signal": ("--preview-perspective", "--preview-no-turn-signal", "--preview-both-blind-spots"),
    "dashboard-perspective-recuperation": ("--preview-perspective", "--preview-no-turn-signal", "--preview-no-blind-spots", "--preview-regeneration"),
}

# Explicitly disable unrelated signals for each comparison. The simulator's
# occupied-lane default is left only; omitting --preview-no-blind-spots selects it.
COMPARISON_STATES = (
    ("park", "Park", ("--preview-park", "--preview-no-autopilot", "--preview-no-turn-signal", "--preview-no-blind-spots")),
    ("drive-80", "Drive (speed limit 80)", ("--preview-no-autopilot", "--preview-no-turn-signal", "--preview-no-blind-spots")),
    ("drive-unrestricted", "Drive (no speed limit — Autobahn)", ("--preview-no-autopilot", "--preview-no-turn-signal", "--preview-no-blind-spots", "--preview-no-speed-limit")),
    ("drive-autopilot", "Drive + Autopilot", ("--preview-no-turn-signal", "--preview-no-blind-spots")),
    ("drive-blind-left", "Drive + blind-spot car left", ("--preview-no-autopilot", "--preview-no-turn-signal")),
    ("drive-blind-left-turn-left", "Drive + blind-spot car left + turn signal left", ("--preview-no-autopilot", "--preview-left-turn-signal")),
    ("drive-turn-left", "Drive + turn signal left", ("--preview-no-autopilot", "--preview-left-turn-signal", "--preview-no-blind-spots")),
)
for layout in ("minimalistic", "perspective"):
    for state, _, options in COMPARISON_STATES:
        PREVIEWS[f"comparison-{layout}-{state}"] = (
            f"--preview-{layout}", "--preview-speed-limit", "80", *options)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("simulator", type=Path)
    args = parser.parse_args()
    for name, options in PREVIEWS.items():
        output = ROOT / "docs/images" / f"{name}.png"
        bitmap = ROOT / ".cache" / f"{name}.bmp"
        bitmap.parent.mkdir(exist_ok=True)
        command = [str(args.simulator.resolve()), "--direct-view", "--preview-connected",
                   "--preview-speed", "75", "--preview-speed-limit", "50",
                   *options, "--screenshot", str(bitmap)]
        subprocess.run(command, check=True, env={**os.environ, "SDL_VIDEODRIVER": "dummy"})
        with Image.open(bitmap) as image:
            assert image.size == (600, 450)
            image.save(output)
        print(f"Updated {output.relative_to(ROOT)}")

if __name__ == "__main__": main()
