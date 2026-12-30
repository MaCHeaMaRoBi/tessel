#!/usr/bin/env python3
"""Render PS4 startup timeline marks from launcher.log as an SVG.

The launcher emits lightweight marks with src/startup_timeline.cpp:

    timeline: launcher:init t=0ms
    timeline: launcher:ui t=41ms
    ...
    timeline: game:display_ready t=40218ms

This tool keeps the latest process run, chooses the launch-to-display span when
present (or the launcher startup span), and renders a horizontal timeline SVG.
No third-party dependencies are required.
"""
import argparse
import hashlib
import html
import re
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import Iterable, List, Optional, Sequence, Tuple


@dataclass(frozen=True)
class Mark:
    phase: str
    ms: int


@dataclass(frozen=True)
class Span:
    phase: str
    start_ms: int
    end_ms: int

    @property
    def duration_ms(self) -> int:
        return self.end_ms - self.start_ms


LINE_RE = re.compile(r"^\s*timeline:\s+(.+?)\s+t=(\d+)ms\s*$")


def parse_marks(lines: Iterable[str]) -> List[List[Mark]]:
    """Parse timeline marks and split appended logs into launcher runs."""
    runs: List[List[Mark]] = []
    current: List[Mark] = []
    for line in lines:
        match = LINE_RE.match(line.rstrip("\r\n"))
        if not match:
            continue
        phase = match.group(1).strip()
        try:
            ms = int(match.group(2))
        except ValueError:
            continue
        if phase == "launcher:init":
            if current:
                runs.append(current)
            current = []
        current.append(Mark(phase, ms))
    if current:
        runs.append(current)
    return runs


def _index_of(marks: Sequence[Mark], phase: str, start: int = 0) -> int:
    for i in range(start, len(marks)):
        if marks[i].phase == phase:
            return i
    return -1


def select_run(runs: Sequence[Sequence[Mark]], view: str = "auto") -> Sequence[Mark]:
    """Choose the latest launcher run. For launch/auto views, prefer the latest
    run that actually contains launch activity (the launcher relaunches after a
    game exits and appends a fresh startup-only run to the same log)."""
    if not runs:
        raise ValueError("no timeline marks found")
    if view == "launcher":
        return runs[-1]
    launch_phases = ("launch:request", "launch:prepare", "jvm:load")
    for run in reversed(runs):
        if any(m.phase in launch_phases for m in run):
            return run
    return runs[-1]


def select_intervals(marks: Sequence[Mark], view: str = "auto") -> Tuple[List[Span], str]:
    """Choose a timeline span and return positive-duration phase spans.

    Launch spans prefer launch:request -> game:display_ready, falling back to
    launch:prepare or jvm:load. The launcher startup span runs from
    launcher:init to launcher:loop. Returns (spans, selected_view).
    """
    if len(marks) < 2:
        raise ValueError("need at least two timeline marks")
    if view not in ("auto", "launch", "launcher"):
        raise ValueError(f"unknown view: {view}")

    selected = view
    if view == "auto":
        if any(m.phase in ("launch:request", "launch:prepare", "jvm:load")
               for m in marks):
            selected = "launch"
        else:
            selected = "launcher"

    start_phase = "launcher:init" if selected == "launcher" else "launch:request"
    start_idx = _index_of(marks, start_phase)
    if start_idx < 0 and selected == "launch":
        for candidate in ("launch:prepare", "launch:loading", "jvm:load"):
            start_idx = _index_of(marks, candidate)
            if start_idx >= 0:
                break
    if start_idx < 0:
        start_idx = 0

    end_idx = -1
    if selected == "launch":
        end_idx = _index_of(marks, "game:display_ready", start_idx + 1)
        if end_idx < 0:
            end_idx = len(marks) - 1
    else:
        end_idx = _index_of(marks, "launcher:loop", start_idx + 1)
        if end_idx < 0:
            # If launcher:loop wasn't reached yet, end at the last mark.
            end_idx = len(marks) - 1

    if end_idx <= start_idx:
        raise ValueError("not enough marks for the selected timeline span")

    spans: List[Span] = []
    for i in range(start_idx, end_idx):
        start = marks[i].ms
        end = marks[i + 1].ms
        if end < start:
            continue
        if end == start:
            continue
        spans.append(Span(marks[i].phase, start, end))
    if not spans:
        raise ValueError("selected timeline span has zero duration")
    return spans, selected


def format_ms(ms: float) -> str:
    if ms >= 1000.0:
        if ms >= 10000.0:
            return f"{ms / 1000.0:.1f} s"
        return f"{ms / 1000.0:.2f} s"
    if ms >= 100.0:
        return f"{ms:.0f} ms"
    return f"{ms:.1f} ms"


def _phase_color(phase: str) -> str:
    if phase.startswith("launcher:"):
        return "#4fb3a8"
    if phase.startswith("launch:"):
        return "#8fd14f"
    if phase.startswith("jvm:"):
        return "#f6b44b"
    if phase.startswith("game:"):
        return "#f07f62"
    digest = hashlib.sha1(phase.encode("utf-8")).digest()
    hue = digest[0] % 360
    return f"hsl({hue},60%,62%)"


