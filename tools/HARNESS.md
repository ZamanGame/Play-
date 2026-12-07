# Frame comparison harness

For proving that a rendering-path change produces the **same pixels**. Three pieces:

1. **Fingerprints** (the default): one log line per sampled frame with a 64-bit hash of the
   presented frame. Tiny, rides the existing diagnostics log, needs no upload plumbing.
2. **PPM dumps**: the actual frames, written to disk, for when a difference has to be
   looked at rather than just detected.
3. `tools/pixdiff.py`: compares two PPM/PNG frames and reports where they differ.

Both capture modes are off unless a config file exists. No UI, no counter, no cost when
disabled (one `fopen` per session).

## Capturing

On the device, create a text file at one of:

```
/sdcard/ZamanGames/framedump.cfg
$EXTERNAL_STORAGE/framedump.cfg
$ZAMAN_FRAMEDUMP/framedump.cfg
```

Keys, one per line, all optional:

```
fpstart=300    # first presented frame to fingerprint (counted from core init)
fpcount=5      # how many frames to fingerprint
fpevery=60     # spacing between fingerprinted frames
start=600      # first frame to write as a PPM file
count=10
every=1
```

Fingerprint lines look like:

```
framefp idx=360 h=9f2c1ab4d5e60718 w=640 hh=448
```

Delete the file to turn everything off.

## The fingerprint is the primary check

Compare the `h=` values between two runs. Same frame in, same hash out, on any build:
identical hashes across the whole set are strong evidence the frames are identical
(64-bit FNV-1a, so a collision on a real change is not a practical concern). A hash that
differs tells you *that* something changed and on which frame index, not where, which is
why the PPM mode exists as the second step.

## Comparing PPM frames

```
python3 tools/pixdiff.py dump_before/frame_00600.ppm dump_after/frame_00600.ppm --out diff.png
```

Exit code 0 = identical, 1 = differences (pixel count, worst channel delta, bounding box,
sample coordinates), 2 = unreadable input. `--tol N` allows a per-channel delta.

## Procedure for a rendering change

1. Pick a deterministic stretch: from core init to frame N with no input (boot logos, intro,
   an idle menu). Avoid physics and RNG.
2. Build A (current code) with the capture code present, capture.
3. Build B (the change), capture the same frame indices.
4. Compare fingerprints. Any mismatch: capture PPMs on both and run `pixdiff.py`.

## Self-test, run it first

Emulation timing is not guaranteed identical between runs. Before trusting any comparison,
capture the **same build twice** with the same settings and compare those two sets. If the
same build disagrees with itself, the frames are not deterministic and this method cannot
prove anything about the change. Report that instead of a result.

## What it does not prove

Identical frames on one scene are evidence for that scene, not for every scene. A change
that only shows up in another mode (garage, menu, a night race) needs its own capture.
State that limit with every result.
