# SNEX FFT wrapper and RAM-based timestretching

## Resume here

Branch: `snex_fft`, created from `parser_rewrite`. Commit each submilestone separately on this branch. Update this document as decisions are verified or change.

- `c68b50716`: fixed Clang callback pointer conversions, dependent template syntax and include order for the playground. The maintainer regenerated the Xcode project. The local generated `AppConfig.h` defines `HISE_NO_GUI_TOOLS=0`; this is not part of the FFT changes. If a fresh checkout fails on that define, check the generated project against the `.jucer` first.
- `17721bb4d` (M1.1): native `scriptnode::wrap::fft_detail::RealFFT` and two filterable tests. Both passed in the macOS Debug playground.
- M1.2a: native `wrap::fft<T>` Inplace mode implemented. Optional `setFFTInfo` detection lives in `scriptnode::prototypes::check`. Five macOS Debug FFT cases passed, including `fallback-parity`, `inplace-reconstruction` and `spectral-levels`. The fallback comparison exercises default vs forced fallback, not proof of which default backend was selected.
- M1.2b: Analysis and Synthesis implemented. All seven focused macOS Debug FFT cases passed, including `analysis-passthrough` and `synthesis-oscillator`.
- `wrap::fft<T>` uses `SN_SELF_AWARE_WRAPPER(fft, T)`. T must supply the scriptnode object contract (e.g. `SN_GET_SELF_AS_OBJECT` on a leaf). `getObject()` targets the FFT; `getWrappedObject()` resolves recursively to the spectral leaf. Connect leaf parameters to the latter. The `wrapper-access` test exercises this through `wrap::fix` and `parameter::plain`. All eight focused tests passed on macOS Debug.
- M1.3a: ExternalData playback and automatic XYZ selection implemented. All ten focused macOS Debug FFT tests passed. `external-file` uses a RAM file and `external-xyz` uses in-memory XYZ zones with a real buffer lock, not the SampleMap or SFZ disk parsers.
- R1 (`d61993146`): four fixed-mode wrappers with a common engine. All 11 focused tests passed.
- R2 (`574f22b85`): normalised-only player position and ten FFT sizes from 32 to 16384. All 11 focused tests passed.
- R3 (`bcbaa23f7`): four spectral formats, with native in-place conversions in `FFTHelpers`. All 12 focused tests passed.
- R4: wrapper and child parameters, synchronous structural edits and nonblocking render fallback. The focused macOS Debug suite passed 13 cases.
- M1.3b.1 (`54923156a`): player input hops implemented, 14 focused tests passed.
- M1.3b.2: variable output hops and dynamic overlap normalisation implemented, 15 focused tests passed.
- M1.3c.1 (`5191a4a46`): optional player looping, including stereo wraps shorter than the FFT hop. All 16 focused tests passed.
- M1.3c.2 (`46a8e7821`): host-rate analysis of mismatched sources, including per-zone rates. All 17 focused tests passed.
- M1.3d (`5808ab5a0`): manual position modulation with continuous synthesis. All 18 focused tests passed on macOS and Windows. The maintainer verified Intel IPP selection by stepping into the Windows FFT implementation. macOS backend selection and Linux FFTW remain unconfirmed. SNEX registration and musical stretching remain future work.
- M2.0 (`ec32856eb`): compile-time VectorMath dispatch and native hmath conversion entry points. All 19 focused macOS Debug tests passed.
- M2.1a (`86e88fbf1`): XSIMD and vendor conversion candidates. All 20 focused macOS Debug tests passed with Accelerate and XSIMD. Windows conversion parity was subsequently confirmed in M2.1d.
- M2.1b (`0c96fbb8c`): opt-in `vector-profile` harness. All 20 normal focused tests passed and the separate macOS Debug smoke run produced 36 timing rows.
- M2.1c (`657bc3f70`): maintainer confirmed macOS M1 Release parity and profiling. Apple Silicon macOS now selects XSIMD forward and Accelerate inverse. All 20 focused Debug tests passed with these defaults.
- M2.1d (`79c113377`): maintainer confirmed Windows x64 Release conversion parity and profiling on an i9-9900K. Both directions now use IPP when available and XSIMD otherwise.
- M2.2a (`08fcb2f0c`): all four native complex arithmetic methods, independent parity checks and one combined profile. All 21 focused macOS Debug tests passed. The combined smoke run passed both cases and emitted 72 rows. Backend selection deferred to M2.6 together with M2.3-M2.5.
- M2.3 (`a77a53eb4`): native phase and trigonometric operations. Focused `m2-real-parity` passed on macOS Debug.
- M2.4 (`1b25d1e35`): native division, square root and multiply-add. Extended `m2-real-parity` passed on macOS Debug.
- M2.5 (`ebd0e84c9`): native energy and dot product plus combined M2.2-M2.5 parity and profiling. All 22 focused macOS Debug cases passed. The separate `--solo:m2` smoke run passed three cases and emitted 246 timings.
- M2.6a (`7d3eb4e49`): Apple M1 Release parity and profiling passed. Selected Apple Silicon macOS defaults for all 14 methods. All 22 focused Debug cases passed with the new defaults.
- M2.6b: Windows build fixes and playground static IPP configuration (`7f870503f`), maintainer-confirmed i9-9900K Release parity and profiling, and Windows x64 defaults with and without IPP. **M2 complete.**
- M3.1 (`66900e5c8`): all 16 vector operations registered on SNEX Math. All 23 focused macOS Debug cases passed separately with interpreter and JIT.
- M3.2 (`e2271fb59`): native FFTInfo registration and six syntax-tree inliners. All 24 focused macOS Debug cases passed separately with interpreter and JIT.
- M3.3a (`847575719`): native root lifetime verification and fix. All 25 focused macOS Debug cases passed separately with interpreter and JIT.
- M3.3a.2 (`8f7c68756`): reject value copies of opaque native owners. All 26 focused macOS Debug cases passed separately with interpreter and JIT. After the interpreter borrowing fix (`b49036aa3`), the maintainer confirmed 922 macOS Release tests passed.
- M3.3b.1 (`b3aa3d355`): inline `wrap::fft<T>` registration and configuration. Follow-up (`1d77e02f4`): named `Parameters` and `FFTSize` values in C++ and SNEX. All 27 focused macOS Debug cases passed separately with interpreter and JIT.
- M3.3b.2 (`fd43c0d76`): processing bridge and optional callback detection. All 28 focused macOS Debug cases passed separately with interpreter and JIT.
- M3.3b.3 (`0740df0d5`): nested stereo integration and live reconfiguration. All 29 focused macOS Debug cases passed separately with interpreter and JIT.
- M3.4 (`87122c779`): analyser and synthesiser bindings. All 30 focused macOS Debug cases passed separately with interpreter and JIT.
- M3.5 (`0228d60bd`): player and current sample bindings. All 31 focused macOS Debug cases passed separately with interpreter and JIT. After import isolation (`8171beff4`), the maintainer confirmed 927 macOS Release tests passed.
- M3.6b (`f864a4399`): four standalone examples passed as SNEX on interpreter and JIT (35 focused cases per backend).
- M3.6c (`796eb4cb8`): native C++ and SNEX versions passed the same audio checks (35 focused cases per backend).
- M3.6a.1 (`4e5ee1c2b`): extracted compiler-independent FFT bridge and optional portable callback registry. Verified compiler labels and addresses for all four examples on interpreter and JIT (35 focused cases each).
- M3.6a.2 (`96e71eaea`): portable MIR export, load and playback passed for all four examples in the macOS Debug playground. The maintainer confirmed 932 macOS Release tests passed. Both backend selections passed 36 focused FFT cases. The native ownership and selected-library import regression cases also passed. A standalone minimal-runtime build and cross-platform artifact exchange remain unverified.
- **Only run focused playground tests. Do not run the full suite.** It takes minutes and is unnecessary for this development. A previous full run was interrupted; no result is claimed. Do not build HISE or rebuild `snex_compiler`.