def render_svg(marks: Sequence[Mark], *, view: str = "auto",
               title: Optional[str] = None, width: int = 1360) -> str:
    spans, selected = select_intervals(marks, view=view)
    t0 = spans[0].start_ms
    end_ms = spans[-1].end_ms
    total = end_ms - t0
    if total <= 0:
        raise ValueError("timeline total duration must be positive")

    label_w = 230.0
    plot_x = 250.0
    plot_w = 1000.0
    duration_x = 1262.0
    row_h = 30.0
    top = 104.0
    bottom = 58.0
    height = top + len(spans) * row_h + bottom

    if title is None:
        if selected == "launch":
            title = "Tessel PS4 startup timeline \u2014 launch to display"
        else:
            title = "Tessel PS4 startup timeline \u2014 launcher startup"
    esc = html.escape

    lines: List[str] = []
    lines.append('<?xml version="1.0" encoding="UTF-8"?>')
    lines.append(
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" '
        f'height="{height:.0f}" viewBox="0 0 {width} {height:.0f}" '
        f'role="img" aria-label="{esc(title)}">'
    )
    lines.append("<style>")
    lines.append(
        "text{font-family:Verdana,DejaVu Sans,sans-serif;fill:#e9f3ef}"
        ".title{font-size:18px;font-weight:700}"
        ".sub{font-size:12px;fill:#9eb3aa}.label{font-size:11px}"
        ".dur{font-size:11px;fill:#d8e5df}.axis{font-size:10px;fill:#8fa59c}"
        ".meta{font-size:11px;fill:#8fa59c}rect.row{stroke:#101715;stroke-width:0.7}"
        "rect.row:hover{stroke:#ffffff;stroke-width:1.5}"
    )
    lines.append("</style>")
    lines.append(f'<rect width="{width}" height="{height:.0f}" fill="#101715"/>')
    lines.append(f'<text class="title" x="16" y="27">{esc(title)}</text>')
    summary = (
        f"{format_ms(total)} across {len(spans)} spans"
        f" \u00b7 start t={t0}ms \u00b7 end t={end_ms}ms"
    )
    lines.append(f'<text class="sub" x="16" y="47">{esc(summary)}</text>')

    # Axis ticks and faint gridlines.
    for i in range(5):
        frac = i / 4.0
        tx = plot_x + plot_w * frac
        label_ms = t0 + total * frac
        lines.append(
            f'<line x1="{tx:.2f}" y1="{top - 8:.1f}" x2="{tx:.2f}" '
            f'y2="{top + len(spans) * row_h:.1f}" stroke="#2c3b36" '
            f'stroke-width="1"/>'
        )
        anchor = "start" if i == 0 else ("end" if i == 4 else "middle")
        lines.append(
            f'<text class="axis" x="{tx:.2f}" y="{top - 13:.1f}" '
            f'text-anchor="{anchor}">{esc(format_ms(label_ms))}</text>'
        )

    for idx, span in enumerate(spans):
        y = top + idx * row_h
        dur = span.duration_ms
        x = plot_x + (span.start_ms - t0) / total * plot_w
        w = max(2.0, dur / total * plot_w)
        if x + w > plot_x + plot_w:
            w = max(2.0, plot_x + plot_w - x)
        bar_y = y + 4.0
        bar_h = row_h - 8.0
        pct = 100.0 * dur / total
        tip = (
            f"{span.phase}: {format_ms(span.start_ms - t0)} \u2192 "
            f"{format_ms(span.end_ms - t0)} "
            f"({format_ms(dur)}, {pct:.1f}%)"
        )
        lines.append(
            f'<text class="label" x="16" y="{y + 19:.1f}">{esc(span.phase)}</text>'
        )
        lines.append("<g>")
        lines.append(f"<title>{esc(tip)}</title>")
        lines.append(
            f'<rect class="row" x="{x:.2f}" y="{bar_y:.2f}" '
            f'width="{w:.2f}" height="{bar_h:.2f}" rx="2" '
            f'fill="{_phase_color(span.phase)}"/>'
        )
        lines.append("</g>")
        lines.append(
            f'<text class="dur" x="{duration_x:.1f}" y="{y + 19:.1f}">'
            f'{esc(format_ms(dur))}</text>'
        )

    lines.append(
        f'<text class="meta" x="16" y="{height - 14:.0f}">'
        f'Parsed from launcher.log timeline marks by tools/startup_timeline.py '
        f'\u2014 hover a row for absolute times and percentage.</text>'
    )
    lines.append("</svg>")
    return "\n".join(lines) + "\n"


def main(argv: Optional[Sequence[str]] = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+", type=Path,
                        help="launcher.log (or text file with timeline: lines)")
    parser.add_argument("--output", required=True, type=Path,
                        help="SVG file to write")
    parser.add_argument("--view", choices=("auto", "launch", "launcher"),
                        default="auto")
    parser.add_argument("--title", default=None)
    args = parser.parse_args(argv)
    try:
        lines: List[str] = []
        for path in args.logs:
            lines.extend(path.read_text(encoding="utf-8", errors="replace").splitlines())
        runs = parse_marks(lines)
        if not runs:
            raise ValueError("no timeline marks found (is Diagnostic logging / this build installed?)")
        marks = select_run(runs, view=args.view)
        spans, selected = select_intervals(marks, view=args.view)
        svg = render_svg(marks, view=args.view, title=args.title)
    except (OSError, ValueError) as exc:
        print(f"startup_timeline: {exc}", file=sys.stderr)
        return 1
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(svg, encoding="utf-8")
    total = spans[-1].end_ms - spans[0].start_ms
    print(
        f"wrote {args.output} ({selected} view, {len(spans)} spans, "
        f"{format_ms(total)}, t={spans[0].start_ms}..{spans[-1].end_ms}ms)"
    )
    for span in spans:
        print(
            f"  {span.phase:20s} {format_ms(span.duration_ms):>10s} "
            f"({100.0 * span.duration_ms / total:5.1f}%)"
        )
    return 0


if __name__ == "__main__":
    sys.exit(main())
