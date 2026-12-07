#!/usr/bin/env python3
"""Compare two frame dumps pixel by pixel.

Usage:
  pixdiff.py before.png after.png [--tol N] [--out diff.png] [--quiet]

Reports whether the frames are identical, and if not: how many pixels differ,
the worst channel delta, the bounding box of the differences, and the first
few differing coordinates. Exit code 0 = identical (within tolerance),
1 = differences found, 2 = error.

Reads PNG and binary PPM/PGM (P6/P5). Writes an amplified difference image
when --out is given.
"""

import argparse
import sys

import numpy as np
from PIL import Image


def load(path):
    if path.lower().endswith((".ppm", ".pgm")):
        return load_pnm(path)
    img = Image.open(path)
    if img.mode not in ("RGB", "RGBA", "L"):
        img = img.convert("RGBA")
    return np.asarray(img)


def load_pnm(path):
    with open(path, "rb") as f:
        data = f.read()
    # Parse the header: magic, width, height, maxval (whitespace/comments).
    fields = []
    i = 0
    while len(fields) < 4:
        while i < len(data) and data[i : i + 1].isspace():
            i += 1
        if data[i : i + 1] == b"#":
            while i < len(data) and data[i : i + 1] != b"\n":
                i += 1
            continue
        start = i
        while i < len(data) and not data[i : i + 1].isspace():
            i += 1
        fields.append(data[start:i])
    i += 1  # single whitespace after maxval
    magic = fields[0]
    width, height, maxval = int(fields[1]), int(fields[2]), int(fields[3])
    channels = 3 if magic == b"P6" else 1
    if maxval != 255:
        raise SystemExit(f"{path}: only 8-bit PNM is supported (maxval={maxval})")
    need = width * height * channels
    body = data[i : i + need]
    if len(body) < need:
        raise SystemExit(f"{path}: truncated ({len(body)} of {need} bytes)")
    arr = np.frombuffer(body, dtype=np.uint8)
    if channels == 3:
        return arr.reshape(height, width, 3)
    return arr.reshape(height, width)


def describe(arr):
    return f"{arr.shape[1]}x{arr.shape[0]}" + (f"x{arr.shape[2]}" if arr.ndim == 3 else "")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("before")
    ap.add_argument("after")
    ap.add_argument("--tol", type=int, default=0,
                    help="max per-channel delta treated as equal (default 0)")
    ap.add_argument("--out", help="write an amplified diff image here")
    ap.add_argument("--quiet", action="store_true")
    args = ap.parse_args()

    try:
        a = load(args.before)
        b = load(args.after)
    except Exception as exc:  # noqa: BLE001 - report any read failure plainly
        print(f"error: {exc}", file=sys.stderr)
        return 2

    if a.shape != b.shape:
        print(f"DIFFERENT SHAPE: {args.before} is {describe(a)}, "
              f"{args.after} is {describe(b)}")
        return 1

    if a.ndim == 2:
        a = a[:, :, None]
        b = b[:, :, None]

    delta = np.abs(a.astype(np.int16) - b.astype(np.int16))
    per_pixel = delta.max(axis=2)
    diff_mask = per_pixel > args.tol
    n_diff = int(diff_mask.sum())
    total = per_pixel.size

    if n_diff == 0:
        if not args.quiet:
            print(f"IDENTICAL  {describe(a)}  tol={args.tol}")
        return 0

    ys, xs = np.nonzero(diff_mask)
    worst = int(per_pixel.max())
    mean = float(delta[diff_mask].mean()) if n_diff else 0.0
    print(f"DIFFERENT  {describe(a)}  tol={args.tol}")
    print(f"  pixels differing : {n_diff} of {total} ({100.0 * n_diff / total:.4f}%)")
    print(f"  worst channel    : {worst}")
    print(f"  mean delta (diff): {mean:.2f}")
    print(f"  bbox             : x {xs.min()}..{xs.max()}  y {ys.min()}..{ys.max()}")
    order = np.argsort(-per_pixel[ys, xs])
    for k in order[:8]:
        y, x = int(ys[k]), int(xs[k])
        print(f"  ({x},{y})  before={tuple(int(v) for v in a[y, x])}  "
              f"after={tuple(int(v) for v in b[y, x])}")

    if args.out:
        amp = np.clip(per_pixel.astype(np.int32) * 8, 0, 255).astype(np.uint8)
        Image.fromarray(amp, mode="L").save(args.out)
        if not args.quiet:
            print(f"  diff image       : {args.out}")
    return 1


if __name__ == "__main__":
    sys.exit(main())
