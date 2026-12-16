# Building from a local installation

Before shows the first SDL artwork pass. After shows the carved frame and inset meter. These are Linux SDL captures of separate real builds with --rebuild --build-yes --build-only at 684×328 and 1368×656. Timings and counts vary. Capture builds were stopped during compilation.

| Game | Before | First pass | Stone face |
| --- | --- | --- | --- |
| Shattered Lands 1× | ![Before](before-ds1-1.png) | ![First](first-ds1-1.png) | ![Meter](after-ds1-1.png) |
| Shattered Lands 2× | ![Before](before-ds1-2.png) | ![First](first-ds1-2.png) | ![Meter](after-ds1-2.png) |
| Wake of the Ravager 1× | ![Before](before-ds2-1.png) | ![First](first-ds2-1.png) | ![Meter](after-ds2-1.png) |
| Wake of the Ravager 2× | ![Before](before-ds2-2.png) | ![First](first-ds2-2.png) | ![Meter](after-ds2-2.png) |

Escape or close hides the meter while the builder finishes. Failures use the existing message dialog with Show the log when a log exists. Headless runs keep writing progress.json. The console remains the fallback when SDL or the pipe is unavailable.

Use DS_PROGRESS_SHOT for a BMP updated on each tick, or DS_DIALOG_SHOT for the last dialog including failures. To replay recorded progress and failure lines, point DS_METER_EXE to a Linux binary configured with -DGAME_BUILDS=none and run the test in tests/unit/test_build_meter.py.
