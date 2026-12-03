# Ravager at 640×360

The target is a 640×360 world crop at 3× on a 1920×1080 canvas, with the
native interface at 5×. Acceptance is a Windows p95 of 33.3 ms or better
in each of town walking, combat and scrolling. Each route also needs the
median, p99 and a same-state native-centre comparison. Daaki’s decision
supersedes the decorative-frame recommendation in the earlier reuse study.

## Starting measurements

| Linux research workload | Measurement |
|---|---:|
| Four fresh pages while walking, median | 50.6 ms |
| Object passes in that batch, median | 38.7 ms |
| Nine-page terrain, total | 13.19 ms |
| Nine-page objects, total | 138.35 ms |
| Within those objects, per-object draw | 94.58 ms |
| Within those objects, unresolved record setup | 36.74 ms |
| Previous one-page reuse, moving p95 | 44.8 ms |

The direct terrain and object passes issue zero scroll calls or retrace
polls. Driving the native incremental scroll at a displaced camera leaves
old pixels. Four independent fresh pages are the comparison image. Their
logical page-one segment is read on each flip. The nine-page and walking
samples use different checkpoints. [Profile and addresses](RAVAGER-WIDE-REDRAW.md)
