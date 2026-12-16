# Building from a local installation

These Linux captures show the module-free program running actual builds with --rebuild --build-yes --build-only. Before, the builder ran in a terminal (10 and 20 point monospace). After, the SDL window uses 600×264 and 1200×528. The builds ran separately, so counts, elapsed times and estimates differ. Capture runs were stopped after recording compilation.

| Game | Before | After |
| --- | --- | --- |
| Shattered Lands 1× | ![Terminal](before-ds1-1.png) | ![Meter](after-ds1-1.png) |
| Shattered Lands 2× | ![Terminal](before-ds1-2.png) | ![Meter](after-ds1-2.png) |
| Wake of the Ravager 1× | ![Terminal](before-ds2-1.png) | ![Meter](after-ds2-1.png) |
| Wake of the Ravager 2× | ![Terminal](before-ds2-2.png) | ![Meter](after-ds2-2.png) |

Escape or close hides the meter while the builder finishes. Failures use the existing message dialog with Show the log when a log exists. Headless runs keep writing progress.json. The console remains the fallback when SDL or the pipe is unavailable.

Use DS_PROGRESS_SHOT for a BMP updated on each tick, or DS_DIALOG_SHOT for the last dialog including failures. To replay recorded progress and failure lines, point DS_METER_EXE to a Linux binary configured with -DGAME_BUILDS=none and run the test in tests/unit/test_build_meter.py.
