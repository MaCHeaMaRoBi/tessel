#!/usr/bin/env python3
"""Source contract for the opt-in JVM processor/GC/JIT diagnostic.

Round 12 Item 2 found that F3's `CPU: 1x` is a cosmetic OSHI failure and the
Orbis JVM already sees 6 CPUs, so no ActiveProcessorCount launch flag is
added. The diagnostic must only run when Diagnostic logging is enabled.
"""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent.parent


def main() -> int:
    runner = (ROOT / "src/jvm_runner.cpp").read_text()
    launch = (ROOT / "src/mc_launch.cpp").read_text()

    assert '#include "diagnostics.h"' in runner
    assert 'diagnostics_load("/data/tessel/diagnostics.cfg", &diag)' in runner
    assert "diag.verbose_logs" in runner
    assert "jvm_log_diagnostics(env);" in runner

    # Gate sits before the game main class is looked up/invoked.
    gate = runner.index("jvm_log_diagnostics(env);")
    assert gate < runner.index('FindClass(cls_name)')
    assert gate < runner.index("CallStaticVoidMethod(cls, mid, jargv)")

    # Processor count and GC/JIT thread counts are logged through logf().
    assert '"java/lang/Runtime"' in runner
    assert '"availableProcessors"' in runner
    assert '"com/sun/management/HotSpotDiagnosticMXBean"' in runner
    assert '"ActiveProcessorCount"' in runner
    assert '"ParallelGCThreads"' in runner
    assert '"ConcGCThreads"' in runner
    assert '"CICompilerCount"' in runner
    assert "jvm: diag processors runtime=" in runner
    assert "jvm: diag threads gc=" in runner
    assert "ExceptionClear()" in runner

    # Not a real limitation: do not add a launcher ActiveProcessorCount flag.
    assert "ActiveProcessorCount=" not in launch
    assert "-XX:ActiveProcessorCount" not in launch

    print("jvm_diag_source_test OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