From the repository root:

```sh
python3 tools/snex_playground/buildandtest.py --test:snex_fft_tests
python3 tools/snex_playground/buildandtest.py --test:snex_fft_tests --solo:canonical-spectrum
python3 tools/snex_playground/buildandtest.py --test:snex_fft_tests --solo:inverse-scaling
```

Use the first command for the FFT class, the others as models for individual cases. The script supplies `--unittest`; see `tools/snex_playground/README.md` and `Source/Main.cpp` in that directory. Follow `SnexNodeTests`: `SnexFFTTest` derives from `FilterableUnitTest`, category `snex_basic`, with `shouldRunTest("case-name")` in each test. Extend `hi_snex/unit_test/snex_jit_SnexFFTTest.{h,cpp}` through M3. Both files are included under `HI_RUN_UNIT_TESTS` in `hi_snex/hi_snex.cpp`; `SnexUnitTestRunner` owns the instance. Use the three-part Setup/Scenario/Expected comment convention. No static test registration in headers.

## Product decisions

The target is a playable loop instrument like Output Arcade, not an orchestral disk streamer. Assume a few loops in a sample map, typically under 200-300 MB total, all decoded audio available in RAM. This is a deliberate HISE constraint, not a dependency on Kontakt behaviour. NI documents DFD and Time Machine Pro as separate modes, but we did not confirm that Time Machine Pro requires full RAM residency. No further Kontakt research needed.

Priorities: commercial-quality sound, predictable first-callback cost, sample-accurate starts, stereo coherence, independent pitch and time, retriggers, arbitrary slices, loop boundaries and tempo changes. Use 8-16 stereo voices as a provisional profiling workload, not a hard limit. Multi-mic orchestral coherence, 64+ voices, huge streaming maps and disk I/O are not first-version goals. RAM gives random access and lookahead; it does not make synthesis or FFTs free.

Build a reusable scriptnode primitive first. A custom sampler author should be able to implement the spectral algorithm in SNEX and control playback from a network without `ModulatorSampler`, a sample loader, MIDI mapping or host tempo in the core. Native C++ owns FFT plans, buffers, scheduling and accelerated vector operations. SNEX owns phase reconstruction, transient decisions and, later, pitch smoothing. A sampler adapter can follow once the research works. Do not force random-access playback through the old push-based `time_stretcher` interface.

## Existing code and baseline

- `hi_streaming/timestretch/time_stretcher.{h,cpp}`: existing engine factory, Signalsmith default in normal builds, optional Rubber Band. `PreferredEngine` already selects an engine in the sampler. Signalsmith uses a 4096-sample window, 512-sample hop and JUCE FFT, with linked channel phases. Its adapter applies a 0.5 gain; level-match listening comparisons. The optional resampling path uses linear interpolation. Rubber Band needs proper padding, delay handling and output queuing before treating its startup as a quality baseline. Check licensing before shipping.
- `hi_streaming/hi_streaming/StreamingSamplerVoice.cpp`: `initStretcher()` and `skipTimestretchSilenceAtStart()`. Synchronous skipping processes preroll on note-on; asynchronous skipping delegates to the loader and waits. At unity this means 4096 input samples, processed in chunks up to 512 by `skipLatency()`. That wrapper uses a lock, stack scratch, per-chunk truncation and a hardcoded 1536-sample output-enable threshold. Do not reuse this as a generic priming protocol.
- `hi_dsp_library/dsp_nodes/StretchNode.h`: `prewarm_pool` and `core::stretch_player` already implement background engine preparation, lookup and seeking. Inspect the polyphony TODO before borrowing ownership logic. `hi_scripting/scripting/scriptnode/node_library/HiseNodeFactory.cpp` registers mono and poly audio-file players. Preserve existing behaviour until the new engine is proven.
- `hi_streaming/timestretch/signalsmith_stretch/`: local spectral, window, delay, complex math and phase-prediction code. Compare the newer upstream `seek()` and `splitComputation` (one extra synthesis interval of latency) separately. Neither alone eliminates first-output work.
- Reuse JUCE FFT and `FloatVectorOperations` first. HISE IPP and AudioFFT wrappers are alternatives to benchmark, not additional dependencies for M1.

## Public design contract

Four self-aware wrappers share `fft_base<T, Engine, Mode>` in `node_api/nodes/FFTWrapper.h` and the non-templated `fft_detail::Processor` in `FFTWrapper.cpp`. Only `fft_player` selects `PlayerProcessor`, derived from `Processor` and `scriptnode::data::base`. The other engines carry no external descriptor, sample selection or playback cursor. The mode is fixed for the wrapper's lifetime. No user-managed forward/inverse pair.

```cpp
wrap::fft<T> effect;            // Host audio -> FFT -> T -> IFFT -> host audio
wrap::fft_player<T> player;     // RAM source -> FFT -> T -> IFFT -> host audio
wrap::fft_analyser<T> analyser; // Host audio -> FFT -> T; original audio passes through
wrap::fft_synthesiser<T> synth; // Cleared spectrum -> T -> IFFT -> host audio
```

C++ and SNEX accept qualified parameter IDs through a wrapper alias. In C++, `Parameters` is an unscoped enum so named IDs and numeric indices use the same `template <int P> void setParameter(double)` overload. For example, with `using FFTProcessor = wrap::fft<SpectralProcessor>;` and `FFTProcessor obj;`:

```cpp
obj.setParameter<FFTProcessor::Parameters::FFTSize>(FFTProcessor::FFTSize::S1024);
obj.setParameter<FFTProcessor::Parameters::Overlap>(0.75);
```

The first argument selects the parameter at compile time. The size value is still an index (`S1024` is 5), not the sample count 1024. Numeric parameter IDs remain valid for generated connections.

All wrappers register FFTSize, WindowType, Overlap and DataFormat in that order. The player adds Position, InputHopSize, OutputHopSize, LoopEnabled and PositionMode. The synthesiser adds OutputHopSize only. Child parameters start at index 9 for players, 5 for synthesisers and 4 otherwise. Their dynamic callbacks retain their original targets, while compiled connections subtract the wrapper offset. Direct leaf connections via `getWrappedObject()` use local indices.

```cpp
wrap::fft_player<SpectralProcessor> obj;
obj.setFFTSize(decltype(obj)::FFTSize::S2048); // Parameter index 6
obj.setWindowType(3.0);  // FFTHelpers::Hann
obj.setDataFormat(decltype(obj)::DataFormat::NormalisedMagPhase);
obj.setOverlap(0.75);
obj.setExternalData(sampleData, 0);
obj.prepare(ps);
obj.reset();
obj.setPosition(0.0);
obj.setInputHopSize(0.93);
obj.setOutputHopSize(1.0);
obj.process(data);
```

`FFTSize` is one discrete parameter, not two controls for size and order. The numeric setter accepts indices 0 through 9 for powers of two from 32 through 16384. `setParameterValueNames()` provides these labels and the integer range. Default index 6 selects 2048. `getFFTSize()` and `FFTInfo::fftSize` return samples, not indices. Reuse `hise::FFTHelpers::WindowType` and its name helpers, not a new enum: Rectangle=0, Triangle=1, Hamming=2, Hann=3, BlackmanHarris=4, Kaiser=5, FlatTop=6. Match ScriptFFT's `setOverlap(double)` range [0, 0.99] and round the nominal hop to the nearest sample, minimum 1. Defaults: order 11, Hann, 0.75 overlap, NormalisedMagPhase. Do not copy ScriptFFT's dB scaling, first-frame exception or inverse gain.

