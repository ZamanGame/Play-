# Frame comparison harness

For proving that a rendering-path change produces the **same pixels**. Two pieces:

1. `framedump` (built into the core, off by default) writes raw PPM frames from the
   presented framebuffer.
2. `tools/pixdiff.py` compares two frames and reports any difference.

Nothing here runs unless a config file exists. There is no UI, no counter and no cost
when disabled (one `fopen` attempt per session).

## Capturing

On the device, create a text file (any one of these paths works):

```
/sdcard/ZamanGames/framedump.cfg
$EXTERNAL_STORAGE/framedump.cfg
$ZAMAN_FRAMEDUMP/framedump.cfg
```

Contents, one key per line:

```
start=600      # first presented frame to write (counted from core init)
count=10       # how many frames to write
every=1        # write every Nth frame from start
```

Frames land in `dump/frame_00000.ppm` next to the config file, as `P6`, top-down,
RGB8 at the presented size (crt width x crt height x res factor).

Delete the config file to turn it off.

## Comparing

```
python3 tools/pixdiff.py dump_before/frame_00600.ppm dump_after/frame_00600.ppm --out diff.png
```

Exit code 0 = identical, 1 = differences (reported with pixel count, worst channel
delta, bounding box and sample coordinates), 2 = unreadable input. `--tol N` allows a
per-channel delta.

## Procedure for a rendering change

1. Pick a deterministic stretch of the game: from core init to frame N with no input
   (boot logos, intro, a menu that idles). Avoid anything with physics or RNG.
2. Build A (current code) with `framedump` present, capture frames N..N+k.
3. Build B (the change) with `framedump` present, capture the same frames.
4. `pixdiff.py` each pair. All must be identical.

## Self-test, run it first

Emulation timing is not guaranteed identical between runs, so before trusting any
comparison, capture the **same build twice** with the same settings and diff those two
dumps. If the same build disagrees with itself, the frames are not deterministic and
this method cannot prove anything about the change; report that instead of a result.

## What it does not prove

Identical frames on one scene are evidence for that scene, not for every scene. A
change that only shows up in a different game mode (garage, menu, a night race) needs
its own capture. State that limit with every result.
