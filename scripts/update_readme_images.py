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
    "waveshare-true-hud": ("--preview-true-hud", "--preview-no-turn-signal", "--preview-no-blind-spots"),
    "waveshare-true-hud-limit-80": ("--preview-true-hud", "--preview-no-turn-signal", "--preview-no-blind-spots", "--preview-speed-limit", "80"),
    "waveshare-true-hud-limit-130": ("--preview-true-hud", "--preview-no-turn-signal", "--preview-no-blind-spots", "--preview-speed-limit", "130"),
    "waveshare-road-scene": ("--preview-road-scene", "--preview-no-turn-signal", "--preview-no-blind-spots"),
    "waveshare-road-scene-limit-80": ("--preview-road-scene", "--preview-no-turn-signal", "--preview-no-blind-spots", "--preview-speed-limit", "80"),
    "waveshare-road-scene-limit-130": ("--preview-road-scene", "--preview-no-turn-signal", "--preview-no-blind-spots", "--preview-speed-limit", "130"),
    "waveshare-road-scene-unrestricted": ("--preview-road-scene", "--preview-no-turn-signal", "--preview-no-blind-spots", "--preview-no-speed-limit"),
    "waveshare-true-hud-unrestricted": ("--preview-true-hud", "--preview-no-turn-signal", "--preview-no-blind-spots", "--preview-no-speed-limit"),
    "waveshare-road-scene-boundaries": ("--preview-road-scene", "--preview-no-turn-signal", "--preview-both-blind-spots"),
    "waveshare-road-scene-park": ("--preview-road-scene", "--preview-park"),
    "dashboard-true-hud": ("--preview-true-hud", "--preview-left-turn-signal", "--preview-both-blind-spots"),
    "dashboard-road-scene-simulator": ("--preview-road-scene", "--preview-left-turn-signal", "--preview-both-blind-spots"),
    "dashboard-road-scene-right-signal": ("--preview-road-scene", "--preview-right-turn-signal", "--preview-right-blind-spot"),
    "dashboard-road-scene-no-signal": ("--preview-road-scene", "--preview-no-turn-signal", "--preview-both-blind-spots"),
    "dashboard-road-scene-recuperation": ("--preview-road-scene", "--preview-no-turn-signal", "--preview-no-blind-spots", "--preview-regeneration"),
}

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