`setDataFormat()` selects Complex (0), MagPhase (1), NormalisedComplex (2) or NormalisedMagPhase (3). Bit 0 selects magnitude and phase in radians instead of real and imaginary planes. Bit 1 selects amplitude normalisation. The analyser skips inverse conversion and the synthesiser skips forward conversion.

Structural changes take a write lock and synchronously rebuild using cached host specs, including child prepare and reset. Do not modulate these controls on the audio thread. Duplicate settings skip the rebuild. If an intermediate window/overlap combination leaves gaps, keep the previous active plan until the requested combination becomes valid. Explicit prepare rejects invalid coverage. Rendering uses a try-read guard: pass through effect/analyser input or silence player/synthesiser output during contention. Voice events and resets must be serialised with rendering; they do not wait for a rebuild.

`getLatency()` reports the active plan; `getFFTSize()` and `getHopSize()` describe requested settings. Player `setPosition()` and `getPosition()` use only normalised positions. In Playback the cursor tracks audible output, not FFT lookahead, and reflects a pending seek. In Manual it reports the requested analysis window centre.

### Spectral callback

`T::prepare(PrepareSpecs)` receives the processing sample rate, `blockSize = N/2 + 1`, `numChannels = 2 * audioChannels`. Validate the doubled channel count against `NUM_MAX_CHANNELS`. Call `T::reset()` on reset. Each spectral frame invokes optional `T::setFFTInfo(const FFTInfo& info)` immediately before mandatory `T::process(ProcessDataDyn& data)`. The reference is valid for this callback only; processors may copy the whole object or selected fields. Follow the OscData/ExternalData helper pattern. A simple effect must work without the info callback.

Frame metadata: `int fftSize, numBins, hopSize, frameIndex` and `double sampleRate, inputPosition, outputPosition, inputDelta, outputDelta`. Positions describe actual window origins at the processing sample rate; deltas are actual displacements after rounding, signed for reverse. Define first-frame deltas and frame zero explicitly; never divide by an unknown or zero delta. Keep loop displacement continuous even when the underlying read index wraps. Decide if discontinuous seeks need a separate flag or always reset frame history. Optional helpers: bin width, frequency-to-bin, bin-to-frequency and first-frame predicate.

The host block and spectral block are different objects. No spectral callback per host block guarantee: there can be zero, one or many. Around 10 ms control granularity is acceptable. Anti-zipper pitch interpolation belongs to the later algorithm, not this wrapper.

## M1 - Native C++ milestones

### M1.1 - Canonical transform (implemented)

For real input of N samples, expose bins 0 through N/2 inclusive. Channel pair `2*c, 2*c+1` is real, imaginary. DC and Nyquist have separate real entries; force both imaginary endpoints to zero on forward and ignore invalid values on inverse. Negative frequencies are implicit. Use negative forward exponential, unscaled forward, 1/N inverse and phase in radians. Do not normalise magnitudes for display. Keep transform scaling, analysis window gain and overlap normalisation separate.

JUCE's `JUCE/modules/juce_dsp/frequency/juce_FFT.cpp` adapts vDSP's packed Nyquist and factor of two, IPP CCS with inverse scaling, and FFTW R2C/C2R with explicit inverse scaling. Use `performRealOnlyForwardTransform(..., true)` with 2*N scratch floats and convert the interleaved positive bins to 64-byte aligned planes. Padding is not visible to `ProcessDataDyn`. Each adapter has one reusable time workspace: transform channels sequentially, retain all planes for T, consume each inverse before overwriting time scratch. Avoid sharing mutable plans between concurrent workers. Audit fallback locking and scratch allocation before promising real-time support on a new backend.

`canonical-spectrum` checks orders 4-14 against a double DFT (all bins for small transforms, selected bins for larger), stereo layout, alignment, endpoints and reconstruction. `inverse-scaling` checks an independently constructed sine plus DC/Nyquist and invalid endpoint imaginary values. Round trip alone cannot catch mutually cancelling packing mistakes. Run these same focused cases on actual IPP, vDSP, FFTW and fallback configurations when available; verify the selected backend, not just the OS.

### M1.2a - Inplace scheduling and identity (implemented)

1. Prepare plans, analysis and synthesis windows, per-channel input history, overlap accumulation and spectral storage off the audio thread. Validate order, hop, window coverage and channel limits. No blocking locks, allocations or I/O on the render path.
2. Define nominal hop `H = N * (1 - overlap)` with explicit rounding and bounds. Inplace consumes and produces equal hops. Enforce this rather than accumulating an unbounded input backlog. Keep fixed output hop first.
3. Fill N ones, then call `FFTHelpers::applyWindow(type, data, N, false)` using the pointer overload. For normalised formats multiply the analysis table by `2 / sum(window)` once at prepare. Halve DC and Nyquist real components before T and double them before inverse. For raw formats leave the window and endpoints unscaled (raw DFT of windowed input). Use the same spectral convention for Synthesis without requiring a forward FFT. Do not clamp magnitudes. Keep M1.1 and M2 conversions independent of this policy.
4. For equal analysis/synthesis window shapes w, use `s[n] = w[n] / sum_k(w[n-kH]^2)` for fixed H. Reject zero coverage. Do not assume Hann plus arbitrary overlap automatically reconstructs unity.
5. Buffer input before overwriting host samples. Chunk large host blocks so unread input cannot be overwritten. Process when enough samples exist (`>=`). Account for zero-padded frames that start before sample zero. Delay output by exactly N samples regardless of callback size. Drain with silence in tests.
6. Keep logical read and synthesis positions separate. Accumulate each inverse window into a circular buffer at its synthesis origin. Only the next output hop is final; later samples need future overlap contributions. Clear consumed slots. Split vector operations at ring boundaries.
7. Test normalised and raw bin-centred tones away from the endpoints, DC, Nyquist, gain edits and unity reconstruction in both settings. Compare selected native vs forced fallback via JUCE's optional FFT constructor argument in focused tests. Amplitude normalisation is not noise density normalisation.
8. Add focused tests for identity (including sample zero), impulse latency, sine/noise, mono/stereo isolation, a modifying processor, metadata with and without callback, reset and non-divisor host sizes including 1, 63, 512 and blocks larger than N. Compare renders across partitions.

### M1.2b - Analysis and Synthesis (implemented)

- Analysis reads input history and invokes T at the normal cadence. Skip inverse and output accumulation entirely. Even if T modifies all bins, host samples must be bit-identical with zero added audio latency. Feature information still needs a window of input.
- Synthesis skips forward FFT. Clear all planes before every callback, including frames after reset. T populates bins; perform inverse and overlap-add. Define startup phase and normalisation with a deterministic test oscillator. No stale spectra or host audio leakage.
- Synthesis starts on the first nonempty render, not reset. Generate every overlapping negative-origin frame through origin zero and discard only contributions before zero. `inputPosition` and `inputDelta` stay zero. Use `outputPosition` for continuous oscillator phase, including negative origins. The generator lacks an analysis taper, so divide the synthesis window by the sum of shifts, not the sum of squares. With normalisation on, apply N/2 gain and the same DC/Nyquist correction as Inplace.
- Both modes are tested across variable block lengths and resets. Analysis accepts Hann without overlap. Synthesis tests 64- and 97-sample hops at N=256 in both scaling modes, including silence, callback counts, DC and Nyquist.

### M1.3a - ExternalData playback and automatic XYZ selection (implemented)

