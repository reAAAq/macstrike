"""Count rendered and displayed frames within a Metal host-time interval."""
import argparse
import csv
import math
import statistics
import sys
from pathlib import Path


def parse(lines):
    events = {"render": [], "tick": [], "present": []}
    for line in lines:
        if not line.startswith("[MetalTrace] "):
            continue
        _, event, frame, *values = line.split()
        events[event].append((int(frame), *map(float, values)))
    return events


def summarize(events, start, end):
    if end <= start:
        raise ValueError("Empty sampling period")
    duration = end - start
    render = [i for i, t in events["render"] if start <= t < end]
    ticks = [i for i, t, _, _ in events["tick"] if start <= t < end]
    submitted = [t for _, s, t in events["present"] if start <= s < end]
    # Handlers can run later or out of order. Filter by the display timestamp
    # itself, including frames submitted just before the sampling period.
    shown = sorted((t, i) for i, _, t in events["present"] if t > 0 and start <= t < end)
    delays = [(t - s) * 1000 for _, s, t in events["present"] if t > 0 and start <= t < end]
    times = sorted({t for t, _ in shown})
    gaps = sorted((b - a) * 1000 for a, b in zip(times, times[1:]))

    def percentile(p):
        return round(gaps[math.ceil(len(gaps) * p) - 1], 3) if gaps else None

    return dict(seconds=round(duration, 4), render_fps=round(len(render) / duration, 2),
                ticks_per_sec=round(len(ticks) / duration, 2), empty_ticks=ticks.count(0),
                present_fps=round(len(submitted) / duration, 2), dropped=submitted.count(0),
                shown_fps=round(len(times) / duration, 2),
                distinct_source_frames=len({i for _, i in shown}), display_times=len(times),
                p50_ms=percentile(.50), p95_ms=percentile(.95), p99_ms=percentile(.99),
                worst_ms=percentile(1),
                median_submit_to_present_ms=round(statistics.median(delays), 3) if delays else None)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--samples", type=Path, help="Lines of label, start and end in host seconds, space-separated")
    parser.add_argument("--per-second", action="store_true")
    args = parser.parse_args()
    with args.log.open(errors="replace") as log:
        events = parse(log)
    if not events["render"]:
        parser.error("No render events found. Enable -metal_present_trace.")
    first, last = events["render"][0][1], events["render"][-1][1]
    periods = [("whole_run", first, last)]
    if args.samples:
        periods = [(label, float(a), float(b)) for label, a, b in
                   (line.split() for line in args.samples.read_text().splitlines() if line.strip())]

    writer = None
    for label, a, b in periods:
        if a < first or b > last:
            parser.error(f"{label} outside trace range {first} to {last}")
        spans = [(label, a, b)]
        if args.per_second:
            spans.extend((f"{label}-{i + 1}", a + i, a + i + 1) for i in range(int(b - a)))
        for name, start, end in spans:
            row = dict(label=name, **summarize(events, start, end))
            if writer is None:
                writer = csv.DictWriter(sys.stdout, fieldnames=list(row))
                writer.writeheader()
            writer.writerow(row)


if __name__ == "__main__":
    main()
