# History - snex-compile-performance

## baseline-ownership - Baseline and ownership

The playground's `Network generated NestedRanges` test prompted separate investigations into library availability and nested template use. It compiles both backends four times to isolate constructor defaults across automation sweeps and processes 9,620 frames. Its elapsed time is not a single compile measurement.

### Reported Release baseline

Windows x64, maintainer-built Release `snex_compiler`, O3, five fresh CLI processes per input, 14 inputs. Values are median milliseconds from `--time-report`, not process wall time. Phase durations are inclusive and overlap. Calls count profiler entries, not distinct specializations.

| Empty handwritten processor includes | Total | Type registration | Template calls |
|---|---:|---:|---:|
| None | 34.5 | 8.2 | 6 |
| core | 78.4 | 41.3 | 202 |
| math | 115.4 | 72.9 | 450 |
| core, math | 155.8 | 104.7 | 646 |
| core, math, parameter, container, wrap | 179.8 | 125.9 | 718 |

| XML input | Total | Registration | Frontend | MIR | Template calls |
|---|---:|---:|---:|---:|---:|
| DriveVolume | 698.8 | 504.0 | 51.0 | 44.2 | 3233 |
| NestedRanges | 751.0 | 489.8 | 83.9 | 51.4 | 3331 |
| Gain0 | 650.3 | 494.4 | 35.3 | 39.6 | 3068 |
| Gain1 | 683.3 | 505.0 | 48.4 | 41.1 | 3149 |
| Gain2 | 713.2 | 494.5 | 68.6 | 47.9 | 3234 |
| Gain4 | 804.4 | 491.2 | 118.1 | 58.7 | 3434 |
| Gain8 | 1176.5 | 496.5 | 324.7 | 113.2 | 3954 |
| Gain12 | 1893.5 | 498.1 | 743.5 | 232.1 | 4634 |
| Gain16 | 3109.3 | 496.6 | 1504.6 | 423.5 | 5474 |

## repeated-work - Remove repeated work

`NestedRanges` spent about 65% of its time in eight type-registration calls: two under compiler creation, four under SNOB source preparation, one registering libraries and one loading the SNOB. These accounted for 2,848 template calls. The measurements do not establish that any particular pass is redundant.

## depth-scaling - Address depth scaling

With DSP and automation held constant, frontend time grew from approximately 35 to 1,505 ms while registration stayed near 500 ms. Growth was superlinear over the sampled depths, not proven exponential. Attribution to C5.3 requires a matched earlier build.