- Provider-backed assignments call `data::base::setExternalData()` under the caller's provider write lock. `externalData` is the sole descriptor. The wrapper write lock also protects disconnects and provider swaps. Rendering holds the configuration try-read guard and only tries the provider read lock, never waits for it. Contention silences the block without advancing playback. Tested via the base interface with a writer and a separate rendering thread (13 focused cases passed).
- `setExternalData(data, 0)` borrows a mono/stereo file or an XYZ map. The owner must replace the descriptor when storage changes. `ExternalData::numSamples` in XYZ mode counts zones, not audio frames. Each wrapper instance holds its own `StereoSample` view. Do not copy the behaviour of `core::stretch_player` that disables SampleMap and SFZ providers.
- Single files work without MIDI. XYZ waits for `fft_player::handleHiseEvent()` after reset. In ExternalData mode the FFT consumes the event rather than forwarding to T. Note-on selects the first matching transposed note, velocity and group; other events do not change playback. Set `engine.getCurrentSample().roundRobin` before note-on to select the group (one-based, default 1, no auto-increment). A miss clears the previous selection and queued output. Explicit `setSample()` is deferred: later callers can implement custom selection by not forwarding events.
- `ExternalData::getSampleWithRate()` shares the lookup used by the existing SNEX functions without changing their signatures or `SampleData` layout. `getCurrentSample()` returns a reference to a `StereoSample` extended with the selected zone's `sampleRate`. Check `isEmpty()` first, then use `data[0].size()`, `getPitchFactor()` and `loopRange` directly. Pitch metadata never changes playback speed. Hold a nonblocking data read guard when accessing borrowed provider memory.
- In Playback mode `setPosition()` atomically publishes a clamped seek. The voice applies the latest request before rendering, discarding queued frames but retaining the selection. Structural changes preserve the audible position. Initial synthesis is synchronous on the first render (not reset). Out-of-range windows are zero-padded.

### M1.3b/c - Independent hops and playback behaviour (implemented)

- `fft_player::setInputHopSize(factor)` accepts [-4, 4], default 1. Changes affect the next frame's outgoing hop. Double-precision analysis origins are rounded only for reading and FFTInfo. A frozen origin repeats the same source window, and reverse moves origins backwards without reversing samples inside each window. Neither is a finished musical algorithm. The cursor interpolates within each committed hop independently of host block boundaries.

- `fft_player::setLoopEnabled(1.0)` enables the selected sample's half-open loop range. Off by default. An empty or invalid range means the entire sample. Playback from before the loop includes the intro; a seek into the loop allows bidirectional wrapping. Changing the loop discards pending overlap and restarts from the mapped audible cursor. Only reads and the public cursor wrap, not FFTInfo. A single analysis window can cross many loop boundaries.
- Sources are read-only and RAM resident. Equal-rate playback reads straight into the time workspace, multiplying by the window and splitting contiguous runs at loop boundaries. The host buffer is output storage only. One-shot reads outside the file return zero.
- Convert mismatched rates before analysis, not by scaling input hops. The selected zone's source/host ratio maps the unwrapped host grid to native samples. Keep an exact native seek anchor even between host grid points. The normalised public cursor and loop markers refer to the native file. Zero rate means host rate; ratios outside [1/16, 16] silence the block.
- A shared 16-crossing Blackman-windowed sinc table supports random access. Widen the kernel for downsampling, normalise each phase for DC, extend one-shot edges within the kernel and wrap loop taps. Cache one unwindowed host-rate frame per channel in the input ring and convert only new samples in either direction. `source-rate` checks 44.1/96 kHz to 48 kHz, loop continuity, off-grid seeks, reverse, freeze and rejection of a 36 kHz tone. This is a correctness baseline, not a resampling quality or CPU benchmark.
- Reset clears all queued output and phase history before a voice starts. Defer expensive priming until rendering so start parameters can be applied first.
- Output demand drives processing. While the host needs samples, drain finalised output; when empty, generate a frame and commit the next synthesis hop. Advance the source once per spectral frame, never per host callback. With N=2048, H=512, input factor 0.75 and output factor 1, read origins advance 384 samples while each frame finalises 512. Eight 64-sample callbacks consume one hop after priming.
- Accumulate positions in double precision. For equal sample rates `Ha = H * inputFactor`, `Hs = H * outputFactor`; speed is `Ha/Hs`. Round absolute origins, not independent hop increments. Report actual frame deltas. At 0.93, `Ha = 476.16`, giving displacements of 476 and 477 without cumulative drift. Input zero and reverse are useful experiments; musical quality is up to T. Require bounded, positive synthesis progress and valid window coverage.
- `setOutputHopSize(factor)` accepts [0.25, 4], default 1, for player and synthesiser only. Limit Hs to at least one sample and at most the longest contiguous region of valid weights. Each clock uses a double-precision anchor and a frame count per constant-rate segment. Prime backwards from zero using the first output step. `FFTInfo::hopSize` remains nominal; `inputDelta` and `outputDelta` report the actual displacements.
- Accumulate weights alongside audio, normalise final samples and clear both rings. The player sums window products. The synthesiser sums a single nonnegative taper (absolute window to avoid FlatTop cancellation). The fixed-hop effect retains its precomputed synthesis window. `output-hops` tests fractional edits, identity after a nonzero seek, independent speed, DC continuity, coverage limits and minimum progress.
- Use synchronous preroll as a correctness reference. Anchor the first audible output to the requested position and include prior overlapping contributions. RAM removes the wait for input, not priming cost. Test impulse at start, unity reconstruction from sample zero, fractional progression over long renders, rapid retriggers, exact seeks, short files, loop wrap, freeze/reverse metadata and independence from host input/block size. Unequal hops alone are not pitch-preserving timestretching.

### M1.3d - Manual position control (implemented)

```cpp
using Player = wrap::fft_player<SpectralProcessor>;
Player player;
player.setPositionMode(Player::PositionMode::Manual);
player.setPosition(0.35);
```

- PositionMode is Playback (0, default) or Manual (1). Changing modes restarts overlap once at the next block boundary. Returning to Playback resumes from the most recently analysed centre unless a new seek is pending.
- Manual ignores InputHopSize. Each FFT frame samples the latest normalised Position, including during priming. The centre is rounded to the nearest host-rate sample, so `FFTInfo::inputPosition` is that centre minus N/2. Signed `inputDelta` reports the displacement from the previous window, including zero when stationary. Source-rate conversion, looping and one-shot padding still apply.
- Position modulation alone never clears queued audio, resets T or restarts synthesis. OutputHopSize continues to control the synthesis cadence. T owns phase evolution: repeatedly resynthesising identical complex coefficients is not automatically a phase-continuous freeze.
- **Possible optimisation (deferred): skip the forward FFT for an unchanged analysis window.** Benchmark copying a pristine cached spectrum against recomputing it. Never reuse bins modified by T. Invalidate on source or zone replacement, changes to the read mapping (including loop boundaries and rate), transform settings or window origin. Still call `setFFTInfo` and T, run the inverse transform and accumulate overlap on every output frame. Test with a destructive spectral edit before enabling this.

## M2 - Native vector maths

