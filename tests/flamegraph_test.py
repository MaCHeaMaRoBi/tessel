#!/usr/bin/env python3
"""Host self-check for tools/flamegraph.py."""
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import flamegraph  # noqa: E402

SAMPLE_CALLTREE = """\
Functions Call Tree. Metric: Attributed Total CPU Time

Attr. Total    Name
CPU
 sec.      %
1.051 100.00   +-<Total>
1.051 100.00     +-<static>@0x27cc5 (<libc.so.6>)
1.051 100.00       +-main
1.051 100.00         +-mid
0.690  65.71           +-leaf
0.560  53.33           |  +-sin
0.360  34.29           +-sin
"""


def test_parse_and_layout():
    root = flamegraph.parse_gprofng_calltree(SAMPLE_CALLTREE)
    assert root.name == "<Total>"
    assert abs(root.total - 1.051) < 1e-9
    assert len(root.children) == 1
    chain = root.children[0].children[0]
    assert chain.name == "main"
    mid = chain.children[0]
    assert mid.name == "mid"
    assert [c.name for c in mid.children] == ["leaf", "sin"]
    leaf = mid.children[0]
    assert leaf.children[0].name == "sin"

    def walk(node):
        yield node
        for child in node.children:
            yield from walk(child)

    total_self = sum(n.self_time() for n in walk(root))
    assert abs(total_self - root.total) < 0.01, (total_self, root.total)

    svg, parsed, count = flamegraph.build_flamegraph(SAMPLE_CALLTREE)
    assert parsed.name == root.name and abs(parsed.total - root.total) < 1e-9
    assert count >= 6
    assert svg.startswith('<?xml version="1.0" encoding="UTF-8"?>')
    assert "<svg " in svg and svg.rstrip().endswith("</svg>")
    ET.fromstring(svg)
    assert "&lt;Total&gt;" in svg
    assert "1.051 s" in svg
    assert 'class="f"' in svg
    assert 'fill="#101715"' in svg


def test_escaping_and_errors():
    root = flamegraph.Frame("<Total>", 2.0, [
        flamegraph.Frame("<script>alert('x') & \"y\"", 2.0)
    ])
    svg = flamegraph.render_svg(root, title='Title <unsafe> & "quoted"')
    assert "&lt;script&gt;alert(&#x27;x&#x27;) &amp; &quot;y&quot;" in svg
    assert "<script>alert" not in svg
    assert "Title &lt;unsafe&gt; &amp; &quot;quoted&quot;" in svg

    try:
        flamegraph.parse_gprofng_calltree("no frames here\n")
    except ValueError:
        pass
    else:
        raise AssertionError("empty calltree should fail")

    try:
        flamegraph.parse_gprofng_calltree("0.000 0.00 +-<Total>\n")
    except ValueError:
        pass
    else:
        raise AssertionError("zero-sample calltree should fail")


def main():
    test_parse_and_layout()
    test_escaping_and_errors()
    print("flamegraph_test OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
