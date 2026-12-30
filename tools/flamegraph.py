#!/usr/bin/env python3
"""Convert a gprofng call tree into an SVG flamegraph.

The launcher host profiler (tools/profile_launcher.sh) runs gprofng over a
small workload built from the real launcher_ui.h rendering code and saves the
output of `gprofng display text -calltree`. This script parses that text tree
and renders a self-contained SVG flamegraph with no third-party dependencies.

Usage:
  python3 tools/flamegraph.py --gprofng-calltree calltree.txt --output out.svg
"""
import argparse
import hashlib
import html
import re
import sys
from dataclasses import dataclass, field
from pathlib import Path
from typing import Iterable, List, Optional, Tuple


@dataclass
class Frame:
    name: str
    total: float
    children: List["Frame"] = field(default_factory=list)

    def self_time(self) -> float:
        return max(0.0, self.total - sum(max(0.0, c.total) for c in self.children))


@dataclass
class RenderedFrame:
    name: str
    depth: int
    x: float
    y: float
    width: float
    height: float
    total: float
    self_time: float
    pct: float


_CALLTREE_LINE = re.compile(
    r"^\s*([0-9]+(?:\.[0-9]*)?)\s+([0-9]+(?:\.[0-9]*)?)(.*)$"
)


def parse_gprofng_calltree(text: str) -> Frame:
    """Parse `gprofng display text -calltree` output into a Frame tree.

    gprofng draws an ASCII tree using +- markers. Sibling/nesting relationships
    are recovered from the column of each +- marker: pop back to the nearest
    previous frame whose marker is to the left. This handles gprofng's extra
    vertical-bar spacing for branches that have following siblings.
    """
    root: Optional[Frame] = None
    stack: List[Tuple[int, Frame]] = []
    for raw in text.splitlines():
        if "+-" not in raw:
            continue
        match = _CALLTREE_LINE.match(raw)
        if not match:
            continue
        try:
            total = float(match.group(1))
        except ValueError:
            continue
        col = raw.index("+-")
        name = raw[col + 2 :].strip()
        if not name:
            continue
        node = Frame(name=name, total=max(0.0, total))
        if root is None:
            root = node
            stack = [(col, node)]
            continue
        while stack and stack[-1][0] >= col:
            stack.pop()
        if not stack:
            # Unexpected additional top-level tree: keep it under the root so
            # the flamegraph still shows the samples.
            root.children.append(node)
            stack = [(col, node)]
            continue
        stack[-1][1].children.append(node)
        stack.append((col, node))
    if root is None:
        raise ValueError("no calltree frames found in gprofng output")
    if root.total <= 0.0:
        raise ValueError("calltree has no attributed CPU samples")
    return root


def _layout(node: Frame, depth: int, x: float, y: float, width: float,
            row_h: float, root_total: float, out: List[RenderedFrame],
            max_depth: int) -> int:
    max_depth = max(max_depth, depth)
    if width < 0.4:
        return max_depth
    out.append(
        RenderedFrame(
            name=node.name,
            depth=depth,
            x=x,
            y=y,
            width=max(width, 0.8),
            height=row_h,
            total=node.total,
            self_time=node.self_time(),
            pct=100.0 * node.total / root_total if root_total > 0 else 0.0,
        )
    )
    children = sorted(
        (c for c in node.children if c.total > 0.0),
        key=lambda c: (-c.total, c.name),
    )
    if not children:
        return max_depth
    child_total = sum(c.total for c in children)
    denom = max(node.total, child_total)
    if denom <= 0.0:
        return max_depth
    cx = x
    for child in children:
        cw = width * child.total / denom
        if cw <= 0.0:
            continue
        if cw >= 0.4:
            max_depth = _layout(child, depth + 1, cx, y + row_h, cw, row_h,
                                root_total, out, max_depth)
        cx += cw
    return max_depth


def layout_flamegraph(root: Frame, width: int = 1400, row_h: float = 18.0,
                      margin: float = 16.0, top: float = 64.0) -> Tuple[List[RenderedFrame], float, int]:
    frames: List[RenderedFrame] = []
    plot_w = width - 2.0 * margin
    max_depth = _layout(root, 0, margin, top, plot_w, row_h, root.total,
                        frames, 0)
    height = top + (max_depth + 1) * row_h + 42.0
    return frames, height, max_depth