- `hise::VectorMath` in `hi_tools/hi_tools/VectorMath.h` is the native dispatch layer. Production callers (`hmath` and `FFTHelpers`) omit the backend template argument. Explicit `VectorOpBackend::Scalar`, `XSIMD` and `VendorLibrary` requests are for C++ tests and benchmarks. Check `isAvailable<Operation, Backend>()` before instantiating an optional backend; unavailable requests must fail to compile, never silently fall back.
- `Best` is a compile-time choice per operation and platform, not a runtime benchmark or a universal vendor preference. Start with the scalar reference. After numerical parity tests, profile optimised builds with representative FFT lengths and record the results before selecting winners. Reuse JUCE operations where appropriate. Compare Accelerate or IPP library calls and portable XSIMD where useful; do not write platform-specific intrinsics. No backend selectors in hmath or SNEX.
- Native `hmath::vcomplex2magphase(real, imag)` and `hmath::vmagphase2complex(mag, phase)` modify equal-length, non-overlapping planes in place. Phase is in radians, with zero phase for zero magnitude. `vector-backends` exercises unaligned 1025-bin blocks with guards. `conversion-parity` forces XSIMD and the compiled vendor implementation independently in each direction. It checks axes, finite extremes, phase modulo two pi, unwrapped input angles, guards, tails and sizes 0 through 8193 (selected lengths). Accelerate uses vDSP and vForce, IPP uses ippsCartToPolar_32f and ippsPolarToCart_32f. Both tile their outputs in 2 KiB of stack scratch. XSIMD uses the compiled default architecture and a scalar tail. Unprofiled platforms retain Scalar. SNEX registration remains M3.
- For profiling, rebuild the Release playground first. Run `python tools/snex_playground/buildandtest.py --test-release --no-cdb --test:snex_fft_tests --solo:conversion-parity`, then repeat with `--solo:vector-profile`. Use `python3` on macOS. Check the CPU, Release label and backend names. The benchmark times each direction separately for 17, 129, 513, 1025, 2049 and 8193 bins. Each result is the median of nine batches after warm-up, in ns/bin. Input restoration and checksums are outside the timed interval. Debug timings are not evidence for selecting a backend.
- For all remaining operations use the combined M2.6 command below. No separate M2.2-M2.5 Release runs are needed.

### M2.1c - Apple M1 Release results

Median ns/bin, measured with `vector-profile`. Forward is complex to magnitude/phase; inverse is magnitude/phase to complex.

| Bins | Forward Scalar | Forward XSIMD | Forward Accelerate | Inverse Scalar | Inverse XSIMD | Inverse Accelerate |
|---:|---:|---:|---:|---:|---:|---:|
| 17 | 11.457 | 2.713 | 3.882 | 10.114 | 1.895 | 2.522 |
| 129 | 11.004 | 2.364 | 2.762 | 10.107 | 1.387 | 1.062 |
| 513 | 10.824 | 2.306 | 2.691 | 10.090 | 1.302 | 0.941 |
| 1025 | 10.424 | 2.296 | 2.599 | 10.153 | 1.293 | 0.924 |
| 2049 | 10.397 | 2.287 | 2.588 | 10.088 | 1.291 | 0.907 |
| 8193 | 10.568 | 2.243 | 2.573 | 9.998 | 1.292 | 0.893 |

XSIMD wins forward at all measured sizes. Accelerate wins inverse except at 17 bins. Prefer a single compile-time choice per direction over a runtime threshold for that one case. These are isolated conversion costs, not end-to-end FFT timings. Prefer complex-domain propagation where it avoids polar conversion.

### M2.1d - Windows Intel Core i9-9900K Release results

Median ns/bin, measured with `vector-profile` at the same bin counts as the Apple M1 run.

| Bins | Forward Scalar | Forward XSIMD | Forward IPP | Inverse Scalar | Inverse XSIMD | Inverse IPP |
|---:|---:|---:|---:|---:|---:|---:|
| 17 | 25.904 | 5.061 | 5.095 | 13.178 | 4.109 | 3.593 |
| 129 | 20.949 | 3.870 | 2.271 | 12.934 | 3.079 | 0.842 |
| 513 | 30.459 | 3.747 | 2.048 | 13.166 | 2.946 | 0.786 |
| 1025 | 30.420 | 3.732 | 2.030 | 12.865 | 2.924 | 0.740 |
| 2049 | 21.132 | 3.706 | 1.998 | 15.481 | 2.912 | 0.667 |
| 8193 | 20.916 | 3.723 | 1.937 | 19.915 | 2.909 | 0.659 |

IPP wins both directions except forward at 17 bins, where XSIMD leads by 0.034 ns/bin. At 1025 bins the two IPP medians sum to 2.770 ns/bin versus 6.656 for XSIMD and 43.285 for Scalar. No size-dependent dispatch is warranted. XSIMD also beats Scalar in every measurement, so it is the Windows x64 choice without IPP. Both candidates were tested explicitly in the IPP-enabled build; a separate non-IPP build was not measured.

### M2.2 - Complex arithmetic

All planes have equal length. The two planes of a complex operand must not overlap. Products permit an identical second operand for self-products, but not partial overlap. No render-path allocations.

| Native hmath call | Result |
|---|---|
| `vcmul(x, y, a, b)` | Replace `x + iy` with `(x + iy) * (a + ib)`. |
| `vcmulconj(x, y, a, b)` | As above, conjugating the second operand only. |
| `vcnormalise(x, y)` | Scale each nonzero bin to unit magnitude, leaving zero bins at zero. |
| `vcmagsq(dst, x, y)` | Write `x*x + y*y` to a separate destination, returning `dst`. |

Compare Scalar, XSIMD and Accelerate or IPP independently. Normalisation uses double precision for extreme bins to avoid overflow or underflow of the squared norm. IPP products use split real operations rather than repacking to interleaved complex. Vendor scratch is bounded by the 256-bin tile (at most 4 KiB for IPP products).

The original `--solo:complex` subset still selects `m2-complex-parity` and `complex-profile`. Parity uses double precision complex references, unaligned planes, guards, self-products, extreme normalisation inputs and lengths through 8193. The profile shares the M2.1 timing harness, restoring all operands outside the timed interval. Expect 72 rows with three backends, four operations and six sizes. Use only passing Release runs to select defaults. The original `--solo:vector-profile` remains conversion-only.

### M2.3 - Phase and trigonometry

`vatan2(y, x)` replaces y with the angle in radians (zero at the origin). `vhypot(x, y)` replaces x with Euclidean length, using a scaled reference for extreme bins. `vsincos(sine, cosine, angle)` writes two distinct outputs without modifying the input. `vwrapphase(phase)` wraps radians into `[-pi, pi)` using the float period. XSIMD splits the period to avoid cancellation for bounded turn counts and uses the scalar remainder for large arguments. No direct vendor wrap candidate. Single-destination methods return the modified block.

### M2.4 - Arithmetic

`vdiv(dst, divisor)` and `vsqrt(dst)` operate in place on nonzero divisors and nonnegative radicands respectively. No implicit clipping or epsilon. `vaddmul(dst, a, b)` accumulates the element-wise product, while `vaddmuls(dst, a, scale)` uses a scalar multiplier. All return `dst`. JUCE `FloatVectorOperations::addWithMultiply` is an explicit candidate for both accumulators. The default Apple JUCE build already delegates to vDSP, so do not profile duplicate direct vDSP calls there.

### M2.5 - Reductions

`venergy(x)` returns the sum of squares, not the mean or RMS. `vdot(x, y)` returns the sum of pairwise products. Both return a float and yield zero for empty inputs. Scalar accumulates in double. XSIMD reduces bounded sections with two float accumulators and sums partials in double. Accelerate uses vDSP_svesq/vDSP_dotpr and IPP uses ippsDotProd_32f. Parity checks include exact cancellation, self-products, empty inputs and comparison against double references with error scaled by the sum of absolute products.

### M2.6 - Combined Release selection

Rebuild the Release playground and run once on each machine (`python` instead of `python3` on Windows):

```text
python3 tools/snex_playground/buildandtest.py --test-release --no-cdb --test:snex_fft_tests --solo:m2
```

