#!/usr/bin/env python3
"""Host self-check for tools/startup_timeline.py and timeline instrumentation."""
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import startup_timeline  # noqa: E402

SAMPLE_LOG = """\
==== launcher start ====
timeline: launcher:init t=0ms
timeline: launcher:ui t=30ms
timeline: launcher:input t=45ms
timeline: launcher:loop t=60ms
other log line
==== launcher start ====
timeline: launcher:init t=0ms
timeline: launcher:ui t=40ms
timeline: launcher:input t=65ms
timeline: launcher:loop t=80ms
timeline: launch:request t=500ms
timeline: launch:prepare t=510ms
timeline: launch:loading t=530ms
timeline: jvm:load t=540ms
timeline: jvm:configure t=590ms
timeline: jvm:init t=610ms
timeline: jvm:create_vm t=650ms
timeline: jvm:setup t=6650ms
timeline: jvm:start_main t=6700ms
timeline: game:display_ready t=40000ms
timeline: jvm:main_return t=500000ms
"""


def test_parse_and_select():
    runs = startup_timeline.parse_marks(SAMPLE_LOG.splitlines())
    assert len(runs) == 2
    assert runs[0][-1].phase == "launcher:loop"
    marks = runs[-1]
    assert len(marks) == 15
    assert marks[0].phase == "launcher:init" and marks[0].ms == 0

    spans, view = startup_timeline.select_intervals(marks, "auto")
    assert view == "launch"
    assert spans[0].phase == "launch:request"
    assert spans[0].start_ms == 500
    assert spans[-1].phase == "jvm:start_main"
    assert spans[-1].end_ms == 40000
    total = spans[-1].end_ms - spans[0].start_ms
    assert total == 39500
    by_name = {s.phase: s for s in spans}
    assert by_name["launch:loading"].duration_ms == 10
    assert by_name["jvm:setup"].duration_ms == 50
    assert by_name["jvm:start_main"].duration_ms == 33300

    launcher_spans, view2 = startup_timeline.select_intervals(marks, "launcher")
    assert view2 == "launcher"
    assert [s.phase for s in launcher_spans] == [
        "launcher:init", "launcher:ui", "launcher:input"]
    assert launcher_spans[-1].end_ms - launcher_spans[0].start_ms == 80

    # Auto falls back to launcher startup when there is no launch activity.
    launcher_only, view3 = startup_timeline.select_intervals(marks[:4], "auto")
    assert view3 == "launcher"
    assert launcher_only[-1].end_ms == 80

    # A relaunched post-game startup-only run should not hide the launch run.
    post_game = [startup_timeline.Mark("launcher:init", 0),
                 startup_timeline.Mark("launcher:ui", 25),
                 startup_timeline.Mark("launcher:loop", 50)]
    chosen = startup_timeline.select_run(runs + [post_game], "auto")
    assert any(m.phase == "launch:request" for m in chosen)
    assert chosen is not post_game
    chosen_latest = startup_timeline.select_run(runs + [post_game], "launcher")
    assert chosen_latest is post_game


def test_render_svg():
    runs = startup_timeline.parse_marks(SAMPLE_LOG.splitlines())
    svg = startup_timeline.render_svg(runs[-1], view="launch")
    assert svg.startswith('<?xml version="1.0" encoding="UTF-8"?>')
    assert "<svg " in svg and svg.rstrip().endswith("</svg>")
    ET.fromstring(svg)
    assert "launch:request" in svg
    assert "jvm:start_main" in svg
    assert "39.5 s" in svg
    assert "jvm:main_return" not in svg
    assert 'fill="#101715"' in svg
    assert "game:display_ready" not in svg  # end mark, not a span label

    bad = [startup_timeline.Mark("<bad>&\"phase\"", 0),
           startup_timeline.Mark("end", 10)]
    svg2 = startup_timeline.render_svg(bad, view="launcher")
    assert "&lt;bad&gt;&amp;&quot;phase&quot;" in svg2
    assert "<bad>" not in svg2

    try:
        startup_timeline.select_intervals([startup_timeline.Mark("launcher:init", 0)],
                                          "launcher")
    except ValueError:
        pass
    else:
        raise AssertionError("single mark should fail")

    assert startup_timeline.parse_marks(["no marks"]) == []


def test_instrumentation_present():
    checks = {
        "src/main.cpp": [
            'startup_timeline_mark("launcher:init")',
            'startup_timeline_mark("init:natives_sync")',
            'startup_timeline_mark("init:runtime_sync")',
            'startup_timeline_mark("init:profiles")',
            'startup_timeline_mark("init:migrate")',
            'startup_timeline_mark("init:leftovers")',
            'startup_timeline_mark("init:verify")',
            'startup_timeline_mark("init:crash")',
            'startup_timeline_mark("init:whats_new")',
            'startup_timeline_mark("launcher:ui")',
            'startup_timeline_mark("launcher:input")',
            'startup_timeline_mark("launcher:loop")',
            'startup_timeline_mark("launch:request")',
            'startup_timeline_mark("launch:prepare")',
            'startup_timeline_mark("launch:loading")',
        ],
        "src/jvm_runner.cpp": [
            'startup_timeline_mark("jvm:load")',
            'startup_timeline_mark("jvm:configure")',
            'startup_timeline_mark("jvm:init")',
            'startup_timeline_mark("jvm:create_vm")',
            'startup_timeline_mark("jvm:setup")',
            'startup_timeline_mark("jvm:redirect")',
            'startup_timeline_mark("jvm:exithook")',
            'startup_timeline_mark("jvm:find_main")',
            'startup_timeline_mark("jvm:args")',
            'startup_timeline_mark("jvm:start_main")',
        ],
        "src/loading_screen.cpp": [
            'startup_timeline_mark("game:display_ready")',
        ],
    }
    for rel, needles in checks.items():
        text = (ROOT / rel).read_text(encoding="utf-8")
        for needle in needles:
            assert needle in text, f"{rel}: missing {needle}"


def main():
    test_parse_and_select()
    test_render_svg()
    test_instrumentation_present()
    print("startup_timeline_test OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