def _color_for(name: str) -> str:
    digest = hashlib.sha1(name.encode("utf-8")).digest()
    hue = 12 + (digest[0] % 46)  # warm orange/gold flamegraph palette
    sat = 68 + (digest[1] % 16)
    light = 62 + (digest[2] % 12)
    return f"hsl({hue},{sat}%,{light}%)"


def _truncate_label(name: str, width: float, font_size: int = 11) -> str:
    max_chars = int((width - 6.0) / (font_size * 0.56))
    if max_chars < 4:
        return ""
    if len(name) <= max_chars:
        return name
    return name[: max_chars - 1] + "…"


def render_svg(root: Frame, title: str = "Tessel launcher host flamegraph",
               width: int = 1400) -> str:
    frames, height, max_depth = layout_flamegraph(root, width=width)
    total = root.total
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
        "rect.f{stroke:#101715;stroke-width:0.6}"
        "rect.f:hover{stroke:#ffffff;stroke-width:1.4}"
        ".small{font-size:11px}.title{font-size:18px;font-weight:700}"
        ".sub{font-size:12px;fill:#9eb3aa}.meta{font-size:11px;fill:#9eb3aa}"
    )
    lines.append("</style>")
    lines.append(f'<rect width="{width}" height="{height:.0f}" fill="#101715"/>')
    lines.append(f'<text class="title" x="16" y="27">{esc(title)}</text>')
    lines.append(
        f'<text class="sub" x="16" y="47">gprofng attributed CPU {total:.3f} s · '
        f'{len(frames)} frames · max depth {max_depth} · relative host '
        f'profile (see workload.log for wall time)</text>'
    )
    for f in frames:
        # Keep labels readable on each bar; narrow frames rely on tooltips.
        label = _truncate_label(f.name, f.width)
        tooltip = (
            f"{f.name} — {f.total:.3f} s ({f.pct:.2f}% of total, "
            f"{f.self_time:.3f} s self)"
        )
        fill = _color_for(f.name)
        stroke = "#0d1311"
        y = f.y
        h = f.height - 1.0
        lines.append("<g>")
        lines.append(f"<title>{esc(tooltip)}</title>")
        lines.append(
            f'<rect class="f" x="{f.x:.2f}" y="{y:.2f}" '
            f'width="{f.width:.2f}" height="{h:.2f}" rx="1.2" '
            f'fill="{fill}"/>'
        )
        if label:
            tx = f.x + 3.0
            ty = y + h * 0.5 + 4.0
            lines.append(
                f'<text class="small" x="{tx:.2f}" y="{ty:.2f}" '
                f'fill="#101715" pointer-events="none">{esc(label)}</text>'
            )
        lines.append("</g>")
    lines.append(
        f'<text class="meta" x="16" y="{height - 12:.0f}">'
        f'Generated by tools/flamegraph.py from tools/profile_launcher.sh — '
        f'hover a frame for exact time and percentage.</text>'
    )
    lines.append("</svg>")
    return "\n".join(lines) + "\n"


def build_flamegraph(calltree_text: str, title: str = "Tessel launcher host flamegraph",
                     width: int = 1400) -> Tuple[str, Frame, int]:
    root = parse_gprofng_calltree(calltree_text)
    svg = render_svg(root, title=title, width=width)
    return svg, root, len(layout_flamegraph(root, width=width)[0])


def main(argv: Optional[List[str]] = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--gprofng-calltree", required=True, type=Path,
                        help="output of: gprofng display text -calltree EXP.er")
    parser.add_argument("--output", required=True, type=Path,
                        help="SVG file to write")
    parser.add_argument("--title", default="Tessel launcher host flamegraph")
    parser.add_argument("--width", type=int, default=1400)
    args = parser.parse_args(argv)
    try:
        text = args.gprofng_calltree.read_text(encoding="utf-8", errors="replace")
        svg, root, count = build_flamegraph(text, title=args.title, width=args.width)
    except (OSError, ValueError) as exc:
        print(f"flamegraph: {exc}", file=sys.stderr)
        return 1
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(svg, encoding="utf-8")
    top = sorted(root.children, key=lambda c: -c.total)[:6]
    print(
        f"wrote {args.output} ({count} frames, total CPU {root.total:.3f} s)"
    )
    for child in top:
        print(
            f"  {child.total:.3f} s ({100.0 * child.total / root.total:5.1f}%) "
            f"{child.name}"
        )
    return 0


if __name__ == "__main__":
    sys.exit(main())