The substring filter selects `m2-complex-parity`, `m2-real-parity` and `m2-profile`. Check for three passing results, the Release label and the expected CPU. This covers all 14 M2.2-M2.5 methods at the six M2.1 lengths, not the already selected conversions. Expect 246 CSV rows on default macOS and 258 with Windows IPP (two extra JUCE vs IPP comparisons). Each frame's reduction output is stored and consumed after timing. Use the complete measurements to set `preferredBackend` per operation and platform. Unmeasured platforms retain Scalar for these 14 operations. Do not select defaults from Debug measurements.

#### M2.6a - Apple M1 Release

Median ns/bin at 1025 bins (2048-point FFT). Selection considers all six measured lengths, prioritising 513-8193 bins. The library column is Accelerate except for the two multiply-adds, which use JUCE's vDSP path.

| Method | Scalar | XSIMD | Library | Best |
|---|---:|---:|---:|---|
| vcmul | 0.232 | 0.232 | 0.345 | XSIMD |
| vcmulconj | 0.224 | 0.223 | 0.334 | XSIMD |
| vcnormalise | 1.341 | 0.628 | 2.102 | XSIMD |
| vcmagsq | 0.111 | 0.121 | 0.136 | Scalar |
| vatan2 | 9.343 | 1.781 | 1.399 | Accelerate |
| vhypot | 1.260 | 0.429 | 1.524 | XSIMD |
| vsincos | 10.098 | 1.221 | 0.746 | Accelerate |
| vwrapphase | 13.988 | 0.605 | - | XSIMD |
| vdiv | 0.106 | 0.138 | 0.159 | Scalar |
| vsqrt | 0.156 | 0.193 | 0.303 | Scalar |
| vaddmul | 0.155 | 0.153 | 0.055 | JUCE |
| vaddmuls | 0.106 | 0.109 | 0.059 | JUCE |
| venergy | 0.829 | 0.062 | 0.047 | Accelerate |
| vdot | 0.886 | 0.093 | 0.093 | XSIMD |

XSIMD and Scalar are nearly tied for complex products; XSIMD leads at 17, 129 and 8193 bins for both. XSIMD matches or beats Accelerate at every dot-product length. Both JUCE accumulators win from 513 bins up. Accelerate wins standalone atan2, sincos and energy from 129 bins up. Keep the separately benchmarked M2.1 conversion choices unchanged.

#### M2.6b - Windows Intel Core i9-9900K Release

Median ns/bin at 1025 bins. Both choices use measurements from the same IPP-enabled build. The non-IPP column selects among the other explicitly tested candidates, not a separate non-IPP build.

| Method | Scalar | XSIMD | JUCE | IPP | Best with IPP | Without IPP |
|---|---:|---:|---:|---:|---|---|
| vcmul | 0.302 | 0.299 | - | 0.409 | XSIMD | XSIMD |
| vcmulconj | 0.312 | 0.312 | - | 0.409 | XSIMD | XSIMD |
| vcnormalise | 3.109 | 0.604 | - | 1.976 | XSIMD | XSIMD |
| vcmagsq | 0.201 | 0.186 | - | 0.173 | IPP | XSIMD |
| vatan2 | 22.008 | 3.078 | - | 1.111 | IPP | XSIMD |
| vhypot | 3.292 | 0.403 | - | 1.325 | XSIMD | XSIMD |
| vsincos | 12.740 | 2.867 | - | 0.897 | IPP | XSIMD |
| vwrapphase | 23.141 | 0.963 | - | - | XSIMD | XSIMD |
| vdiv | 0.161 | 0.161 | - | 0.179 | Scalar | Scalar |
| vsqrt | 0.161 | 0.161 | - | 0.173 | Scalar | Scalar |
| vaddmul | 0.201 | 0.205 | 0.205 | 0.176 | IPP | Scalar |
| vaddmuls | 0.129 | 0.132 | 0.129 | 0.098 | IPP | Scalar |
| venergy | 0.850 | 0.110 | - | 0.069 | IPP | XSIMD |
| vdot | 0.853 | 0.129 | - | 0.091 | IPP | XSIMD |

XSIMD wins normalisation and hypot at all six sizes. Keep both complex products on XSIMD: they are close to Scalar at typical sizes and beat IPP throughout. Scalar and XSIMD tie for division and square root at 513, 1025 and 2049 bins. IPP wins both reductions and both trigonometric functions at every length. IPP wins squared magnitude and scalar multiply-add from 129 bins up, and vector multiply-add throughout. No runtime size thresholds. The conversion choices from M2.1 remain unchanged.

## M3 - SNEX integration

Keep FFT plans and transform calls native. Register wrappers under `#include <wrap>` following existing wrapper forwarding and callback patterns. Exercise each step through `SnexFFTTest`.

- M3.1 - Vector maths (complete). SNEX `Math` exposes the 16 M2 methods with the same argument order as `hmath`. Derive block references, const inputs and return types from native signatures. Register MIR names in `NativeBuiltinFunctionMap`. The `snex-vector-math` case compares all four planes and scalar results against native calls on 17 bins, including `Math.venergy(Math.vsqrt(x))`. Four-argument native calls use the existing variadic dispatcher; interpreted dynamic callbacks are identified during pointer resolution. No per-call dispatch checks added.
- M3.2 - `FFTInfo` (complete). Register all nine native fields with 16-byte alignment and 64-byte stride. `snex-fft-info` checks zero defaults, const references, copying into processor state and native parity independently of wrappers. All six const helpers return double and use syntax-tree inliners so MIR sees arithmetic rather than external calls. A zero denominator returns zero for an unprepared frame.
  - `getFrequencyResolution()` returns Hz per bin. `getBinFrequency(int bin)` and `getBinIndex(double frequency)` convert between bin centres and Hz without clamping or rounding the inverse.
  - `getExpectedPhaseAdvance(int bin)` returns unwrapped radians for the signed analysis displacement: `2 * pi * bin * inputDelta / fftSize`. Zero on reset or freeze. This is not a synthesis phase increment.
  - `getInputTime()` and `getOutputTime()` return signed window origins in seconds at the processing sample rate. No latency compensation.
  - Interpreter plain same-type struct assignment copies storage rather than writing a pointer. AST and MIR double literals use JUCE numeric serialisation to avoid rounding phase constants to display precision.
