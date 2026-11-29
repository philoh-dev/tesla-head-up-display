#!/usr/bin/env python3
"""Fit a provisional vertical-only profile from measured grid intersections.

Requires NumPy on the host. Measurements are in the original photograph's pixels;
occluded/low-confidence intersections must be omitted, never invented.
"""
import argparse
import json
from pathlib import Path
import numpy as np


def project(h, points):
    q = np.c_[points, np.ones(len(points))] @ h.T
    return q[:, :2] / q[:, 2, None]


def homography(source, observed):
    def normalize(points):
        center = points.mean(axis=0)
        scale = np.sqrt(2) / np.linalg.norm(points - center, axis=1).mean()
        t = np.array([[scale, 0, -center[0]*scale], [0, scale, -center[1]*scale], [0, 0, 1]])
        return project(t, points), t
    source, ts = normalize(source)
    observed, td = normalize(observed)
    rows = []
    for (x, y), (u, v) in zip(source, observed):
        rows.extend([[-x,-y,-1,0,0,0,u*x,u*y,u], [0,0,0,-x,-y,-1,v*x,v*y,v]])
    _, _, vt = np.linalg.svd(np.array(rows))
    h = np.linalg.inv(td) @ vt[-1].reshape(3,3) @ ts
    return h / h[2,2]


def fit(points):
    if len(points) < 12:
        raise ValueError('At least 12 distributed visible intersections are required')
    source = np.array([p['source'] for p in points], dtype=float)
    observed = np.array([p['photo'] for p in points], dtype=float)
    h = homography(source, observed)
    residual = project(np.linalg.inv(h), observed) - source
    x = (source[:,0] - 300) / 300
    y = (source[:,1] - 225) / 225
    a = np.array([np.ones_like(x), x, y, x*x, x*y, y*y]).T
    coefficients = np.linalg.lstsq(a, residual[:,1], rcond=None)[0]
    if np.linalg.matrix_rank(a) != 6:
        raise ValueError('Intersections do not constrain the profile')
    held_out = []
    for index in range(len(source)):
        keep = np.arange(len(source)) != index
        held_h = homography(source[keep], observed[keep])
        held_residual = project(np.linalg.inv(held_h), observed) - source
        c = np.linalg.lstsq(a[keep], held_residual[keep,1], rcond=None)[0]
        held_out.append(held_residual[index,1] - a[index] @ c)
    return dict(
        homography=h.tolist(), coefficients=coefficients.tolist(),
        source_units='logical panel pixels',
        horizontal_residual_rms=float(np.sqrt(np.mean(residual[:,0]**2))),
        vertical_uncorrected_rms=float(np.sqrt(np.mean(residual[:,1]**2))),
        vertical_fitted_rms=float(np.sqrt(np.mean((residual[:,1] - a @ coefficients)**2))),
        vertical_held_out_rms=float(np.sqrt(np.mean(np.array(held_out)**2))))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('measurements', type=Path)
    args = parser.parse_args()
    data = json.loads(args.measurements.read_text(encoding='utf-8'))
    print(json.dumps(fit(data['points']), indent=2))

if __name__ == '__main__':
    main()
