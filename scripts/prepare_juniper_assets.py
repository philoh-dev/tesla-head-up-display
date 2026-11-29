"""Prepare LVGL-sized Juniper artwork from the bundled Rive dashboard PNGs.

Run with --import-from <Rive repo> to refresh the byte-for-byte source copies;
without it, preparation is reproducible using only this checkout and Pillow.
"""
import argparse
import hashlib
import json
from pathlib import Path
import shutil

from PIL import Image, ImageOps

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / 'assets/vehicles/juniper-stealth-grey'
FILES = ('myj-sg-elevated-rear.png', 'blind-spot-grey-photo-cutout.png',
         'blind-spot-red-photo-cutout.png', 'park.png', 'autopilot-road-scene-wide.png')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--import-from', type=Path)
    args = parser.parse_args()
    source = ASSETS / 'source'
    prepared = ASSETS / 'prepared'
    source.mkdir(parents=True, exist_ok=True)
    prepared.mkdir(parents=True, exist_ok=True)
    if args.import_from:
        approved = args.import_from / 'assets/vehicle/model-y-juniper-stealth-grey/approved'
        for name in FILES:
            shutil.copyfile(approved / name, source / name)
    derivatives = [
        ('myj-sg-elevated-rear.png', 'perspective-vehicle-wide.png', (88, 108), False),
        ('park.png', 'perspective-park-wide.png', (410, 260), False),
        ('autopilot-road-scene-wide.png', 'autopilot-perspective-wide.png', (44, 43), False),
    ]
    for warning, paint in ((False, 'grey'), (True, 'red')):
        for side in ('left', 'right'):
            derivatives.append((f'blind-spot-{paint}-photo-cutout.png',
                                f'blind-spot-{side}{"" if warning else "-grey"}-wide.png',
                                (90, 97), side == 'right'))
    for original, name, size, mirror in derivatives:
        with Image.open(source / original) as image:
            image = image.convert('RGBA').resize(size, Image.Resampling.LANCZOS)
            if mirror:
                image = ImageOps.mirror(image)
            image.save(prepared / name, optimize=True)
    manifest = {name: hashlib.sha256((source / name).read_bytes()).hexdigest() for name in FILES}
    (ASSETS / 'source-sha256.json').write_text(json.dumps(manifest, indent=2) + '\n')


if __name__ == '__main__':
    main()