- M3.3a - Opaque native root lifetime (complete). The earlier compiler-side `constructedEntries` fix (`670aa1a37`) unwinds compiler storage, not the separate root bytes used by MIR and the interpreter. Defer default placement constructors for opaque native leaves until runtime storage exists. The owning function collection tracks successful constructions and tears them down in reverse order before releasing storage, including on partial initialisation failure. A shared interpreter borrows MIR storage without repeating construction. Native placement uses `getNativeRootStorage()` internally; the public `getRootStorage()` must not allow borrowing from another interpreter. The `snex_complex_tests` case `processor-root-state` checks this distinction. Plain assignment cannot overwrite opaque storage. The `native-root-lifetime` test uses a pointer-sized owner, checks global, nested and templated addresses, multiple instances, shared storage, failed compilation and a throwing fourth constructor. No function-local heap-owning objects. Portable artifact loading has separate lifetime machinery and is not covered by this test.
- M3.3a.2 - Native copy policy (complete). Opaque native storage, not merely a pointer field, makes a type non-copyable. Propagate through inline structs, templates and fixed spans. Reject copy initialisation, assignment, by-value parameters and by-value returns. Mutable and const references borrow the original storage without invoking constructors or destructors. `native-copy-policy` checks diagnostics before construction, reference identity and lifetime, a nested `core::gain<1>`, ordinary `FFTInfo` copies and by-value borrowed descriptors (`block`, `PrepareSpecs`, `ExternalData`). MIR imports a shared native member label once across const and mutable receivers.
- M3.3b.1 - Registration and configuration (complete). `wrap::fft<T>` stores the SNEX child and the opaque native engine inline, using M3.3a construction rather than a separate heap-allocated handle. Native C++ layout is unchanged. `snex-fft-wrapper` exercises independent instances, both accessors, four named and indexed controls, size/hop/latency queries, child parameter 12 via wrapper index 16 and rejection of assignment. M3.3b.3 adds audio checks for live window and format changes.
- M3.3b.2 - Processing bridge (complete). Native code schedules and transforms frames. A stack `FFTSession` spans the generated SNEX calls, holding a nonblocking read guard for render/reset or a writer for structural edits. On contention the effect passes through. Each `next()` finishes the preceding frame before testing for more host input, including at exact block boundaries. The compiler checks `void setFFTInfo(const FFTInfo&)` during specialisation and emits the call immediately before child `process(ProcessDataDyn&)` only when present. `snex-fft-processing` covers five rejected signatures without rendering, identity and half-gain reconstruction, spectral dimensions, frame sequence, 64-sample latency, reset, typed and dynamic mono host blocks.
- M3.3b.3 - Integration (complete). `snex-fft-integration` compiles the same `SNEX_NODE` spectral child and `wrap::fix<2, wrap::fft<T>>` aliases as C++ and SNEX. Use `SNEX_NODE` on standalone spectral leaves so exported C++ has the scriptnode object accessors. Compare stereo output, latency, frame progression, prepare/reset counts and dimensions across irregular blocks, duplicate size edits, resize, an invalid intermediate Hann/no-overlap combination, recovery with a rectangular window and a polar-to-complex switch. A held bridge writer must pass audio through without advancing state. This checks source compatibility, not the complete plugin export pipeline.
- M3.4 - Analyser and synthesiser (complete). `wrap::fft_analyser<T>` and `wrap::fft_synthesiser<T>` share the effect's SNEX bridge and callback validation. Each native state is constructed in its fixed mode. The analyser finishes complete input windows even at block boundaries. The synthesiser primes on demand, generates only while output is requested, and silences unprepared or contended blocks. `setOutputHopSize()` and `Parameters::OutputHopSize` (4) update the native atomic hop factor without structural rebuild or child reset. `snex-fft-modes` runs both wrappers in one module, checking exact dry passthrough with a destructive meter, child offsets 4 and 5, oscillator level and phase from sample zero, live 16-to-8.5 sample hop changes, frame counts, reset and lock contention.
- M3.5 - Player (complete). `wrap::fft_player<T>` specialises the same bridge with `PlayerProcessor`. `setExternalData` requires the provider write lock. `handleHiseEvent` selects XYZ zones on note-on. `auto& sample = node.getCurrentSample();` borrows the live `StereoSample` fields and helpers plus the selected zone's `sampleRate`; set `sample.roundRobin` before note-on. Do not retain borrowed audio across source edits. `FFTPlayerSession` holds the provider try-read guard through the last spectral callback, checks playback once per block and forwards native reset requests to the child before processing. Contention silences without consuming a seek. `snex-fft-player` compares rendered audio, cursor, child resets and FFT metadata against native C++ for typed/dynamic stereo, seek, loop, freeze, reverse, fractional hops, manual scrub and a replacement XYZ map with transposed key, velocity, round robin and a different source rate. All nine parameter IDs are available through the wrapper alias; child parameters start at 9.
- Import isolation: register the native FFT engine and session types at wrapper specialisation, not when including `<wrap>`. The compiler collects imports from all registered types, even when unused. `Selected library native imports` must pass unchanged. The fixed builtin registry still excludes FFT callbacks. Resolve only requested FFT labels from `PortableFFT`.
- M3.6a - Portable MIR (playground verified). `snex_FFTBridge.h` contains the shared native engine and session hooks. Lowering checks session sizes and discovers engine members in the serialized global layouts. The loader checks actual MIR allocation extents, alignment and overlap before constructing engines in place. It uses the existing native teardown and failed-load rollback path. No new wire fields or render-time lookup. The artifact requires compatible native storage sizes; this is not a guarantee of ABI equivalence between builds. `snex-fft-portable-lifetime` tests two players in one struct, independent plan sizes, child initializers, rejection of a corrupt second engine and successful replacement. The four example tests use an explicit audited MIR export alongside the selected comparison backend.
- M3.6b - SNEX examples (complete, done first). `hi_snex/unit_test/fft_examples/` contains four independent mono sources. Prepend `#include <wrap>` to one file at a time for SNEX. Call `prepare` at 48 kHz, then `process` with dynamic mono blocks. `SpectralGain.h` halves magnitude with 256 samples of latency. `BinMeter.h` passes audio through and reports bin 8 (1500 Hz) via `getLevel()` every 256 samples. `BinOscillator.h` generates a half-scale cosine at that frequency using absolute output time. `LoopPlayer.h` takes a RAM audio file via `setExternalData(data, 0)` and a normalised `seek` position. Run all four using `--test:snex_fft_tests --solo:snex-fft-example` on each backend.
- M3.6c - Native source parity (complete). Include the same files in separate C++ fixture structs so each engine dies before JUCE shutdown and before its borrowed audio. Only the SNEX harness prepends `#include <wrap>`. The C++ `SNEX_NODE` macro forwards `setParameter<P>` even on parameterless nodes, so provide an empty template callback there. Both versions render the same blocks against the same numerical references. This does not test the production C++ exporter.

## M4 - Research harness

Use `snex_compiler` as a single-experiment runner. Javascript metadata owns test scenarios and assertions. Python owns orchestration and numerical analysis. Use the Debug build workflow in `tools/snex_compiler/README.md` for focused regressions. Release builds remain maintainer-only.

- M4.1 (`e61dee832`) - Simulator correctness. Debug and JIT O1 passed 137 Timeline assertions each with fixed and seeded blocks. Four debug/JIT O0 WAVs matched the 131-sample reference within one 24-bit step. Invalid callbacks (wrong result), duplicate slots, missing files and invalid parameter indices returned exit code 1. Use explicit numeric sample rates, stable timestamp ordering, half-open host blocks, per-block seeded `fruity-loops` sizes (`--seed:1` by default), correct mono/stereo frame dispatch, validated external slots and metadata-relative audio files. Runtime callables accept Javascript function objects and explicit `isDebugCall` and `realtimeSafe` flags. The `simulator/Timeline` example checks a 131-sample render with fractional automation, same-sample events, MIDI, sparse sources and a Javascript callback.
- M4.1 follow-up - Explicit O0 must clear session defaults. The old CLI selected full JIT optimisation instead. `NoDebugCalls` also skipped every second adjacent top-level debug call because the pass compacted siblings while iterating. Defer compaction until the loop ends, and take ownership before runtime callable validation can throw. The strengthened portable debug gate regression and all 36 FFT cases passed with both backend selections. Recheck CLI O0 (137 assertions) and O3 (all stripped) after rebuilding.
- M4.2a (`bcd113696`) - `ValidatedJSON` function schemas use child zero for the return type and subsequent children for positional arguments. Validate native calls, convert numeric arrays to signals, clear evaluation state after every invocation and generate Javascript documentation from registered methods. `Array[JSON]` has one recursive element schema. The maintainer confirmed all focused `JSON Validator tests` passed on Windows.
- M4.2b - Separate built-in Javascript API documentation from user configuration in `--help --js`. Use the same registrations with dummy callbacks for help. Replace `EventList` with `ParameterEvents` and `HiseEvents` (automation first at equal timestamps). Replace `Tests` with SNEX `unit_tests` enum lookup. Share assertion counters and exit codes with Javascript `Test`, including `expectAlmostEquals` and `expectSignalEquals`. Accept buffers and numeric arrays as signals.
  - Windows Debug build: maintainer verified `python tools/snex_compiler/buildandtest.py --test:Timeline --backend:jit --optimizations:O3`. The rebuilt executable passed 13 assertions on JIT O3 and 156 on JIT O0 with both fixed 64-sample blocks and seeded `fruity-loops` (42). The native callable table check reported no mismatch. `--help --js` lists all five namespaces and nested listener fields. macOS build workflow not yet exercised.
  - `Listeners.onPrepare(specs)` and `onReset()` report the preparation and implicit reset once; `onParameterChange(index, value)` follows each scheduled edit. `onFinish(result)` receives owned channels and linear statistics after profiling even without WAV output. `onDumpBuffer(id, buffer)` borrows SNEX data only during the call. Use `Signal.toArray` for snapshots.
