"""Private-ROM check: every guest frame window opens on vblank and keeps its raster splits.

The runtime runs the CPU, beam and coprocessors to the beam's own V=225 edge
each frame, delivers the NMI there and replays the raster IRQ splits recorded
in the window during deferred scanout. A window that slides off vblank loses
the splits that fall outside it: the title's Mode 7 floor and the race track
then render as Mode 1 garbage in some frames.

Runs the stock title screen into the attract race (1,860 frames, no input; a
scene change under input legitimately ends a chain early) with SNESRECOMP_RASTER_TRACE
and checks every traced frame after boot: the window opened inside vblank
(lines 225-261; past 225 only when the previous frame's last CPU step ran over
the edge, and then only for that one frame), and each HDMA
set the game uses kept one split count (a truncated chain shows up as fewer
splits in some frames of the same scene).
"""
import argparse
import collections
import os
from pathlib import Path
import re
import subprocess

TRACE = re.compile(r"\[fzero-raster\] frame=(\d+) start_v=(\d+) hdma=(\w+) events=(\d+)")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument("--stock", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--frames", type=int, default=1860)
    args = parser.parse_args()
    build, stock, out = args.build.resolve(), args.stock.resolve(), args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    env = {k: v for k, v in os.environ.items() if not k.startswith(("FZERO_", "SNESRECOMP_", "SDL_", "LNG_"))}
    env.update(SNESRECOMP_RASTER_TRACE="1", SNESRECOMP_SAVE_ROOT="s", FZERO_TRACK_PACKS="packs")
    exe = build / ("FZeroSNESRecompHeadless.exe" if os.name == "nt" else "FZeroSNESRecompHeadless")
    proc = subprocess.run([str(exe), str(stock), str(args.frames)], cwd=out, env=env,
                          capture_output=True, text=True)
    (out / "run.log").write_text(proc.stdout + proc.stderr, encoding="utf-8")
    assert proc.returncode == 0, proc.stderr[-3000:]
    rows = [tuple(int(g) if i != 2 else g for i, g in enumerate(m.groups()))
            for m in map(TRACE.match, proc.stderr.splitlines()) if m]
    assert len(rows) >= args.frames - 1, f"only {len(rows)} traced frames"
    starts = {frame: start for frame, start, _, _ in rows if frame >= 1}
    outside = [(f, v) for f, v in starts.items() if not 225 <= v <= 261]
    assert not outside, f"{len(outside)} windows opened outside vblank, first {outside[:8]}"
    late = sorted(f for f, v in starts.items() if v != 225)
    repeated = [f for f in late if f - 1 in late]
    assert not repeated, f"windows stayed off the vblank edge in consecutive frames: {repeated[:8]}"
    counts = collections.defaultdict(collections.Counter)
    for _, _, hdma, events in rows:
        counts[hdma][events] += 1
    torn = {hdma: dict(c) for hdma, c in counts.items() if len(c) > 1}
    assert not torn, f"raster split chains differ within a scene (hdma: {{splits: frames}}): {torn}"
    print(f"vblank windows: {len(rows)} frames, {len(late)} opened late in vblank {late[:8]}; split counts per HDMA set "
          f"{ {h: dict(c) for h, c in sorted(counts.items())} }")


if __name__ == "__main__":
    main()