- M4.2c (complete) - The interpreter passed a block value where native variadic dispatch expected a descriptor pointer. Cache API block slots at construction and borrow the live descriptors during dispatch. Timeline passes unchanged on Debug and JIT O0 (156 each) and JIT O3 (13). Mono-only creation now generates mono TestSignal data. `python tools/snex_compiler/buildandtest.py --test-js` checks generated metadata, failure diagnostics, exit codes, agent JSON, float WAV and CSV dumps, and stereo reference loading at the original rate. Javascript file paths are relative to metadata unless absolute.
- M4.3 (complete) - `--profile` retains mean and peak DSP chunk load. `--trace:new.csv` implies profiling and records host and chunk rows with absolute position, length and elapsed microseconds. Host timings include event dispatch. Write the CSV after rendering. The Windows Debug `--test-js` suite verified three hosts and five chunks on Timeline with JIT `--optimizations:O3`. Do not use Debug timings for performance comparisons.
- M4.4a (complete) - `examples/fft/IdentityPlayer` processes silent stereo host input using a 1024-point identity player fed from audio slot zero. `python tools/snex_compiler/buildandtest.py --test-fft` passed all eight Windows Debug runs (interpreter O0 and JIT O3, 64-sample blocks). Both channels matched the decoded reference from sample zero through the last sample within 0.00001 on `beat.wav`, `breakbeat.wav`, `guitarloop.wav` and a temporary 2053-frame stereo impulse fixture. Host rate equals source rate. Block processing only.
- Listening experiment after M4.4a - `python tools/snex_compiler/buildandtest.py --render-pitch` renders `fft/PitchPlayer.snex` at +7 semitones on the three real loops with naive bin shifting, independent phase propagation and nearest-peak phase locking. Check off-bin tones before listening. This is a fixed upward shift at unity transport, not the general M5 vocoder. The parser now groups chained subtraction left to right. The original phase expression with `Math.wrap` passes both off-bin tone checks.
- M4.4b - Transport and source-rate tests: seeking, looping, reverse, freeze, retriggering and mismatched source rates.
- M4.4c - Internal spectral checks: bins, phase, frame positions and deltas.
- M4.4d - Compare renders across backends and host block partitions.
- M4.5 - Python experiment matrices, NumPy/SciPy analysis and reporting.

Create reproducible renders and compare 32/64/128/512-sample callbacks, cold vs warm starts, simultaneous starts, maximum and high-percentile callback duration, steady CPU, RAM per source/voice and load time. At 48 kHz a 64-sample callback has 1.33 ms for the entire graph, not per voice. Measure spectral frame counts and first audible sample separately. Use release measurements for performance conclusions.

## M5 and beyond - Timestretch research

1. Establish level-matched references: bundled and current upstream Signalsmith, correctly primed Rubber Band R3 if licensed, and Elastique Pro renders when available. Commercial internals are proprietary; use listening results, not assumptions of algorithm parity.
2. Implement a simple SNEX phase vocoder using actual input/output deltas. Verify unity reconstruction, pitch preservation, independent time and pitch, stereo phase stability, off-bin tones, dynamic changes and loop timing. Compare identity phase locking, phase-gradient reconstruction and complex prediction in interchangeable T processors.
3. Prioritise whole-source offline transient and harmonic analysis. RAM allows non-causal lookahead. Investigate short 512/1024 and long 4096 windows with complementary masks and coherent delay/phase alignment; do not just sum two independently stretched outputs. Evaluate noise treatment, optional formants and bandlimited resampling. Scale window durations appropriately with sample rate.
4. Build immutable per-source analysis and private, preallocated per-voice synthesis state. Cache starts, slices, loop boundaries and common beat offsets before full spectrograms. At 4096/512 a complex stereo float STFT costs about 8x decoded float audio (about 2.4 GB for 300 MB), while four initial frames cost about 128 KB per stereo source. Cache keys include source revision, position, channel, window, size and boundary policy. A mutable spectrum must not corrupt shared data. Analysis reuse does not supply missing synthesis history.
5. Compare startup strategies below against full synchronous priming. Then integrate the proven engine into `core.stretch_player` and optionally the sampler, keeping MIDI, tempo and sample mapping outside the spectral core.

### Startup and CPU experiments

- First choice: immutable cached analysis and selected synthesis checkpoints. Cache rendered output or whole prewarmed voices only for predictable starts; pitch, speed, processor state and simultaneous retriggers complicate reuse. Always define cache-miss behaviour.
- Distribute forward transform, callback, inverse and overlap work ahead of deadlines; stagger simultaneous voices without changing audible timing. T remains atomic. Budget extra output lookahead and never wait for a worker on the audio thread.
- For detected attacks only, experiment with immediate high-quality resampled playback while preparing the sustain. Match pitch, source time and phase at handoff; avoid comb filtering and compensate protected attack duration to preserve beat sync. Not a general solution for sustained slices.
- For cold arbitrary seeks, compare short initial FFTs against full-window state reconstruction. A 512-point window at 48 kHz has 93.75 Hz bin spacing. Changing order in place loses history; align separately prepared paths and measure the transition.
- Listen blind to drums, cymbals, piano, vocals, guitar, low bass, sustained pads, dense mixes and wide stereo ambience. Measure pre-echo, attack spread, phase drift and timing. Test modest tempo shifts first, then 0.5x to 2x, extremes, pitch changes, retriggers and loop edits. No quality claim until measured.

## Reading list

- [Driedger and Mueller, A Review of Time-Scale Modification of Music Signals](https://audiolabs-erlangen.de/resources/MIR/PCD_AudioLabs/2016_DriedgerMueller_TSMOverview_AppliedSciences_ePrint.pdf) - OLA, WSOLA, phase vocoders and hybrids.
- [Juillerat and Hirsbrunner, Adaptive Multiresolution Phase Vocoder](https://www.pitchtech.ch/Confs/ICASSP2017/0000716.pdf) - local time/frequency resolution.
- [Driedger, Mueller and Ewert, Harmonic-Percussive Separation](https://www.audiolabs-erlangen.de/resources/2014-SPL-HPTSM) - listening examples and hybrid processing.
- [Prusa and Holighaus, Phase Vocoder Done Right](https://arxiv.org/abs/2202.07382) - phase gradient integration.
- [Karrer et al., PhaVoRIT](https://hci.rwth-aachen.de/publications/karrer2006a.pdf) - interactive processing and transients.
- [Signalsmith design](https://signalsmith-audio.co.uk/writing/2023/stretch-design/) and [upstream code](https://github.com/Signalsmith-Audio/signalsmith-stretch) - phase prediction, seek and distributed work.
- [Rubber Band API](https://breakfastquay.com/rubberband/code-doc/classRubberBand_1_1RubberBandStretcher.html) and [Elastique Pro Direct API](https://licensing.zplane.de/uploads/SDK/ELASTIQUE-PRO/V3/manual/elastique_pro_v3_sdk_directapi_documentation.pdf) - reference buffering, delay and prefill contracts.
