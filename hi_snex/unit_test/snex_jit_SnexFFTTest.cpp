namespace snex
{
// Give the local DSP fixtures the same object accessors as a scriptnode leaf.
template <class T> struct FFTTestNode : T
{
	SN_GET_SELF_AS_OBJECT(FFTTestNode);
};

struct FFTIdentity
{
	SN_GET_SELF_AS_OBJECT(FFTIdentity);
	int frames = 0;
	void reset() { frames = 0; }
	void process(Types::ProcessDataDyn&) { ++frames; }
};

/** Setup: Compile one SNEX function per vector operation, each receiving four independent blocks.
 *  Scenario: Run each function and its native equivalent on identical odd-length input.
 *  Expected: Both output planes, untouched inputs, reductions and chained block returns agree.
 */
void SnexFFTTest::testSnexVectorMath()
{
	if (!shouldRunTest("snex-vector-math"))
		return;

	struct Case
	{
		const char* name;
		const char* body;
		float (*native)(block&, block&, block&, block&);
	};

#define VECTOR_CASE(fn, ...) { #fn, "Math." #fn "(" #__VA_ARGS__ "); return 0.0f;", \
	[](block& x, block& y, block& a, block& b) { hmath::fn(__VA_ARGS__); return 0.0f; } }
	const Case cases[] =
	{
		VECTOR_CASE(vcomplex2magphase, x, y),
		VECTOR_CASE(vmagphase2complex, x, y),
		VECTOR_CASE(vcmul, x, y, a, b),
		VECTOR_CASE(vcmulconj, x, y, a, b),
		VECTOR_CASE(vcnormalise, x, y),
		VECTOR_CASE(vcmagsq, x, a, b),
		VECTOR_CASE(vatan2, y, x),
		VECTOR_CASE(vhypot, x, y),
		VECTOR_CASE(vsincos, x, y, a),
		VECTOR_CASE(vwrapphase, x),
		VECTOR_CASE(vdiv, x, y),
		VECTOR_CASE(vsqrt, x),
		VECTOR_CASE(vaddmul, x, a, b),
		VECTOR_CASE(vaddmuls, x, a, -0.75f),
		VECTOR_CASE(vramp, x, 1.0f, -0.125f),
		VECTOR_CASE(vthresh, x, 2.5f),
		VECTOR_CASE(vmax, y, a),
		{ "venergy", "return Math.venergy(x);",
			[](block& x, block&, block&, block&) { return hmath::venergy(x); } },
		{ "vdot", "return Math.vdot(a, b);",
			[](block&, block&, block& a, block& b) { return hmath::vdot(a, b); } },
		{ "chain", "return Math.venergy(Math.vsqrt(x));",
			[](block& x, block&, block&, block&) { return hmath::venergy(hmath::vsqrt(x)); } }
	};
#undef VECTOR_CASE

	juce::String code;
	for (const auto& c : cases)
		code << "float test_" << c.name << "(span<block, 4>& planes) { "
		     << "auto& x = planes[0]; auto& y = planes[1]; "
		     << "const auto& a = planes[2]; const auto& b = planes[3]; " << c.body << " }\n";

	jit::GlobalScope scope;
	jit::Compiler compiler(scope);
	auto obj = compiler.compileJitObject(code);
	const auto result = compiler.getCompileResult();
	expect(result.wasOk(), result.getErrorMessage());
	if (result.failed())
		return;

	for (const auto& c : cases)
	{
		constexpr int n = 17;
		std::array<float, 4 * n> data;
		for (int i = 0; i < 4 * n; ++i)
			data[i] = i < n ? 0.5f * (i + 1) : 0.125f * (i - 35) + 0.0625f;
		auto reference = data;
		span<block, 4> planes;
		for (int i = 0; i < 4; ++i)
			planes[i].referToRawData(data.data() + i * n, n);
		auto* p = reference.data();
		block rx(p, n), ry(p + n, n), ra(p + 2 * n, n), rb(p + 3 * n, n);
		const float expected = c.native(rx, ry, ra, rb);
		const float actual = obj[juce::Identifier(juce::String("test_") + c.name)].call<float>(&planes);
		expect(std::abs(expected - actual) < 1.0e-5f, c.name);
		expect(std::equal(data.begin(), data.end(), reference.begin(),
		                  [](float u, float v) { return std::abs(u - v) < 1.0e-6f; }), c.name);
	}
}

/** Setup: Register FFTInfo without a wrapper and pass a native frame by const reference.
 *  Scenario: Copy the frame into member storage and evaluate all six helpers from SNEX.
 *  Expected: Native layout, zero defaults, fractional bins, signed times and actual analysis hops agree.
 */
void SnexFFTTest::testSnexFFTInfo()
{
	if (!shouldRunTest("snex-fft-info"))
		return;

	jit::GlobalScope scope;
	jit::Compiler compiler(scope);
	Types::SnexObjectDatabase::registerObjects(compiler, 2, {});
	auto type = compiler.getComplexType(jit::NamespacedIdentifier("FFTInfo"));
	expect(type->getRequiredByteSize() == sizeof(Types::FFTInfo));
	expect(type->getRequiredAlignment() == alignof(Types::FFTInfo));

	auto obj = compiler.compileJitObject(R"(
		struct Processor
		{
			FFTInfo current;
			void update(const FFTInfo& frame) { current = frame; }
		};
		Processor processor;
		int copyFrame(const FFTInfo& frame)
		{
			processor.update(frame);
			return processor.current.numBins + processor.current.hopSize + processor.current.frameIndex;
		}
		double readBin(const FFTInfo& frame, int bin) { return frame.getBinFrequency(bin); }
		double frequency(int bin) { return readBin(processor.current, bin); }
		double indexFor(double hz) { return processor.current.getBinIndex(hz); }
		double resolution(int unused) { return processor.current.getFrequencyResolution(); }
		double advance(int bin) { return processor.current.getExpectedPhaseAdvance(bin); }
		double inputTime(int unused) { return processor.current.getInputTime(); }
		double outputTime(int unused) { return processor.current.getOutputTime(); }
		double delta(int unused) { return processor.current.outputDelta; }
	)");
	const auto result = compiler.getCompileResult();
	expect(result.wasOk(), result.getErrorMessage());
	if (result.failed())
		return;

	auto check = [&](const Types::FFTInfo& frame)
	{
		expect(std::abs(obj["frequency"].call<double>(7) - frame.getBinFrequency(7)) < 1.0e-10, "frequency");
		expect(std::abs(obj["indexFor"].call<double>(250.0) - frame.getBinIndex(250.0)) < 1.0e-10, "index");
		expect(obj["resolution"].call<double>(0) == frame.getFrequencyResolution(), "resolution");
		const double phase = obj["advance"].call<double>(7);
		expect(std::abs(phase - frame.getExpectedPhaseAdvance(7)) < 1.0e-10, "phase: " + juce::String(phase, 15));
		expect(obj["inputTime"].call<double>(0) == frame.getInputTime(), "input time");
		expect(obj["outputTime"].call<double>(0) == frame.getOutputTime(), "output time");
		expect(obj["delta"].call<double>(0) == frame.outputDelta, "output delta");
	};
	check({});
	Types::FFTInfo frame { 2048, 1025, 512, 3, 48000.0, -12000.0, 24000.0, -256.0, 400.0 };
	expect(frame.getBinFrequency(1024) == 24000.0 && frame.getBinIndex(117.1875) == 5.0);
	expect(std::abs(frame.getExpectedPhaseAdvance(7) + 1.75 * juce::MathConstants<double>::pi) < 1.0e-10);
	for (double hop : { -256.0, 0.0, 513.0 })
	{
		frame.inputDelta = hop;
		auto source = frame;
		expect(obj["copyFrame"].call<int>(&source) == 1540);
		source = {};
		check(frame);
	}
}

/** Setup: Two FFT wrappers with independent native engines and parameterised SNEX children.
 *  Scenario: Configure one directly and by index, then address child parameter 12 both ways.
 *  Expected: Native defaults, isolated configuration and child state, and no wrapper copies.
 */
void SnexFFTTest::testSnexFFTWrapper()
{
	if (!shouldRunTest("snex-fft-wrapper"))
		return;

	const juce::String definitions = R"(
		#include <wrap>
		struct SpectralProcessor
		{
			double gain = 1.0;
			template <int P> void setParameter(double value) { if (P == 12) gain = value; }
			double getGain() { return gain; }
		};
		using FFTProcessor = wrap::fft<SpectralProcessor>;
		FFTProcessor node;
		wrap::fft<SpectralProcessor> other;
	)";
	for (bool copy : { false, true })
	{
		jit::GlobalScope scope;
		jit::Compiler compiler(scope);
		Types::LibraryBuilderBase::List libraries;
		libraries.add(new Types::WrapLibraryBuilder(compiler, 2));
		Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);
		if (copy)
		{
			auto rejected = compiler.compileJitObject(definitions + "void test() { other = node; }");
			auto error = compiler.getCompileResult().getErrorMessage();
			expect(!rejected && error.contains("Cannot copy-assign"), error);
			continue;
		}

		auto obj = compiler.compileJitObject(definitions + R"(
			int defaults() { return other.getFFTSize() + other.getHopSize() + other.getLatency(); }
			int setup(int size)
			{
				node.getObject().setFFTSize((double)size);
				node.setWindowType(3.0);
				node.setOverlap(0.5);
				node.setDataFormat(0.0);
				return node.getFFTSize() + node.getHopSize();
			}
			int named()
			{
				node.setParameter<FFTProcessor::Parameters::FFTSize>(FFTProcessor::FFTSize::S1024);
				node.setParameter<FFTProcessor::Parameters::WindowType>(3.0);
				node.setParameter<FFTProcessor::Parameters::Overlap>(0.5);
				node.setParameter<FFTProcessor::Parameters::DataFormat>(0.0);
				return node.getFFTSize() + node.getHopSize();
			}
			int indexed(int size)
			{
				node.setParameter<0>((double)size);
				node.setParameter<1>(2.0);
				node.setParameter<2>(0.75);
				node.setParameter<3>(1.0);
				return node.getObject().getFFTSize() + node.getHopSize();
			}
			double direct(double v)
			{
				node.getWrappedObject().setParameter<12>(v);
				return node.getWrappedObject().getGain();
			}
			double forward(double v)
			{
				node.setParameter<16>(v);
				return node.getWrappedObject().getGain();
			}
			double untouched() { return other.getWrappedObject().getGain(); }
		)");
		auto result = compiler.getCompileResult();
		expect((bool)obj, result.getErrorMessage());
		if (!obj)
			return;
		// Instantiating only the effect must not pull in the other modes' native callbacks.
		bool state = false, session = false;
		for (const auto& entry : compiler.getFunctionMap())
		{
			if (!entry.label.startsWith("FFT"))
				continue;
			state |= entry.label.startsWith("FFTState_");
			session |= entry.label.startsWith("FFTSession_");
			expect(entry.label.startsWith("FFTState_") || entry.label.startsWith("FFTSession_"), entry.label);
		}
		expect(state && session);
		expectEquals(obj["defaults"].call<int>(), 2560);
		expectEquals(obj["setup"].call<int>(1), 96);
		expectEquals(obj["indexed"].call<int>(2), 160);
		expectEquals(obj["named"].call<int>(), 1536);
		expect(obj["direct"].call<double>(0.25) == 0.25);
		expect(obj["forward"].call<double>(0.75) == 0.75);
		expect(obj["untouched"].call<double>() == 1.0);
		expectEquals(obj["defaults"].call<int>(), 2560);
	}
}

/** Setup: A 64-sample FFT with either a metadata-aware gain or an identity child.
 *  Scenario: Render across hop and host block boundaries, then reset and repeat.
 *  Expected: Exact latency, correct spectral dimensions and one metadata callback per gain frame.
 */
void SnexFFTTest::testSnexFFTProcessing()
{
	if (!shouldRunTest("snex-fft-processing"))
		return;

	auto registerWrap = [](jit::Compiler& compiler)
	{
		Types::LibraryBuilderBase::List libraries;
		libraries.add(new Types::WrapLibraryBuilder(compiler, 2));
		Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);
	};

	for (auto reserved : { "FFTState", "FFTSession" })
	{
		jit::GlobalScope scope;
		jit::Compiler compiler(scope);
		registerWrap(compiler);
		juce::String code = "#include <wrap>\nstruct ";
		code << reserved << " { int x = 0; }; struct Child { int y = 0; }; wrap::fft<Child> node;";
		auto rejected = compiler.compileJitObject(code);
		auto error = compiler.getCompileResult().getErrorMessage();
		expect(!rejected && error.contains("FFT bridge type name already in use"), error);
	}

	for (auto callback : { "void setFFTInfo(FFTInfo& frame) {}", "void setFFTInfo(FFTInfo frame) {}",
	                       "int setFFTInfo(const FFTInfo& frame) { return 1; }", "void setFFTInfo() {}",
	                       "void setFFTInfo(const PrepareSpecs& frame) {}" })
	{
		jit::GlobalScope scope;
		jit::Compiler compiler(scope);
		registerWrap(compiler);
		juce::String code = "#include <wrap>\nstruct Child { ";
		code << callback << " }; wrap::fft<Child> node;";
		auto rejected = compiler.compileJitObject(code);
		auto error = compiler.getCompileResult().getErrorMessage();
		expect(!rejected && error.contains("Expected void setFFTInfo(const FFTInfo&)"),
		       juce::String(callback) + ": " + error);
	}

	for (bool withMetadata : { false, true })
	{
		jit::GlobalScope scope;
		jit::Compiler compiler(scope);
		registerWrap(compiler);
		juce::String code = R"(
			#include <wrap>
			struct Spectral
			{
				int calls = 0;
				int dimensions = 0;
				void prepare(PrepareSpecs ps) { dimensions = ps.blockSize * ps.numChannels; }
				void reset() { calls = 0; }
		)";
		if (!withMetadata)
			code << "void process(ProcessDataDyn& data) { calls++; }";
		else
			code << R"(
				FFTInfo info;
				int pending = 0;
				void setFFTInfo(const FFTInfo& frame) { info = frame; pending++; }
				void process(ProcessDataDyn& data)
				{
					if (pending == 1 && info.frameIndex == calls && info.numBins == data.getNumSamples()
					    && info.fftSize == 64 && info.hopSize == 32 && info.sampleRate == 48000.0)
						calls++;
					pending = 0;
					auto mag = data[0];
					for (auto& s : mag) s *= 0.5f;
				}
			)";
		code << R"(
			};
			wrap::fft<Spectral> node;
			int init(PrepareSpecs& ps)
			{
				node.setFFTSize(1.0);
				node.setOverlap(0.5);
				node.prepare(ps);
				return node.getLatency() + node.getWrappedObject().dimensions;
			}
			int clear() { node.reset(); return node.getWrappedObject().calls; }
			int render(ProcessData<1>& data)
			{
				node.process(data);
				return node.getWrappedObject().calls;
			}
			int dynamicRender(ProcessDataDyn& data)
			{
				node.process(data);
				return node.getWrappedObject().calls;
			}
		)";
		auto obj = compiler.compileJitObject(code);
		auto error = compiler.getCompileResult().getErrorMessage();
		expect((bool)obj, error);
		if (!obj)
			return;
		Types::PrepareSpecs ps { 48000.0, 257, 1 };
		expectEquals(obj["init"].call<int>(&ps), 130);
		for (int repeat = 0; repeat < 2; ++repeat)
		{
			expectEquals(obj["clear"].call<int>(), 0);
			int pos = 0;
			float maxError = 0.0f;
			auto signal = [](int i) { return std::sin(0.135f * (float)i); };
			for (int n : { 32, 1, 17, 257, 13 })
			{
				std::array<float, 257> samples;
				for (int i = 0; i < n; ++i)
					samples[i] = signal(pos + i);
				float* ptr = samples.data();
				Types::ProcessData<1> fixed(&ptr, n);
				Types::ProcessDataDyn dynamic(&ptr, n, 1);
				auto count = repeat == 0 ? obj["render"].call<int>(&fixed) : obj["dynamicRender"].call<int>(&dynamic);
				expectEquals(count, (pos + n) / 32);
				for (int i = 0; i < n; ++i)
				{
					float expected = pos + i < 64 ? 0.0f : signal(pos + i - 64) * (withMetadata ? 0.5f : 1.0f);
					maxError = juce::jmax(maxError, std::abs(samples[i] - expected));
				}
				pos += n;
			}
			expect(maxError < 1.0e-5f, "FFT reconstruction error: " + juce::String(maxError));
		}
	}
}

namespace fft_integration
{
using namespace Types;
using namespace scriptnode;

// Compile the same processor and wrapper aliases as native C++ and as SNEX. Keep the macro local.
#define SNEX_FFT_FIXTURE(...) __VA_ARGS__ static constexpr const char* source = #__VA_ARGS__;
SNEX_FFT_FIXTURE(
	struct Spectral
	{
		SNEX_NODE(Spectral);
		int prepares = 0;
		int resets = 0;
		int bins = 0;
		int frames = 0;
		int current = -1;
		void prepare(PrepareSpecs ps)
		{
			if (ps.numChannels == 4 && ps.sampleRate == 44100.0) prepares++;
			bins = ps.blockSize;
		}
		void reset() { resets++; frames = 0; }
		void setFFTInfo(const FFTInfo& info) { current = info.frameIndex; }
		void process(ProcessDataDyn& data)
		{
			if (current == frames && data.getNumSamples() == bins && data.getNumChannels() == 4) frames++;
			auto left = data[0];
			auto right = data[2];
			for (auto& s : left) s *= 0.25f;
			for (auto& s : right) s *= 0.75f;
		}
		template <int P> void setParameter(double value) {}
	};
	using FFT = wrap::fft<Spectral>;
	using Chain = wrap::fix<2, FFT>;
)
#undef SNEX_FFT_FIXTURE
}

/** Setup: A stereo fixed-channel wrapper around an FFT with a stateful spectral child.
 *  Scenario: Edit the live plan between irregular blocks, including duplicate and invalid settings.
 *  Expected: The SNEX and native chains agree on both channels, latency and child lifecycle.
 */
void SnexFFTTest::testSnexFFTIntegration()
{
	if (!shouldRunTest("snex-fft-integration"))
		return;

	jit::GlobalScope scope;
	jit::Compiler compiler(scope);
	Types::LibraryBuilderBase::List libraries;
	libraries.add(new Types::WrapLibraryBuilder(compiler, 2));
	Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);
	juce::String code = "#include <wrap>\n";
	code << fft_integration::source << R"(
		Chain node;
		int validate(PrepareSpecs& ps, int step)
		{
			auto& fft = node.getObject();
			if (step == 0)
			{
				fft.setFFTSize(-1.0);
				fft.setDataFormat(0.5);
				fft.setWindowType(999.0);
			}
			if (step == 1) fft.setFFTSize(1.0);
			if (step == 2) fft.setWindowType(3.0);
			node.prepare(ps);
			return node.getWrappedObject().prepares;
		}
		int init(PrepareSpecs& ps)
		{
			node.getObject().setDataFormat(3.0);
			node.getObject().setParameter<FFT::Parameters::FFTSize>(FFT::FFTSize::S64);
			node.prepare(ps);
			node.reset();
			return node.getWrappedObject().bins;
		}
		int edit(int step)
		{
			auto& fft = node.getObject();
			if (step == 1) fft.setFFTSize(1.0);
			if (step == 2) fft.setParameter<FFT::Parameters::FFTSize>(FFT::FFTSize::S128);
			if (step == 3) fft.setOverlap(0.0);
			if (step == 4) fft.setWindowType(0.0);
			if (step == 5) fft.setDataFormat(0.0);
			return fft.getLatency();
		}
		int prepares() { return node.getWrappedObject().prepares; }
		int resets() { return node.getWrappedObject().resets; }
		int bins() { return node.getWrappedObject().bins; }
		int render(ProcessData<2>& data)
		{
			node.process(data);
			return node.getWrappedObject().frames;
		}
	)";
	auto obj = compiler.compileJitObject(code);
	expect((bool)obj, compiler.getCompileResult().getErrorMessage());
	if (!obj)
		return;

	using FFT = fft_integration::FFT;
	fft_integration::Chain native;
	auto& fft = native.getObject();
	Types::PolyHandler mono(false);
	Types::PrepareSpecs ps { 44100.0, 257, 2, &mono };
	/** Setup: The generated FFT has no valid plan yet.
	 *  Scenario: Reject three settings, repeat prepare and correct each independently.
	 *  Expected: Only outstanding errors are reported and no stale child prepare is emitted.
	 */
	for (int step : { 0, -1, 1, 2 })
	{
		Types::PolyHandler::ScopedPrepareError errors(&mono);
		expectEquals(obj["validate"].call<int>(&ps, step), 0);
		expectEquals(errors.getErrors().getNumErrors(), 3 - jmax(0, step));
		for (int i = 0; i < errors.getErrors().getNumStored(); ++i)
			expect(errors.getErrors()[i].error == scriptnode::Error::IllegalBlockSize);
	}
	fft.setParameter<FFT::Parameters::FFTSize>(FFT::FFTSize::S64);
	native.prepare(ps);
	native.reset();
	expectEquals(obj["init"].call<int>(&ps), 33);

	// Hold the bridge's writer, not the native reference's lock. Resolve the real SNEX
	// member offsets because the two representations deliberately have different layouts.
	auto& nh = compiler.getNamespaceHandler();
	auto chain = nh.getAliasType(NamespacedIdentifier("Chain")).getTypedIfComplexType<jit::StructType>();
	auto wrapper = nh.getAliasType(NamespacedIdentifier("FFT")).getTypedIfComplexType<jit::StructType>();
	auto storage = obj.getVariablePtr<char>("node");
	expect(chain && wrapper && storage);
	if (chain && wrapper && storage)
	{
		auto address = storage + chain->getMemberOffset("obj") + wrapper->getMemberOffset("engine");
		auto engine = reinterpret_cast<jit::fft_binding::State*>(address);
		float samples[] = { 0.25f, -0.5f };
		float* channels[] = { samples, samples + 1 };
		Types::ProcessData<2> data(channels, 1);
		auto render = obj["render"];
		int frames = -1;
		{
			hise::SimpleReadWriteLock::ScopedMultiWriteLock lock(engine->callbacks);
			std::thread audio([&] { frames = render.call<int>(&data); });
			audio.join();
		}
		expectEquals(frames, 0);
		expectEquals(samples[0], 0.25f);
		expectEquals(samples[1], -0.5f);
	}

	int offset = 0;
	for (int step = 0; step <= 5; ++step)
	{
		if (step == 1) fft.setFFTSize(1.0);
		if (step == 2) fft.setParameter<FFT::Parameters::FFTSize>(FFT::FFTSize::S128);
		if (step == 3) fft.setOverlap(0.0); // Hann needs overlap. Keep the last working plan.
		if (step == 4) fft.setWindowType(0.0);
		if (step == 5) fft.setDataFormat(0.0);
		expectEquals(obj["edit"].call<int>(step), fft.getLatency());
		const int builds[] = { 1, 1, 2, 2, 3, 4 };
		expectEquals(obj["prepares"].call<int>(), builds[step]);
		expectEquals(obj["resets"].call<int>(), builds[step]);
		expectEquals(obj["bins"].call<int>(), fft.getLatency() / 2 + 1);
		for (int n : { 1, 63, 257 })
		{
			juce::AudioBuffer<float> actual(2, n), reference(2, n);
			for (int c = 0; c < 2; ++c)
				for (int i = 0; i < n; ++i)
					actual.setSample(c, i, std::sin((float)(i + offset) * (c == 0 ? 0.135f : 0.227f)));
			reference.makeCopyOf(actual);
			Types::ProcessData<2> a(actual.getArrayOfWritePointers(), n), b(reference.getArrayOfWritePointers(), n);
			native.process(b);
			expectEquals(obj["render"].call<int>(&a), native.getWrappedObject().frames);
			for (int c = 0; c < 2; ++c)
			{
				actual.addFrom(c, 0, reference, c, 0, n, -1.0f);
				expect(actual.getMagnitude(c, 0, n) < 1.0e-5f, "Stereo mismatch at step " + juce::String(step));
			}
			offset += n;
		}
	}
}

/** Setup: A destructive analyser and a phase-continuous oscillator in one SNEX module.
 *  Scenario: Split blocks at hop boundaries, then change the synthesis hop to 8.5 samples.
 *  Expected: Exact dry analysis, zero latency, demand-driven synthesis and independent child parameters.
 */
void SnexFFTTest::testSnexFFTModes()
{
	if (!shouldRunTest("snex-fft-modes"))
		return;

	jit::GlobalScope scope;
	jit::Compiler compiler(scope);
	Types::LibraryBuilderBase::List libraries;
	libraries.add(new Types::WrapLibraryBuilder(compiler, 2));
	Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);
	auto obj = compiler.compileJitObject(R"(
		#include <wrap>
		struct Meter
		{
			float scale = 0.0f;
			float level = 0.0f;
			int count = 0;
			template <int P> void setParameter(double v) { if (P == 0) scale = (float)v; }
			void process(ProcessDataDyn& data)
			{
				auto mag = data[0];
				level = mag[0] * scale;
				for (auto& s : mag) s = 0.0f;
				count++;
			}
		};
		struct Oscillator
		{
			FFTInfo info;
			float level = 0.0f;
			int count = 0;
			template <int P> void setParameter(double v) { if (P == 0) level = (float)v; }
			void setFFTInfo(const FFTInfo& frame) { info = frame; }
			void reset() { count = 0; }
			void process(ProcessDataDyn& data)
			{
				auto mag = data[0];
				auto phase = data[1];
				if (info.frameIndex == count && info.inputDelta == 0.0 && mag[3] == 0.0f) count++;
				mag[3] = level;
				phase[3] = (float)(6.0 * Math.PI * info.outputPosition / 64.0);
			}
		};
		using Analysis = wrap::fft_analyser<Meter>;
		using Synth = wrap::fft_synthesiser<Oscillator>;
		Analysis meter;
		Synth osc;
		int init(PrepareSpecs& ps)
		{
			meter.setParameter<Analysis::Parameters::FFTSize>(Analysis::FFTSize::S64);
			meter.setOverlap(0.0);
			meter.setWindowType(Analysis::WindowType::PeriodicHann);
			meter.setParameter<4>(2.0);
			meter.prepare(ps);
			osc.setParameter<Synth::Parameters::FFTSize>(Synth::FFTSize::S64);
			osc.setParameter<Synth::Parameters::OutputHopSize>(1.0);
			osc.setParameter<5>(0.75);
			osc.prepare(ps);
			osc.reset();
			return meter.getLatency() + osc.getLatency();
		}
		int analyse(ProcessData<1>& data) { meter.process(data); return meter.getWrappedObject().count; }
		float level() { return meter.getWrappedObject().level; }
		int generate(ProcessDataDyn& data) { osc.process(data); return osc.getWrappedObject().count; }
		int change(double factor)
		{
			osc.setParameter<Synth::Parameters::OutputHopSize>(factor);
			return osc.getHopSize();
		}
		int restart()
		{
			osc.setOutputHopSize(1.0);
			osc.reset();
			return osc.getWrappedObject().count;
		}
	)");
	expect((bool)obj, compiler.getCompileResult().getErrorMessage());
	if (!obj)
		return;

	std::array<float, 257> samples;
	float* ptr = samples.data();
	samples.fill(1.0f);
	Types::ProcessDataDyn unprepared(&ptr, 257, 1);
	expectEquals(obj["generate"].call<int>(&unprepared), 0);
	expect(std::all_of(samples.begin(), samples.end(), [](float x) { return x == 0.0f; }));
	Types::PrepareSpecs ps { 48000.0, 257, 1 };
	expectEquals(obj["init"].call<int>(&ps), 0);

	// A missed render lock must silence the generator without consuming its priming frames.
	auto type = compiler.getNamespaceHandler().getAliasType(NamespacedIdentifier("Synth"));
	auto wrapper = type.getTypedIfComplexType<jit::StructType>();
	auto storage = obj.getVariablePtr<char>("osc");
	expect(wrapper && storage);
	if (wrapper && storage)
	{
		auto engine = reinterpret_cast<jit::fft_binding::State*>(storage + wrapper->getMemberOffset("engine"));
		auto generate = obj["generate"];
		samples.fill(-1.0f);
		int frames = -1;
		{
			hise::SimpleReadWriteLock::ScopedMultiWriteLock lock(engine->callbacks);
			std::thread audio([&] { frames = generate.call<int>(&unprepared); });
			audio.join();
		}
		expectEquals(frames, 0);
		expect(std::all_of(samples.begin(), samples.end(), [](float x) { return x == 0.0f; }));
	}

	int total = 0;
	for (int n : { 1, 63, 257 })
	{
		samples.fill(0.375f);
		Types::ProcessData<1> data(&ptr, n);
		total += n;
		expectEquals(obj["analyse"].call<int>(&data), total / 64);
		expect(std::all_of(samples.begin(), samples.end(), [](float x) { return x == 0.375f; }));
		if (total >= 64)
			expectWithinAbsoluteError(obj["level"].call<float>(), 0.75f, 1.0e-5f);
	}

	/** Setup: A 64-point periodic Hann analyser with no overlap and a meter gain of two.
	 *  Scenario: Finish the partial frame, then sweep a unit impulse across every window position.
	 *  Expected: The DC response follows sin^2(pi*i/N), including a nonzero last sample.
	 */
	using Window = hise::FFTHelpers::WindowType;
	static_assert(Window::Hann == 3 && Window::FlatTop == 6 && Window::PeriodicHann == 7);
	samples.fill(0.0f);
	Types::ProcessData<1> padding(&ptr, 64 - total % 64);
	obj["analyse"].call<int>(&padding);
	for (int i = 0; i < 64; ++i)
	{
		samples.fill(0.0f);
		samples[i] = 1.0f;
		Types::ProcessData<1> impulse(&ptr, 64);
		obj["analyse"].call<int>(&impulse);
		const auto sine = std::sin(juce::MathConstants<double>::pi * i / 64.0);
		const float expected = (float)(sine * sine);
		expectWithinAbsoluteError(obj["level"].call<float>(), expected / 16.0f, 1.0e-6f);
		hise::FFTHelpers::applyWindow(Window::PeriodicHann, ptr, 64, true);
		expectWithinAbsoluteError(samples[i], 2.0f * expected, 1.0e-6f);
	}

	for (int run = 0; run < 2; ++run)
	{
		if (run != 0)
			expectEquals(obj["restart"].call<int>(), 0);
		total = 0;
		for (int n : { 16, 1, 15, 9, 8, 1, 257 })
		{
			if (total == 32)
				expectEquals(obj["change"].call<int>(0.53125), 16);
			samples.fill(-1.0f);
			Types::ProcessDataDyn data(&ptr, n, 1);
			const int frames = obj["generate"].call<int>(&data);
			int expected = 3; // Windows starting at -48, -32 and -16.
			for (double origin = 0; std::round(origin) < total + n; origin += origin < 32 ? 16.0 : 8.5)
				++expected;
			expectEquals(frames, expected);
			for (int i = 0; i < n; ++i)
			{
				auto angle = 6.0 * juce::MathConstants<double>::pi * (total + i) / 64.0;
				expectWithinAbsoluteError(samples[i], (float)(0.75 * std::cos(angle)), 1.0e-5f);
			}
			total += n;
		}
	}
}

// Only SNEX needs the <wrap> preamble. Native examples use the enclosing module's declarations.
namespace fft_examples
{
using namespace Types;
using namespace scriptnode;

// Give each example instance lifetime: namespace globals would outlive JUCE's FFT leak detector.
struct Gain
{
#include "fft_examples/SpectralGain.h"
};
struct Meter
{
#include "fft_examples/BinMeter.h"
};
struct Oscillator
{
#include "fft_examples/BinOscillator.h"
};
struct Loop
{
#include "fft_examples/LoopPlayer.h"
};
}

/** Setup: Compile the same mono examples in separate C++ fixtures and as standalone SNEX units.
 *  Scenario: Render irregular blocks spanning FFT boundaries and a seek across a loop seam.
 *  Expected: Delayed half gain, dry analysis with calibrated level, continuous cosine or exact RAM playback.
 */
void SnexFFTTest::testSnexFFTExamples()
{
	auto folder = jit::JitFileTestCase::getTestFileDirectory().getChildFile("../../../hi_snex/unit_test/fft_examples");
	auto run = [&](juce::String name, auto makeExample)
	{
		if (!shouldRunTest("snex-fft-example-" + name))
			return;

		auto file = folder.getChildFile(name + ".h");
		auto source = file.loadFileAsString();
		expect(source.isNotEmpty(), file.getFullPathName());
		if (source.isEmpty())
			return;

		std::array<float, 512> samples;
		for (int i = 0; i < (int)samples.size(); ++i)
			samples[i] = (float)i / 512.0f - 0.5f;
		float* channel = samples.data();
		ExternalData data;
		data.dataType = ExternalData::DataType::AudioFile;
		data.data = &channel;
		data.numSamples = (int)samples.size();
		data.numChannels = 1;
		data.sampleRate = 48000.0;

		jit::GlobalScope scope;
		jit::Compiler compiler(scope);
		Types::LibraryBuilderBase::List libraries;
		libraries.add(new Types::WrapLibraryBuilder(compiler, 1));
		Types::SnexObjectDatabase::registerObjects(compiler, 1, libraries);
		auto obj = compiler.compileJitObject("#include <wrap>\n" + source);
		expect((bool)obj, compiler.getCompileResult().getErrorMessage());
		if (!obj)
			return;

		Types::PrepareSpecs specs { 48000.0, 257, 1 };
#if HISE_INCLUDE_SNOB
		snex::snob::Runtime runtime;
		snex::snob::Runtime::BoundFunction render, readLevel;
		// SNOB export requires audited MIR even when the comparison backend is the interpreter.
		{
			jit::GlobalScope exportScope;
			jit::Compiler exporter(exportScope);
			exporter.setUseInterpreter(false);
			Types::LibraryBuilderBase::List wrap;
			wrap.add(new Types::WrapLibraryBuilder(exporter, 1));
			Types::SnexObjectDatabase::registerObjects(exporter, 1, wrap);
			auto text = "#include <wrap>\n" + source;
			auto exported = exporter.compileJitObject(text);
			juce::MemoryBlock bytes;
			auto result = exporter.getCompileResult();
			if (result.wasOk())
				result = snex::snob::Exporter::write(exporter, exported, text, {}, { "wrap" }, 1, bytes);
			if (result.wasOk())
				result = runtime.load(bytes, 1);
			expect(result.wasOk(), result.getErrorMessage());
			if (result.failed())
				return;
			auto prepare = runtime.findFunction("prepare");
			render = runtime.findFunction("process");
			expect(prepare && render);
			if (!prepare || !render)
				return;
			prepare.call<void>(&specs);
			if (name == "BinMeter")
			{
				readLevel = runtime.findFunction("getLevel");
				expect(readLevel != nullptr);
			}
			if (name == "LoopPlayer")
			{
				auto load = runtime.findFunction("setExternalData");
				auto seek = runtime.findFunction("seek");
				expect(load && seek);
				if (!load || !seek)
					return;
				load.call<void, const ExternalData*, int>(&data, 0);
				seek.call<void>(0.75);
			}
		}
#endif
		auto example = makeExample();
		using Example = decltype(example);
		obj["prepare"].callVoid(&specs);
		example.prepare(specs);
		if constexpr (std::is_same_v<Example, fft_examples::Loop>)
		{
			obj["setExternalData"].callVoid(&data, 0);
			obj["seek"].callVoid(0.75);
			example.setExternalData(data, 0);
			example.seek(0.75);
		}

		auto tone = [](int i) { return (float)std::cos(juce::MathConstants<double>::twoPi * i / 32.0); };
		int offset = 0;
		for (int n : { 1, 127, 127, 1, 257, 193 })
		{
			std::array<float, 257> audio {};
			float* ptr = audio.data();
			for (int i = 0; i < n; ++i)
				audio[i] = name == "SpectralGain" ? samples[(offset + i) % 512] : 0.375f * tone(offset + i);
#if HISE_INCLUDE_SNOB
			auto loaded = audio;
			float* loadedPtr = loaded.data();
			Types::ProcessDataDyn loadedBlock(&loadedPtr, n, 1);
			render.call<void>(&loadedBlock);
#endif
			auto native = audio;
			float* nativePtr = native.data();
			Types::ProcessDataDyn nativeBlock(&nativePtr, n, 1);
			Types::ProcessDataDyn block(&ptr, n, 1);
			obj["process"].callVoid(&block);
			example.process(nativeBlock);
			for (int i = 0; i < n; ++i)
			{
				const int t = offset + i;
				float expected = 0.375f * tone(t);
				if (name == "SpectralGain") expected = t < 256 ? 0.0f : 0.5f * samples[(t - 256) % 512];
				if (name == "BinOscillator") expected = 0.5f * tone(t);
				if (name == "LoopPlayer") expected = samples[(384 + t) % 512];
				expectWithinAbsoluteError(audio[i], expected, 1.0e-5f);
				expectWithinAbsoluteError(native[i], expected, 1.0e-5f);
#if HISE_INCLUDE_SNOB
				expectWithinAbsoluteError(loaded[i], expected, 1.0e-5f);
#endif
			}
			offset += n;
			if constexpr (std::is_same_v<Example, fft_examples::Meter>)
			{
				const float expected = offset < 256 ? 0.0f : 0.375f;
				expectWithinAbsoluteError(obj["getLevel"].call<float>(), expected, 1.0e-5f);
				expectWithinAbsoluteError(example.getLevel(), expected, 1.0e-5f);
#if HISE_INCLUDE_SNOB
				if (readLevel)
					expectWithinAbsoluteError(readLevel.call<float>(), expected, 1.0e-5f);
#endif
			}
		}
	};
	run("SpectralGain", [] { return fft_examples::Gain(); });
	run("BinMeter", [] { return fft_examples::Meter(); });
	run("BinOscillator", [] { return fft_examples::Oscillator(); });
	run("LoopPlayer", [] { return fft_examples::Loop(); });
}

/** Setup: Export two players embedded after ordinary members, then dispose of the compiler.
 *  Scenario: Prepare independent plans, attempt an incompatible reload and then replace with a fresh instance.
 *  Expected: Preserved child data, distinct engines, rollback on failure and clean state on success.
 */
void SnexFFTTest::testSnobFFTLifetime()
{
#if HISE_INCLUDE_SNOB
	if (!shouldRunTest("snex-fft-snob-lifetime"))
		return;

	juce::MemoryBlock bytes;
	{
		jit::GlobalScope scope;
		jit::Compiler compiler(scope);
		compiler.setUseInterpreter(false);
		Types::LibraryBuilderBase::List libraries;
		libraries.add(new Types::WrapLibraryBuilder(compiler, 1));
		Types::SnexObjectDatabase::registerObjects(compiler, 1, libraries);
		juce::String source = R"(
			#include <wrap>
			struct Child { int tag = 7; void process(ProcessDataDyn& data) {} };
			using Player = wrap::fft_player<Child>;
			struct Pair { int tag = 9; Player a; Player b; };
			Pair pair;
			void init(PrepareSpecs& specs)
			{
				pair.a.setFFTSize(Player::FFTSize::S64);
				pair.b.setFFTSize(Player::FFTSize::S128);
				pair.a.prepare(specs);
				pair.b.prepare(specs);
			}
			int check()
			{
				return pair.tag + pair.a.getWrappedObject().tag + pair.b.getWrappedObject().tag
				     + pair.a.getFFTSize() + 2 * pair.b.getFFTSize();
			}
		)";
		auto obj = compiler.compileJitObject(source);
		auto result = compiler.getCompileResult();
		if (result.wasOk())
			result = snex::snob::Exporter::write(compiler, obj, source, {}, { "wrap" }, 1, bytes);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
	}

	snex::snob::Runtime runtime;
	auto result = runtime.load(bytes, 1);
	expect(result.wasOk(), result.getErrorMessage());
	if (result.failed())
		return;
	auto init = runtime.findFunction("init");
	auto check = runtime.findFunction("check");
	expect(init && check);
	if (!init || !check)
		return;
	const int initial = check.call<int>();
	Types::PrepareSpecs specs { 48000.0, 64, 1 };
	init.call<void>(&specs);
	constexpr int prepared = 9 + 7 + 7 + 64 + 2 * 128;
	expect(initial != prepared);
	expectEquals(check.call<int>(), prepared);

	// A sibling constructs its own FFT players after the original compiler is gone.
	snex::snob::Runtime sibling;
	result = runtime.instantiate(sibling);
	expect(result.wasOk(), result.getErrorMessage());
	if (result.failed())
		return;
	auto other = sibling.findFunction("check");
	expect(other && other.function == check.function && other.object != check.object);
	if (!other)
		return;
	expectEquals(other.call<int>(), initial);
	sibling.findFunction("init").call<void>(&specs);
	expectEquals(other.call<int>(), prepared);

	snex::snob::Artifact::Metadata metadata;
	juce::MemoryBlock payload, bad;
	expect(snex::snob::Artifact::read(bytes, metadata, payload).wasOk());
	// Force rejection after constructing the replacement FFT objects against the local layout.
	for (auto& f : metadata.functions)
		if (f.id == "check")
			f.abiSignature = "double()";
	expect(snex::snob::Artifact::write(metadata, payload, bad).wasOk());
	result = runtime.load(bad, 1);
	expect(result.getErrorMessage().contains("changed SNOB function: check"), result.getErrorMessage());
	if (result.wasOk())
		return;
	expectEquals(check.call<int>(), prepared);
	result = runtime.load(bytes, 1);
	expect(result.wasOk(), result.getErrorMessage());
	expectEquals(other.call<int>(), prepared);
	if (auto fresh = runtime.findFunction("check"))
		expectEquals(fresh.call<int>(), initial);
	else
		expect(false);
#endif
}

/** Setup: SNEX and native stereo FFT players reading the same RAM provider.
 *  Scenario: Seek through contention, loop, change hops and scrub. Then replace the file with an XYZ map.
 *  Expected: Matching audio, cursor, child resets and actual frame displacements; MIDI selects the correct zone.
 */
void SnexFFTTest::testSnexFFTPlayer()
{
	if (!shouldRunTest("snex-fft-player"))
		return;

	using Buffer = hise::MultiChannelAudioBuffer;
	Buffer source, map;
	juce::AudioBuffer<float> audio(2, 256);
	for (int i = 0; i < 256; ++i)
	{
		audio.setSample(0, i, 0.125f + (float)i / 512.0f);
		audio.setSample(1, i, -0.5f + (float)i / 1024.0f);
	}
	source.loadBuffer(audio, 48000.0, { 32, 96 });
	jit::GlobalScope scope;
	jit::Compiler compiler(scope);
	Types::LibraryBuilderBase::List libraries;
	libraries.add(new Types::WrapLibraryBuilder(compiler, 2));
	Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);
	auto obj = compiler.compileJitObject(R"(
		#include <wrap>
		struct Spectral
		{
			SNEX_NODE(Spectral);
			FFTInfo info;
			int resets = 0;
			double value = 0.0;
			void reset() { resets++; }
			void setFFTInfo(const FFTInfo& frame) { info = frame; }
			void process(ProcessDataDyn& data) {}
			template <int P> void setParameter(double v) { if (P == 0) value = v; }
		};
		using Player = wrap::fft_player<Spectral>;
		Player node;
		double init(PrepareSpecs& ps)
		{
			node.setFFTSize(Player::FFTSize::S64);
			node.setParameter<9>(0.625);
			node.prepare(ps);
			node.reset();
			return node.getWrappedObject().value;
		}
		int load(const ExternalData& d) { node.setExternalData(d, 0); return node.getCurrentSample().isEmpty(); }
		int note(HiseEvent& e) { node.handleHiseEvent(e); return node.getCurrentSample().isEmpty(); }
		int group(int rr)
		{
			auto& sample = node.getCurrentSample();
			sample.roundRobin = rr;
			return node.getCurrentSample().roundRobin;
		}
		double rate() { return node.getCurrentSample().sampleRate; }
		double pitch() { return node.getCurrentSample().getPitchFactor(); }
		int length() { return node.getCurrentSample().data[0].size(); }
		int loopEnd() { return node.getCurrentSample().loopRange[1]; }
		double position() { return node.getPosition(); }
		double seek(double p) { node.setParameter<Player::Parameters::Position>(p); return node.getPosition(); }
		int change(int step)
		{
			if (step == 1) node.setParameter<Player::Parameters::LoopEnabled>(1.0);
			if (step == 2) node.setParameter<Player::Parameters::InputHopSize>(0.0);
			if (step == 3) node.setParameter<Player::Parameters::OutputHopSize>(0.53125);
			if (step == 4) node.setInputHopSize(-0.75);
			if (step == 5) node.setParameter<Player::Parameters::PositionMode>(Player::PositionMode::Manual);
			if (step == 6) node.setPosition(0.25);
			if (step == 7) node.setPositionMode(Player::PositionMode::Playback);
			return node.getLatency();
		}
		int render(ProcessData<2>& data) { node.process(data); return node.getWrappedObject().resets; }
		int dynamicRender(ProcessDataDyn& data) { node.process(data); return node.getWrappedObject().resets; }
		double inputPosition() { return node.getWrappedObject().info.inputPosition; }
		double outputDelta() { return node.getWrappedObject().info.outputDelta; }
	)");
	expect((bool)obj, compiler.getCompileResult().getErrorMessage());
	if (!obj)
		return;

	struct Probe
	{
		Types::FFTInfo info;
		int resets = 0;
		void reset() { ++resets; }
		void setFFTInfo(const Types::FFTInfo& frame) { info = frame; }
		void process(Types::ProcessDataDyn&) {}
	};
	using Player = scriptnode::wrap::fft_player<FFTTestNode<Probe>>;
	Player native;
	Types::PrepareSpecs ps { 48000.0, 97, 2 };
	native.setFFTSize(Player::FFTSize::S64);
	native.prepare(ps);
	native.reset();
	expectEquals(obj["init"].call<double>(&ps), 0.625);
	auto load = [&](ExternalData d)
	{
		hise::SimpleReadWriteLock::ScopedWriteLock lock(d.obj->getDataLock());
		native.setExternalData(d, 0);
		expectEquals(obj["load"].call<int>(&d), (int)native.getCurrentSample().isEmpty());
	};
	auto check = [&](int n, bool dynamic)
	{
		juce::AudioBuffer<float> actual(2, n), reference(2, n);
		for (int c = 0; c < 2; ++c)
			juce::FloatVectorOperations::fill(actual.getWritePointer(c), -9.0f, n);
		Types::ProcessData<2> a(actual.getArrayOfWritePointers(), n), b(reference.getArrayOfWritePointers(), n);
		Types::ProcessDataDyn d(actual.getArrayOfWritePointers(), n, 2);
		native.process(b);
		auto resets = dynamic ? obj["dynamicRender"].call<int>(&d) : obj["render"].call<int>(&a);
		auto& probe = native.getWrappedObject();
		expectEquals(resets, probe.resets);
		expectEquals(obj["position"].call<double>(), native.getPosition());
		expectEquals(obj["inputPosition"].call<double>(), probe.info.inputPosition);
		expectEquals(obj["outputDelta"].call<double>(), probe.info.outputDelta);
		for (int c = 0; c < 2; ++c)
		{
			actual.addFrom(c, 0, reference, c, 0, n, -1.0f);
			expect(actual.getMagnitude(c, 0, n) < 1.0e-5f);
		}
	};
	check(1, false);
	load(ExternalData(&source, 0));
	expectEquals(obj["length"].call<int>(), 256);
	expectEquals(obj["loopEnd"].call<int>(), 96);
	expectEquals(obj["rate"].call<double>(), 48000.0);
	check(17, true);
	native.setPosition(0.25);
	expectEquals(obj["seek"].call<double>(0.25), 0.25);
	{
		hise::SimpleReadWriteLock::ScopedWriteLock lock(source.getDataLock());
		float samples[] = { 1.0f, -1.0f };
		float* channels[] = { samples, samples + 1 };
		Types::ProcessData<2> data(channels, 1);
		auto render = obj["render"];
		std::thread thread([&] { render.call<int>(&data); });
		thread.join();
		expect(samples[0] == 0.0f && samples[1] == 0.0f);
		expectEquals(obj["position"].call<double>(), 0.25);
	}
	check(13, false);
	for (int step = 1; step <= 7; ++step)
	{
		if (step == 1) native.setLoopEnabled(1.0);
		if (step == 2) native.setInputHopSize(0.0);
		if (step == 3) native.setOutputHopSize(0.53125);
		if (step == 4) native.setInputHopSize(-0.75);
		if (step == 5) native.setParameter<Player::Parameters::PositionMode>(Player::PositionMode::Manual);
		if (step == 6) native.setPosition(0.25);
		if (step == 7) native.setPositionMode(Player::PositionMode::Playback);
		expectEquals(obj["change"].call<int>(step), 0);
		check(97, step % 2 == 0);
	}

	// Replace a playing file. Only a transposed, velocity-matched note in group 2 can select this zone.
	Buffer::XYZItem zone;
	zone.keyRange = { 72, 73 };
	zone.veloRange = { 64, 128 };
	zone.rrGroup = 2;
	zone.root = 60;
	zone.data = new Buffer::SampleReference();
	zone.data->sampleRate = 44100.0;
	zone.data->loopRange = { 8, 120 };
	zone.data->buffer.makeCopyOf(audio);
	auto& zones = map.getXYZItems();
	zones.add(zone);
	ExternalData ed;
	ed.obj = &map;
	ed.dataType = ExternalData::DataType::AudioFile;
	ed.isXYZAudioData = 1;
	ed.data = zones.begin();
	ed.numSamples = zones.size();
	ed.numChannels = 2;
	ed.sampleRate = 48000.0;
	load(ed);
	check(17, true);
	using Event = hise::HiseEvent;
	auto note = [&](Event::Type type, int velocity, bool empty)
	{
		Event e(type, 60, velocity);
		e.setTransposeAmount(12);
		native.handleHiseEvent(e);
		expectEquals(obj["note"].call<int>(&e), (int)empty);
		expectEquals(obj["rate"].call<double>(), empty ? 0.0 : 44100.0);
		check(31, false);
	};
	note(Event::Type::NoteOn, 96, true);
	native.getCurrentSample().roundRobin = 2;
	expectEquals(obj["group"].call<int>(2), 2);
	note(Event::Type::NoteOn, 32, true);
	note(Event::Type::NoteOn, 96, false);
	expectEquals(obj["pitch"].call<double>(), 2.0);
	expectEquals(obj["loopEnd"].call<int>(), 120);
	note(Event::Type::NoteOff, 0, false);
	note(Event::Type::NoteOn, 96, false);
	note(Event::Type::NoteOn, 32, true);
}

/** Setup: Two unaligned planes with an odd number of bins and guard samples.
 *  Scenario: Compare hmath's default conversions to the explicitly selected scalar reference.
 *  Expected: Correct magnitudes, phase quadrants and zero handling, with no writes beyond the planes.
 */
void SnexFFTTest::testVectorBackends()
{
	if (!shouldRunTest("vector-backends"))
		return;

	using Math = hise::VectorMath;
	using B = hise::VectorOpBackend;
	using Op = Math::Operation;
	static_assert(Math::resolveBackend<Op::ComplexToMagPhase, B::Scalar>() == B::Scalar);
	static_assert(Math::resolveBackend<Op::MagPhaseToComplex>() != B::Best);

	constexpr int n = 1025;
	juce::AudioBuffer<float> data(4, n + 2);
	juce::Random rng(321);
	for (int c = 0; c < 2; ++c)
	{
		auto* p = data.getWritePointer(c);
		p[0] = p[n + 1] = 123.0f;
		p[1] = 0.0f;
		for (int i = 2; i <= n; ++i)
			p[i] = rng.nextFloat() * 2.0f - 1.0f;
		data.copyFrom(c + 2, 0, p, n + 2);
	}

	auto* x = data.getWritePointer(0, 1);
	auto* y = data.getWritePointer(1, 1);
	block a(data.getWritePointer(2, 1), n), b(data.getWritePointer(3, 1), n);
	Math::complexToMagPhase<B::Scalar>(x, y, n);
	hmath::vcomplex2magphase(a, b);
	expect(a[0] == 0.0f && b[0] == 0.0f);
	for (int i = 0; i < n; ++i)
	{
		expectWithinAbsoluteError<float>(a[i], x[i], 1.0e-6f);
		expectWithinAbsoluteError<float>(b[i], y[i], 1.0e-6f);
	}
	Math::magPhaseToComplex<B::Scalar>(x, y, n);
	hmath::vmagphase2complex(a, b);
	for (int i = 0; i < n; ++i)
	{
		expectWithinAbsoluteError<float>(a[i], x[i], 2.0e-6f);
		expectWithinAbsoluteError<float>(b[i], y[i], 2.0e-6f);
	}
	for (int c = 0; c < 4; ++c)
		expect(data.getSample(c, 0) == 123.0f && data.getSample(c, n + 1) == 123.0f);
}

/** Setup: Seeded split planes, axes, extreme finite magnitudes and unwrapped phase inputs.
 *  Scenario: Force each compiled candidate independently, including tails and vendor tile boundaries.
 *  Expected: Scalar parity modulo two pi for phase, untouched guards and no non-finite results.
 */
void SnexFFTTest::testConversionParity()
{
	if (!shouldRunTest("conversion-parity"))
		return;

	using Math = hise::VectorMath;
	using B = hise::VectorOpBackend;
	using Op = Math::Operation;
	auto check = [this](auto tag, const juce::String& name)
	{
		constexpr auto backend = decltype(tag)::value;
		juce::Random random(562);
		for (int n : { 0, 1, 3, 4, 7, 8, 15, 16, 17, 255, 256, 257, 1025, 8193 })
		{
			juce::AudioBuffer<float> data(4, n + 2);
			auto* x = data.getWritePointer(0, 1);
			auto* y = data.getWritePointer(1, 1);
			auto* a = data.getWritePointer(2, 1);
			auto* b = data.getWritePointer(3, 1);
			for (int c = 0; c < 4; ++c)
			{
				data.setSample(c, 0, 123.0f);
				data.setSample(c, n + 1, -123.0f);
			}

			if constexpr (Math::isAvailable<Op::ComplexToMagPhase, backend>())
			{
				for (int i = 0; i < n; ++i)
				{
					x[i] = random.nextFloat() * 8.0f - 4.0f;
					y[i] = random.nextFloat() * 8.0f - 4.0f;
					switch (i % 257)
					{
						case 0: x[i] = y[i] = 0.0f; break;
						case 1: x[i] = -1.0f; y[i] = -0.0f; break;
						case 2: x[i] = -1.0f; y[i] = 0.0f; break;
						case 3: x[i] = 0.0f; y[i] = -1.0f; break;
						case 4: x[i] = 0.0f; y[i] = 1.0f; break;
						case 32: x[i] = y[i] = 1.0e-30f; break;
						case 64: x[i] = y[i] = 1.0e30f; break;
					}
					a[i] = x[i];
					b[i] = y[i];
				}
				Math::complexToMagPhase<B::Scalar>(x, y, n);
				Math::complexToMagPhase<backend>(a, b, n);
				for (int i = 0; i < n; ++i)
				{
					const float error = std::remainder(b[i] - y[i], juce::MathConstants<float>::twoPi);
					if (!(std::abs(a[i] - x[i]) <= 1.0e-6f * x[i] && std::abs(error) <= 1.0e-6f
					      && (x[i] != 0.0f || b[i] == 0.0f)))
					{
						expect(false, name + " forward: size " + juce::String(n) + ", bin " + juce::String(i));
						break;
					}
				}
			}

			if constexpr (Math::isAvailable<Op::MagPhaseToComplex, backend>())
			{
				for (int i = 0; i < n; ++i)
				{
					x[i] = a[i] = random.nextFloat() * 4.0f;
					y[i] = b[i] = (random.nextFloat() - 0.5f) * 128.0f;
				}
				Math::magPhaseToComplex<B::Scalar>(x, y, n);
				Math::magPhaseToComplex<backend>(a, b, n);
				for (int i = 0; i < n; ++i)
				{
					if (!(std::abs(a[i] - x[i]) <= 2.0e-6f && std::abs(b[i] - y[i]) <= 2.0e-6f))
					{
						expect(false, name + " inverse: size " + juce::String(n) + ", bin " + juce::String(i));
						break;
					}
				}
			}
			for (int c = 0; c < 4; ++c)
				expect(data.getSample(c, 0) == 123.0f && data.getSample(c, n + 1) == -123.0f);
		}
	};
	check(std::integral_constant<B, B::XSIMD> {}, "XSIMD");
	check(std::integral_constant<B, B::VendorLibrary> {}, "VendorLibrary");
}

/** Setup: Unaligned split planes, seeded finite inputs and sentinel samples.
 *  Scenario: Compare each backend and the hmath entry points with double precision complex arithmetic.
 *  Expected: Correct conjugation, self-products, unit vectors and power without collateral writes.
 */
void SnexFFTTest::testComplexArithmetic()
{
	if (!shouldRunTest("m2-complex-parity"))
		return;

	using Math = hise::VectorMath;
	using B = hise::VectorOpBackend;
	using Op = Math::Operation;
	using Complex = std::complex<double>;
	auto check = [this](auto tag, const juce::String& name)
	{
		constexpr auto backend = decltype(tag)::value;
		juce::Random random(712);
		for (int n : { 0, 1, 3, 4, 7, 8, 15, 16, 17, 255, 256, 257, 1025, 8193 })
		{
			juce::AudioBuffer<float> data(5, n + 2);
			for (int c = 0; c < 5; ++c)
			{
				data.setSample(c, 0, 123.0f);
				data.setSample(c, n + 1, -123.0f);
			}
			auto* x = data.getWritePointer(0, 1);
			auto* y = data.getWritePointer(1, 1);
			auto* a = data.getWritePointer(2, 1);
			auto* b = data.getWritePointer(3, 1);
			auto* dst = data.getWritePointer(4, 1);
			std::vector<Complex> lhs(n), rhs(n);
			auto sample = [&]() { return 2.0f * random.nextFloat() - 1.0f; };
			for (int i = 0; i < n; ++i)
			{
				lhs[i] = i % 31 == 0 ? Complex() : Complex(sample(), sample());
				rhs[i] = Complex(sample(), sample());
				a[i] = (float)rhs[i].real();
				b[i] = (float)rhs[i].imag();
				dst[i] = -1.0f;
			}
			auto restore = [&]()
			{
				for (int i = 0; i < n; ++i)
				{
					x[i] = (float)lhs[i].real();
					y[i] = (float)lhs[i].imag();
				}
			};
			auto verify = [&](const char* operation, auto reference)
			{
				for (int i = 0; i < n; ++i)
				{
					if (!(std::abs(Complex(x[i], y[i]) - reference(i)) <= 1.0e-6 && Complex(a[i], b[i]) == rhs[i]))
					{
						expect(false, name + " " + operation + ": size " + juce::String(n) + ", bin " + juce::String(i));
						break;
					}
				}
				for (int c = 0; c < 5; ++c)
					expect(data.getSample(c, 0) == 123.0f && data.getSample(c, n + 1) == -123.0f);
			};

			for (bool self : { false, true })
			{
				const float* r = self ? x : a;
				const float* s = self ? y : b;
				if constexpr (Math::isAvailable<Op::ComplexMultiply, backend>())
				{
					restore();
					Math::complexMultiply<backend>(x, y, r, s, n);
					verify("vcmul", [&](int i) { return lhs[i] * (self ? lhs[i] : rhs[i]); });
				}
				if constexpr (Math::isAvailable<Op::ComplexMultiplyConjugate, backend>())
				{
					restore();
					Math::complexMultiplyConjugate<backend>(x, y, r, s, n);
					verify("vcmulconj", [&](int i) { return lhs[i] * std::conj(self ? lhs[i] : rhs[i]); });
				}
			}
			if constexpr (Math::isAvailable<Op::ComplexMagnitudeSquared, backend>())
			{
				restore();
				Math::complexMagnitudeSquared<backend>(dst, x, y, n);
				verify("vcmagsq inputs", [&](int i) { return lhs[i]; });
				for (int i = 0; i < n; ++i)
					if (!(std::abs(dst[i] - std::norm(lhs[i])) <= 1.0e-6))
					{
						expect(false, name + " vcmagsq: size " + juce::String(n) + ", bin " + juce::String(i));
						break;
					}
			}
			if constexpr (Math::isAvailable<Op::ComplexNormalise, backend>())
			{
				if (n >= 4)
				{
					lhs[1] = Complex(1.0e-30f, -2.0e-30f);
					lhs[2] = Complex(3.0e38f, 3.0e38f);
					lhs[3] = Complex(0.0, -2.0);
				}
				restore();
				Math::complexNormalise<backend>(x, y, n);
				verify("vcnormalise", [&](int i)
				{
					return lhs[i] == Complex() ? Complex() : lhs[i] / std::abs(lhs[i]);
				});
			}
		}
	};
	check(std::integral_constant<B, B::Scalar> {}, "Scalar");
	check(std::integral_constant<B, B::XSIMD> {}, "XSIMD");
	check(std::integral_constant<B, B::VendorLibrary> {}, "VendorLibrary");

	float values[] = { 3, 4, 0, 1, 0 };
	block x(values, 1), y(values + 1, 1), a(values + 2, 1), b(values + 3, 1), dst(values + 4, 1);
	hmath::vcmul(x, y, a, b);
	expect(x[0] == -4.0f && y[0] == 3.0f);
	hmath::vcmulconj(x, y, a, b);
	expect(x[0] == 3.0f && y[0] == 4.0f);
	expect(&hmath::vcmagsq(dst, x, y) == &dst && dst[0] == 25.0f);
	hmath::vcnormalise(x, y);
	expectWithinAbsoluteError<float>(x[0], 0.6f, 1.0e-6f);
	expectWithinAbsoluteError<float>(y[0], 0.8f, 1.0e-6f);
}

/** Setup: Guarded unaligned planes with seeded random data, axes and boundary cases.
 *  Scenario: Force each compiled real vector kernel over empty, partial and odd-length batches.
 *  Expected: Double precision reference agreement, intact sources and unchanged guards.
 */
void SnexFFTTest::testRealMath()
{
	if (!shouldRunTest("m2-real-parity"))
		return;

	using Math = hise::VectorMath;
	using B = hise::VectorOpBackend;
	using Op = Math::Operation;
	
	constexpr float pi = juce::MathConstants<float>::pi;

	auto check = [this](auto tag, const juce::String& name)
	{
		constexpr float pi = juce::MathConstants<float>::pi;

		constexpr auto backend = decltype(tag)::value;
		juce::Random random(1701);
		for (int n : { 0, 1, 3, 4, 7, 8, 15, 16, 17, 255, 256, 257, 1025, 8193 })
		{
			juce::AudioBuffer<float> data(3, n + 2);
			for (int c = 0; c < 3; ++c)
			{
				data.setSample(c, 0, 123.0f);
				data.setSample(c, n + 1, -123.0f);
			}
			auto* x = data.getWritePointer(0, 1);
			auto* y = data.getWritePointer(1, 1);
			auto* z = data.getWritePointer(2, 1);
			std::vector<float> a(n), b(n), angles(n);
			for (int i = 0; i < n; ++i)
			{
				a[i] = 4.0f * random.nextFloat() - 2.0f;
				b[i] = 4.0f * random.nextFloat() - 2.0f;
				angles[i] = 128.0f * random.nextFloat() - 64.0f;
				switch (i % 257)
				{
					case 0: a[i] = b[i] = -0.0f; angles[i] = pi; break;
					case 1: a[i] = -1.0f; b[i] = -0.0f; angles[i] = -pi; break;
					case 2: a[i] = 0.0f; b[i] = 1.0f; angles[i] = 2.0f * pi; break;
					case 3: a[i] = 0.0f; b[i] = -1.0f; angles[i] = 0.0f; break;
					case 9: a[i] = b[i] = 1.0e-30f; break;
					case 10: a[i] = b[i] = 1.0e30f; break;
				}
			}
			auto verify = [&](const char* op, auto valid)
			{
				const auto context = name + " " + op + ": size " + juce::String(n);
				for (int i = 0; i < n; ++i)
					if (!valid(i))
					{
						expect(false, context + ", bin " + juce::String(i));
						break;
					}
				for (int c = 0; c < 3; ++c)
					expect(data.getSample(c, 0) == 123.0f && data.getSample(c, n + 1) == -123.0f, context);
			};
			if constexpr (Math::isAvailable<Op::Ramp, backend>())
			{
				for (float step : { -0.125f, 0.0f, 0.25f })
				{
					Math::ramp<backend>(x, 1.5f, step, n);
					verify("vramp", [&](int i) { return x[i] == 1.5f + i * step; });
				}
			}
			if constexpr (Math::isAvailable<Op::Threshold, backend>())
			{
				std::copy(a.begin(), a.end(), x);
				Math::threshold<backend>(x, -0.25f, n);
				verify("vthresh", [&](int i) { return x[i] == juce::jmax(a[i], -0.25f); });
			}
			if constexpr (Math::isAvailable<Op::Maximum, backend>())
			{
				std::copy(a.begin(), a.end(), x);
				std::copy(b.begin(), b.end(), y);
				Math::maximum<backend>(x, y, n);
				Math::maximum<backend>(x, x, n);
				verify("vmax", [&](int i) { return x[i] == juce::jmax(a[i], b[i]) && y[i] == b[i]; });
			}
			if constexpr (Math::isAvailable<Op::Atan2, backend>())
			{
				std::copy(a.begin(), a.end(), x);
				std::copy(b.begin(), b.end(), y);
				Math::atan2<backend>(y, x, n);
				verify("vatan2", [&](int i)
				{
					if (a[i] == 0.0f && b[i] == 0.0f)
						return x[i] == a[i] && y[i] == 0.0f;
					const auto angle = std::atan2((double)b[i], (double)a[i]);
					return x[i] == a[i] && std::abs(std::remainder(y[i] - angle, 2.0 * pi)) < 1.0e-6;
				});
			}
			if constexpr (Math::isAvailable<Op::Hypot, backend>())
			{
				std::copy(a.begin(), a.end(), x);
				std::copy(b.begin(), b.end(), y);
				Math::hypot<backend>(x, y, n);
				verify("vhypot", [&](int i)
				{
					const auto length = std::hypot((double)a[i], (double)b[i]);
					return y[i] == b[i] && std::abs(x[i] - length) <= length * 1.0e-6;
				});
			}
			if constexpr (Math::isAvailable<Op::SinCos, backend>())
			{
				std::copy(angles.begin(), angles.end(), z);
				Math::sincos<backend>(x, y, z, n);
				verify("vsincos", [&](int i)
				{
					return z[i] == angles[i] && std::abs(x[i] - std::sin((double)angles[i])) < 1.0e-6
						&& std::abs(y[i] - std::cos((double)angles[i])) < 1.0e-6;
				});
			}
			if constexpr (Math::isAvailable<Op::WrapPhase, backend>())
			{
				for (int i = 16; i < n; ++i)
					angles[i] *= i % 101 == 0 ? 1.0e10f : 128.0f;
				std::copy(angles.begin(), angles.end(), x);
				Math::wrapPhase<backend>(x, n);
				verify("vwrapphase", [&](int i)
				{
					auto r = std::fmod((double)angles[i], 2.0 * pi);
					if (r >= pi) r -= 2.0 * pi;
					if (r < -pi) r += 2.0 * pi;
					return x[i] >= -pi && x[i] < pi && std::abs(x[i] - r) < 1.0e-6;
				});
			}
			if constexpr (Math::isAvailable<Op::SquareRoot, backend>())
			{
				for (int i = 0; i < n; ++i)
					x[i] = std::abs(a[i]);
				Math::squareRoot<backend>(x, n);
				verify("vsqrt", [&](int i)
				{
					const auto root = std::sqrt(std::abs((double)a[i]));
					return std::abs(x[i] - root) <= 1.0e-6 * root;
				});
			}

			// Use bounded products and nonzero signed divisors for the arithmetic cases.
			for (int i = 0; i < n; ++i)
			{
				a[i] = y[i] = 4.0f * random.nextFloat() - 2.0f;
				b[i] = z[i] = (0.25f + random.nextFloat()) * (i % 2 == 0 ? 1.0f : -1.0f);
			}
			if constexpr (Math::isAvailable<Op::Energy, backend>() || Math::isAvailable<Op::Dot, backend>())
			{
				double energy = 0.0, dot = 0.0, absoluteSum = 0.0;
				for (int i = 0; i < n; ++i)
				{
					energy += (double)a[i] * a[i];
					const double product = (double)a[i] * b[i];
					dot += product;
					absoluteSum += std::abs(product);
				}
				const auto context = name + " size " + juce::String(n);
				if constexpr (Math::isAvailable<Op::Energy, backend>())
					expect(std::abs(Math::energy<backend>(y, n) - energy) <= 2.0e-6 * energy, context + " venergy");
				if constexpr (Math::isAvailable<Op::Dot, backend>())
				{
					// Relative error against the signed result is ill-conditioned near cancellation.
					expect(std::abs(Math::dot<backend>(y, z, n) - dot) <= 2.0e-6 * absoluteSum, context + " vdot");
					expect(std::abs(Math::dot<backend>(y, y, n) - energy) <= 2.0e-6 * energy, context + " self dot");
					verify("vdot inputs", [&](int i) { return y[i] == a[i] && z[i] == b[i]; });
					for (int i = 0; i < n; ++i)
						x[i] = i % 2 == 0 ? 1.0f : -1.0f;
					std::fill_n(z, n, 0.5f);
					expect(Math::dot<backend>(x, z, n) == (n % 2 == 0 ? 0.0f : 0.5f), context + " cancellation");
					std::copy(b.begin(), b.end(), z);
				}
			}
			if constexpr (Math::isAvailable<Op::Divide, backend>())
			{
				std::copy(a.begin(), a.end(), x);
				Math::divide<backend>(x, z, n);
				verify("vdiv", [&](int i)
				{
					return z[i] == b[i] && std::abs(x[i] - (double)a[i] / b[i]) < 1.0e-6;
				});
			}
			if constexpr (Math::isAvailable<Op::AddMultiply, backend>())
			{
				std::fill_n(x, n, 0.75f);
				Math::addMultiply<backend>(x, y, z, n);
				verify("vaddmul", [&](int i)
				{
					return y[i] == a[i] && z[i] == b[i] && std::abs(x[i] - (0.75 + (double)a[i] * b[i])) < 1.0e-6;
				});
			}
			if constexpr (Math::isAvailable<Op::AddMultiplyScalar, backend>())
			{
				std::fill_n(x, n, 0.75f);
				Math::addMultiplyScalar<backend>(x, y, -1.25f, n);
				verify("vaddmuls", [&](int i)
				{
					return y[i] == a[i] && std::abs(x[i] - (0.75 - 1.25 * a[i])) < 1.0e-6;
				});
			}
		}
	};
	check(std::integral_constant<B, B::Juce> {}, "JUCE");
	check(std::integral_constant<B, B::Scalar> {}, "Scalar");
	check(std::integral_constant<B, B::XSIMD> {}, "XSIMD");
	check(std::integral_constant<B, B::VendorLibrary> {}, "VendorLibrary");

	float values[] = { 3, 4, 0 };
	block x(values, 1), y(values + 1, 1), z(values + 2, 1);
	expect(&hmath::vhypot(x, y) == &x && x[0] == 5.0f);
	x[0] = 0.0f;
	expect(&hmath::vatan2(y, x) == &y && std::abs(y[0] - 0.5f * pi) < 1.0e-6f);
	hmath::vsincos(x, z, y);
	expect(std::abs(x[0] - 1.0f) < 1.0e-6f && std::abs(z[0]) < 1.0e-6f);
	x[0] = pi;
	expect(&hmath::vwrapphase(x) == &x && x[0] == -pi);
	x[0] = 18.0f;
	y[0] = 2.0f;
	z[0] = -3.0f;
	expect(&hmath::vdiv(x, y) == &x && x[0] == 9.0f);
	expect(&hmath::vsqrt(x) == &x && x[0] == 3.0f);
	expect(&hmath::vaddmul(x, y, z) == &x && x[0] == -3.0f);
	expect(&hmath::vaddmuls(x, y, 0.5f) == &x && x[0] == -2.0f);
	block pair(values, 2);
	expect(hmath::venergy(pair) == 8.0f && hmath::vdot(y, z) == -6.0f);
	expect(&hmath::vramp(pair, -1.0f, 2.0f) == &pair && x[0] == -1.0f && y[0] == 1.0f);
	expect(&hmath::vthresh(pair, 0.5f) == &pair && x[0] == 0.5f && y[0] == 1.0f);
	expect(&hmath::vmax(x, y) == &x && x[0] == 1.0f);
	try
	{
		hmath::vmax(pair, x);
		expect(false, "vmax accepted unequal lengths");
	}
	catch (const juce::String& error)
	{
		expect(error == "Size mismatch");
	}
	try
	{
		hmath::vdot(pair, x);
		expect(false, "vdot accepted unequal lengths");
	}
	catch (const juce::String& error)
	{
		expect(error == "Size mismatch");
	}
}

/** Setup: Identical seeded, 64-byte aligned planes for every implementation.
 *  Scenario: --solo:m2 measures M2.2-M2.5. Retain the conversion and complex-only selectors.
 *  Expected: Finite checksums and median ns/bin, with no machine-specific performance assertions.
 */
void SnexFFTTest::profileVectorMath()
{
	if (!isSoloTest())
		return;
	const bool combined = shouldRunTest("m2-profile");
	const bool arithmetic = combined || shouldRunTest("complex-profile");
	if (!arithmetic && !shouldRunTest("vector-profile"))
		return;

	using Math = hise::VectorMath;
	using B = hise::VectorOpBackend;
	using Op = Math::Operation;
	const double nsPerTick = 1.0e9 / (double)juce::Time::getHighResolutionTicksPerSecond();
#if JUCE_DEBUG
	const char* configuration = "Debug (smoke test only)";
#else
	const char* configuration = "Release";
#endif
	// JUCE's Windows logger uses OutputDebugString, which --no-cdb cannot capture.
	std::printf("SNEX PROFILE: %s | %s\n", configuration, juce::SystemStats::getCpuModel().toRawUTF8());
	std::printf("SNEX PROFILE: operation,backend,bins,median_ns_per_bin\n");

	auto measure = [&](auto opTag, auto backendTag, const char* operation, const char* name)
	{
		constexpr auto op = decltype(opTag)::value;
		constexpr auto backend = decltype(backendTag)::value;
		if constexpr (Math::isAvailable<op, backend>())
		{
			constexpr bool polar = op == Op::MagPhaseToComplex;
			constexpr bool product = op == Op::ComplexMultiply || op == Op::ComplexMultiplyConjugate;
			constexpr bool power = op == Op::ComplexMagnitudeSquared;
			constexpr bool reduction = op == Op::Energy || op == Op::Dot;
			constexpr bool third = power || op == Op::SinCos || op == Op::AddMultiply;
			constexpr int planes = product ? 4 : (third ? 3 : 2);
			for (int n : { 17, 129, 513, 1025, 2049, 8193 })
			{
				const int stride = (n + 15) & ~15;
				const int frames = juce::jmax(1, 32768 / n);
				const int total = frames * stride;
				juce::HeapBlock<float> source(planes * total), scratch(planes * total + 15);
				auto* x = juce::snapPointerToAlignment(scratch.getData(), 64);
				auto* y = x + total;
				juce::HeapBlock<float> results(reduction ? frames : 0);
				juce::Random random(731);
				for (int i = 0; i < total; ++i)
				{
					for (int p = 0; p < planes; ++p)
						source[i + p * total] = 2.0f * random.nextFloat() - 1.0f;
					if constexpr (polar || op == Op::SquareRoot)
						source[i] = 0.5f * (source[i] + 1.0f);
					if constexpr (polar)
						source[i + total] *= juce::MathConstants<float>::pi;
					if constexpr (op == Op::Divide)
						source[i + total] += std::copysign(0.25f, source[i + total]);
					if constexpr (op == Op::WrapPhase)
						source[i] *= 64.0f;
					if constexpr (op == Op::SinCos)
						source[i + 2 * total] *= juce::MathConstants<float>::pi;
				}

				std::array<double, 9> timings {};
				for (int run = -1; run < (int)timings.size(); ++run)
				{
					// The first pass warms up the library. Keep input restoration and
					// result consumption outside the measured region on every pass.
					juce::FloatVectorOperations::copy(x, source.getData(), planes * total);
					const auto start = juce::Time::getHighResolutionTicks();
					for (int i = 0, frame = 0; i < total; i += stride, ++frame)
					{
						if constexpr (op == Op::ComplexToMagPhase)
							Math::complexToMagPhase<backend>(x + i, y + i, n);
						else if constexpr (polar)
							Math::magPhaseToComplex<backend>(x + i, y + i, n);
						else if constexpr (product)
						{
							auto* a = y + total + i;
							if constexpr (op == Op::ComplexMultiply)
								Math::complexMultiply<backend>(x + i, y + i, a, a + total, n);
							else
								Math::complexMultiplyConjugate<backend>(x + i, y + i, a, a + total, n);
						}
						else if constexpr (power)
							Math::complexMagnitudeSquared<backend>(y + total + i, x + i, y + i, n);
						else if constexpr (op == Op::ComplexNormalise)
							Math::complexNormalise<backend>(x + i, y + i, n);
						else if constexpr (op == Op::Atan2)
							Math::atan2<backend>(y + i, x + i, n);
						else if constexpr (op == Op::Hypot)
							Math::hypot<backend>(x + i, y + i, n);
						else if constexpr (op == Op::SinCos)
							Math::sincos<backend>(x + i, y + i, y + total + i, n);
						else if constexpr (op == Op::WrapPhase)
							Math::wrapPhase<backend>(x + i, n);
						else if constexpr (op == Op::Divide)
							Math::divide<backend>(x + i, y + i, n);
						else if constexpr (op == Op::SquareRoot)
							Math::squareRoot<backend>(x + i, n);
						else if constexpr (op == Op::AddMultiply)
							Math::addMultiply<backend>(x + i, y + i, y + total + i, n);
						else if constexpr (op == Op::AddMultiplyScalar)
							Math::addMultiplyScalar<backend>(x + i, y + i, 0.75f, n);
						else if constexpr (op == Op::Ramp)
							Math::ramp<backend>(x + i, -0.5f, 0.01f, n);
						else if constexpr (op == Op::Threshold)
							Math::threshold<backend>(x + i, 0.1f, n);
						else if constexpr (op == Op::Maximum)
							Math::maximum<backend>(x + i, y + i, n);
						else if constexpr (op == Op::Energy)
							results[frame] = Math::energy<backend>(x + i, n);
						else if constexpr (op == Op::Dot)
							results[frame] = Math::dot<backend>(x + i, y + i, n);
					}
					const auto elapsed = juce::Time::getHighResolutionTicks() - start;
					if (run >= 0)
						timings[(size_t)run] = elapsed * nsPerTick / (frames * n);

					double checksum = 0.0;
					if constexpr (reduction)
					{
						for (int frame = 0; frame < frames; ++frame)
							checksum += results[frame];
					}
					else
					{
						for (int i = 0; i < total; i += stride)
							for (int j = 0; j < n; ++j)
								checksum += power ? y[total + i + j] : x[i + j] + y[i + j];
					}
					const volatile double consumed = checksum;
					expect(std::isfinite(consumed));
				}
				std::sort(timings.begin(), timings.end());
				std::printf("SNEX PROFILE: %s,%s,%d,%.3f\n", operation, name, n,
				            timings[timings.size() / 2]);
			}
		}
	};

	auto profile = [&](auto operation, const char* label)
	{
		measure(operation, std::integral_constant<B, B::Scalar> {}, label, "Scalar");
		measure(operation, std::integral_constant<B, B::XSIMD> {}, label, "XSIMD");
		measure(operation, std::integral_constant<B, B::Juce> {}, label, "JUCE");
#if HISE_VECTOR_MATH_ACCELERATE
		measure(operation, std::integral_constant<B, B::VendorLibrary> {}, label, "Accelerate");
#elif HISE_VECTOR_MATH_IPP
		measure(operation, std::integral_constant<B, B::VendorLibrary> {}, label, "IPP");
#endif
	};
	if (arithmetic)
	{
		profile(std::integral_constant<Op, Op::ComplexMultiply> {}, "vcmul");
		profile(std::integral_constant<Op, Op::ComplexMultiplyConjugate> {}, "vcmulconj");
		profile(std::integral_constant<Op, Op::ComplexNormalise> {}, "vcnormalise");
		profile(std::integral_constant<Op, Op::ComplexMagnitudeSquared> {}, "vcmagsq");
	}
	else
	{
		profile(std::integral_constant<Op, Op::ComplexToMagPhase> {}, "complexToMagPhase");
		profile(std::integral_constant<Op, Op::MagPhaseToComplex> {}, "magPhaseToComplex");
	}
	if (combined)
	{
		profile(std::integral_constant<Op, Op::Atan2> {}, "vatan2");
		profile(std::integral_constant<Op, Op::Hypot> {}, "vhypot");
		profile(std::integral_constant<Op, Op::SinCos> {}, "vsincos");
		profile(std::integral_constant<Op, Op::WrapPhase> {}, "vwrapphase");
		profile(std::integral_constant<Op, Op::Divide> {}, "vdiv");
		profile(std::integral_constant<Op, Op::SquareRoot> {}, "vsqrt");
		profile(std::integral_constant<Op, Op::AddMultiply> {}, "vaddmul");
		profile(std::integral_constant<Op, Op::AddMultiplyScalar> {}, "vaddmuls");
		profile(std::integral_constant<Op, Op::Ramp> {}, "vramp");
		profile(std::integral_constant<Op, Op::Threshold> {}, "vthresh");
		profile(std::integral_constant<Op, Op::Maximum> {}, "vmax");
		profile(std::integral_constant<Op, Op::Energy> {}, "venergy");
		profile(std::integral_constant<Op, Op::Dot> {}, "vdot");
	}
}

/** Setup: The FFT wrapper exposes one discrete size parameter.
 *  Scenario: Initialise the registered callback, then select every size by its slider index.
 *  Expected: The default is 2048 and every label matches the prepared transform length.
 */
void SnexFFTTest::testSizeParameter()
{
	if (!shouldRunTest("size-parameter"))
		return;

	scriptnode::wrap::fft<FFTIdentity> node;
	scriptnode::ParameterDataList list;
	node.createParameters(list);
	expectEquals(list.size(), 4);
	if (list.isEmpty())
		return;

	auto& p = list.getReference(0);
	const auto names = p.getParameterNames().toStringArray();
	expectEquals(p.info.getId(), juce::String("FFTSize"));
	expectEquals(names.size(), 10);
	expect(p.info.min == 0 && p.info.max == 9 && p.info.interval == 1 && p.info.defaultValue == 6);
	node.setFFTSize(decltype(node)::FFTSize::S512);
	p.init();
	expectEquals(node.getFFTSize(), 2048);
	for (int i = 0; i < names.size(); ++i)
	{
		const int size = 32 << i;
		expectEquals(names[i], juce::String(size));
		p.callback.call(i);
		node.prepare({ 48000.0, 64, 1 });
		expectEquals(node.getFFTSize(), size);
		expectEquals(node.getLatency(), size);
		if (size <= 64)
		{
			float samples[128] = { 1.0f };
			float* ptr = samples;
			for (int block = 0; block < 2; ++block)
			{
				Types::ProcessData<1> data(&ptr, 64);
				node.process(data);
				ptr += 64;
			}
			expectWithinAbsoluteError<float>(samples[size], 1.0f, 1.0e-6f);
		}
	}
}

/** Setup: A single RAM file, unequal host block lengths and a non-divisor hop.
 *  Scenario: Render, seek with queued output, reset, and disconnect the file.
 *  Expected: Exact source alignment including both boundaries, no input leakage or stale frames.
 */
void SnexFFTTest::testExternalFile()
{
	if (!shouldRunTest("external-file"))
		return;

	hise::MultiChannelAudioBuffer source;
	juce::AudioBuffer<float> audio(1, 202);
	for (int i = 0; i < 202; ++i)
		audio.setSample(0, i, 0.125f + i / 256.0f);
	source.loadBuffer(audio, 48000.0, { 10, 90 });

	scriptnode::wrap::fft_player<FFTIdentity> node;
	scriptnode::data::base& player = node;
	{
		hise::SimpleReadWriteLock::ScopedWriteLock write(source.getDataLock());
		player.setExternalData(ExternalData(&source, 0), 0);
		expect(player.getUIPointer() == &source && !node.getCurrentSample().isEmpty());
	}
	node.setFFTSize(decltype(node)::FFTSize::S128);
	node.setOverlap(0.61);
	node.prepare({ 48000.0, 257, 1 });
	node.reset();
	expectEquals(node.getLatency(), 0);
	const auto& file = node.getCurrentSample();
	expectEquals(file.data[0].size(), 202);
	expect(file.loopRange[0] == 10 && file.loopRange[1] == 90);
	expectEquals(node.getWrappedObject().frames, 0);

	auto check = [&](int start, int count)
	{
		float samples[257];
		juce::FloatVectorOperations::fill(samples, -99.0f, count);
		float* ptr = samples;
		Types::ProcessData<1> data(&ptr, count);
		node.process(data);
		for (int i = 0; i < count; ++i)
		{
			float expected = start + i < 202 ? audio.getSample(0, start + i) : 0.0f;
			expectWithinAbsoluteError<float>(samples[i], expected, 2.0e-6f);
		}
	};

	check(0, 1);
	expectEquals(node.getPosition(), 1.0 / 202.0);
	{
		hise::SimpleReadWriteLock::ScopedWriteLock write(source.getDataLock());
		float value = 42.0f;
		float* ptr = &value;
		Types::ProcessData<1> data(&ptr, 1);
		std::thread render([&] { node.process(data); });
		render.join();
		expectEquals(value, 0.0f);
	}
	check(1, 67);
	scriptnode::ParameterDataList params;
	node.createParameters(params);
	expectEquals(params.size(), 9);
	expectEquals(params[4].info.getId(), juce::String("Position"));
	const int rendered = node.getWrappedObject().frames;
	params.getReference(4).callback.call(0.5);
	expectEquals(node.getPosition(), 0.5);
	expectEquals(node.getWrappedObject().frames, rendered);
	check(101, 9);
	node.setFFTSize(decltype(node)::FFTSize::S64);
	expectEquals(node.getPosition(), 110.0 / 202.0);
	expectEquals(node.getWrappedObject().frames, 0);
	check(110, 100);
	expectEquals(node.getPosition(), 1.0);
	node.setPosition(197.0 / 202.0);
	check(197, 50);
	node.setPosition(-0.2);
	check(0, 3);
	node.setPosition(1.2);
	check(202, 3);
	node.reset();
	check(0, 257);
	player.setExternalData({}, 0);
	expect(player.getUIPointer() == nullptr);
	expect(file.isEmpty());
	check(202, 64);
}

/** Setup: Stereo impulses and a child counting every callback since reset.
 *  Scenario: Seek, change resolution and run independent signed clocks in irregular blocks.
 *  Expected: Exact rounded origins and deltas, no extra callbacks, continuous cursor and unity audio.
 */
void SnexFFTTest::testCentreGrid()
{
	if (!shouldRunTest("centre-grid"))
		return;

	struct Probe
	{
		int k = 0, calls = 0;
		double anchor = 0, hin = 0, hout = 0;
		bool valid = true;
		void reset() { calls = 0; }
		void setFFTInfo(const Types::FFTInfo& f)
		{
			const int c = f.fftSize / 2;
			valid &= f.frameIndex == calls;
			valid &= f.inputPosition == anchor + std::round(k * hin) - c;
			valid &= f.outputPosition == std::round(k * hout) - c;
			valid &= f.inputDelta == (calls ? std::round(k * hin) - std::round((k - 1) * hin) : 0.0);
			valid &= f.outputDelta == (calls ? std::round(k * hout) - std::round((k - 1) * hout) : 0.0);
		}
		void process(Types::ProcessDataDyn&) { ++k; ++calls; }
	};

	using Player = scriptnode::wrap::fft_player<FFTTestNode<Probe>>;
	hise::MultiChannelAudioBuffer source;
	juce::AudioBuffer<float> audio(2, 32768), out(2, 257);
	audio.clear();
	for (int i : { 0, 10000, 32766 })
	{
		audio.setSample(0, i, 0.75f);
		audio.setSample(1, i, -0.5f);
	}
	source.loadBuffer(audio, 48000.0, {});
	Player player;
	{
		hise::SimpleReadWriteLock::ScopedWriteLock write(source.getDataLock());
		player.setExternalData(ExternalData(&source, 0), 0);
	}
	player.setFFTSize(Player::FFTSize::S256);
	player.prepare({ 48000.0, 257, 2 });
	auto& probe = player.getWrappedObject();
	auto run = [&](int anchor, double hin, double hout, int length)
	{
		const int c = player.getFFTSize() / 2;
		probe.anchor = anchor;
		probe.hin = hin;
		probe.hout = hout;
		probe.k = 0;
		while (std::round((probe.k - 1) * hout) > -c)
			--probe.k;
		player.setPosition((anchor + 0.25) / 32768.0);
		player.setInputHopSize(hin / player.getHopSize());
		player.setOutputHopSize(hout / player.getHopSize());
		expectEquals(player.getPosition(), anchor / 32768.0);
		bool identity = true;
		int t = 0;
		while (t < length)
		{
			const int n = juce::jmin(length - t, t == 0 ? 1 : 257);
			Types::ProcessData<2> data(out.getArrayOfWritePointers(), n);
			player.process(data);
			if (hin == hout)
				for (int ch = 0; ch < 2; ++ch)
					for (int i = 0; i < n; ++i)
						identity &= std::abs(out.getSample(ch, i) - audio.getSample(ch, anchor + t + i)) < 1.0e-5f;
			t += n;
			expect(std::round(probe.k * hout) - c >= t && std::round((probe.k - 1) * hout) - c < t);
			const double cursor = juce::jlimit(0.0, 1.0, (anchor + t * hin / hout) / 32768.0);
			expectWithinAbsoluteError<double>(player.getPosition(), cursor, 1.0e-12);
		}
		expect(probe.valid);
		expect(identity);
	};
	run(0, 32, 64, 257);
	for (double hin : { 32.0, 64.0, 128.0, 0.0, -64.0 })
		run(10000, hin, 64, 1027);
	run(0, 96, 96, 32768);
	run(10000, -32.5, 95.5, 24577);
	run(10000, 31.7, 63.25, 32771);
	player.reset();
	player.setFFTSize(Player::FFTSize::S2048);
	run(10000, 512, 512, 2053);
	run(10000, 0, 512, 2053);
}

/** Setup: A 64-point rectangular window over a ramp with a 16-sample nominal hop.
 *  Scenario: Play fractional, frozen and reverse origins, seeking between runs and editing mid-hop.
 *  Expected: Frame deltas follow rounded absolute origins, DC follows the source and cursor timing is stable.
 */
void SnexFFTTest::testInputHops()
{
	if (!shouldRunTest("input-hops"))
		return;

	struct Probe
	{
		Types::FFTInfo info;
		bool valid = true;
		double factor = 1.0;
		void setFFTInfo(const Types::FFTInfo& frame) { info = frame; }
		void process(Types::ProcessDataDyn& data)
		{
			const double output = (info.frameIndex - 3) * 16.0;
			// The next origin takes the edit; its centre is 32 samples later.
			const auto expected = [&](double t)
			{
				if (factor == 1.25)
					t = juce::jmin(t, 64.0 * 257.0 + 16.0);
				return 32768.0 + std::round((t + 32.0) * factor) - 32.0;
			};
			const double origin = expected(output);
			const double previous = expected(output - 16.0);
			valid &= info.outputPosition == output && info.inputPosition == origin;
			valid &= info.inputDelta == (info.frameIndex == 0 ? 0.0 : origin - previous);
			valid &= std::abs(data[0][0] - (origin + 31.5) / 65536.0) < 1.0e-6;
		}
	};

	hise::MultiChannelAudioBuffer source;
	juce::AudioBuffer<float> audio(1, 65536);
	for (int i = 0; i < 65536; ++i)
		audio.setSample(0, i, i / 65536.0f);
	source.loadBuffer(audio, 48000.0, {});
	scriptnode::wrap::fft_player<FFTTestNode<Probe>> node;
	{
		hise::SimpleReadWriteLock::ScopedWriteLock write(source.getDataLock());
		node.setExternalData(ExternalData(&source, 0), 0);
	}
	node.setFFTSize(decltype(node)::FFTSize::S64);
	node.setWindowType(0);
	node.prepare({ 48000.0, 257, 1 });
	scriptnode::ParameterDataList params;
	node.createParameters(params);
	auto& hop = params.getReference(5);
	expect(hop.info.getId() == "InputHopSize" && hop.info.defaultValue == 1.0);
	auto& probe = node.getWrappedObject();
	auto render = [&](int n)
	{
		float samples[257] = {};
		float* ptr = samples;
		Types::ProcessData<1> data(&ptr, n);
		node.process(data);
	};
	for (double factor : { 0.93, 0.0, -0.75, 1.25 })
	{
		probe.factor = factor;
		hop.callback.call(factor);
		node.setPosition(0.5);
		for (int i = 0; i < 64; ++i)
			render(257);
		expect(probe.valid);
		expectWithinAbsoluteError<double>(node.getPosition(), 0.5 + 64 * 257 * factor / 65536.0, 1.0e-10);
	}
	render(1);
	const auto start = node.getPosition();
	node.setInputHopSize(0.0);
	render(15);
	expectEquals(node.getPosition(), start + 15.0 * 1.25 / 65536.0);
	render(32);
	const auto frozen = node.getPosition();
	expectEquals(frozen, start + 47.0 * 1.25 / 65536.0);
	render(257);
	expectEquals(node.getPosition(), frozen);
	expectEquals(probe.info.inputDelta, 0.0);
	expect(probe.valid);
}

/** Setup: A player reading a nonperiodic signal and a synthesiser generating DC.
 *  Scenario: Vary both hops across block boundaries, then vary output alone and hit the coverage limit.
 *  Expected: Exact identity at matched hops, correct origin deltas, no level changes or gaps.
 */
void SnexFFTTest::testOutputHops()
{
	if (!shouldRunTest("output-hops"))
		return;

	struct Probe
	{
		bool generator = false, valid = true, checkIdentity = true;
		Types::FFTInfo previous;
		void setFFTInfo(const Types::FFTInfo& frame)
		{
			if (frame.frameIndex == 0)
				valid &= frame.outputDelta == 0 && frame.inputDelta == 0;
			else
			{
				valid &= frame.outputDelta == frame.outputPosition - previous.outputPosition;
				valid &= frame.inputDelta == frame.inputPosition - previous.inputPosition;
				valid &= frame.outputDelta >= 1 && frame.outputDelta <= frame.fftSize;
			}
			if (generator)
				valid &= frame.inputPosition == 0.0;
			else if (checkIdentity)
				valid &= frame.inputPosition == 1024.0 + frame.outputPosition;
			previous = frame;
		}
		void process(Types::ProcessDataDyn& d)
		{
			if (generator)
				d[0][0] = 0.375f;
		}
	};

	hise::MultiChannelAudioBuffer source;
	juce::AudioBuffer<float> audio(1, 8192);
	juce::Random rng(12345);
	for (int i = 0; i < 8192; ++i)
		audio.setSample(0, i, rng.nextFloat() - 0.5f);
	source.loadBuffer(audio, 48000.0, {});
	scriptnode::wrap::fft_player<FFTTestNode<Probe>> player;
	scriptnode::wrap::fft_synthesiser<FFTTestNode<Probe>> synth;
	{
		hise::SimpleReadWriteLock::ScopedWriteLock write(source.getDataLock());
		player.setExternalData(ExternalData(&source, 0), 0);
	}
	auto& generator = synth.getWrappedObject();
	generator.generator = true;
	auto& reader = player.getWrappedObject();
	player.setFFTSize(decltype(player)::FFTSize::S64);
	synth.setFFTSize(decltype(synth)::FFTSize::S64);
	player.prepare({ 48000.0, 257, 1 });
	synth.prepare({ 48000.0, 257, 1 });
	player.setPosition(0.125);
	scriptnode::ParameterDataList params;
	synth.createParameters(params);
	expectEquals(params.size(), 5);
	auto& hop = params.getReference(4);
	expect(hop.info.getId() == "OutputHopSize" && hop.info.defaultValue == 1.0);
	int offset = 1024;
	for (double factor : { 0.96875, 1.31, 0.25, 1.75, 0.93 })
	{
		player.setInputHopSize(factor);
		player.setParameter<6>(factor);
		hop.callback.call(factor);
		for (int length : { 1, 63, 257, 101 })
		{
			float samples[257] = {};
			float* ptr = samples;
			Types::ProcessData<1> data(&ptr, length);
			player.process(data);
			for (int i = 0; i < length; ++i)
				expectWithinAbsoluteError<float>(samples[i], audio.getSample(0, offset++), 2.0e-6f);
			synth.process(data);
			for (int i = 0; i < length; ++i)
				expectWithinAbsoluteError<float>(samples[i], 0.375f, 2.0e-6f);
		}
	}
	expect(reader.valid && generator.valid);
	reader.checkIdentity = false;
	player.setPosition(0.125);
	player.setInputHopSize(0.5);
	player.setOutputHopSize(1.25);
	float samples[200] = {};
	float* ptr = samples;
	Types::ProcessData<1> data(&ptr, 200);
	player.process(data);
	expectEquals(player.getPosition(), 1104.0 / 8192.0);
	expect(reader.valid && reader.previous.inputDelta == 8 && reader.previous.outputDelta == 20);
	synth.reset();
	synth.setOutputHopSize(4.0);
	synth.process(data);
	expect(generator.valid && generator.previous.outputDelta < 64);
	for (float x : samples)
		expectWithinAbsoluteError<float>(x, 0.375f, 2.0e-6f);

	// At maximum overlap a fractional request must never schedule a zero-length hop.
	synth.setFFTSize(decltype(synth)::FFTSize::S32);
	synth.setOverlap(0.99);
	synth.setOutputHopSize(0.25);
	synth.process(data);
	expect(generator.valid && generator.previous.outputDelta == 1.0);
	expectEquals(generator.previous.frameIndex, 31 + 199);
	for (float x : samples)
		expectWithinAbsoluteError<float>(x, 0.375f, 2.0e-6f);
}

/** Setup: A stereo file with a three-sample intro and a five-sample loop, shorter than a hop.
 *  Scenario: Render across wraps, disable with overlap queued, seek, reverse, then loop a whole file.
 *  Expected: Exact sample order, wrapped audible cursor and continuous FFT frame metadata.
 */
void SnexFFTTest::testLoopPlayback()
{
	if (!shouldRunTest("loop-playback"))
		return;

	struct Probe
	{
		Types::FFTInfo info;
		void setFFTInfo(const Types::FFTInfo& frame) { info = frame; }
		void process(Types::ProcessDataDyn&) {}
	};
	hise::MultiChannelAudioBuffer source;
	juce::AudioBuffer<float> audio(2, 16);
	for (int i = 0; i < 16; ++i)
	{
		audio.setSample(0, i, (i + 1) / 16.0f);
		audio.setSample(1, i, (16 - i) / 16.0f);
	}
	source.loadBuffer(audio, 48000.0, { 3, 8 });
	scriptnode::wrap::fft_player<FFTTestNode<Probe>> player;
	{
		hise::SimpleReadWriteLock::ScopedWriteLock write(source.getDataLock());
		player.setExternalData(ExternalData(&source, 0), 0);
	}
	player.setFFTSize(decltype(player)::FFTSize::S64);
	player.prepare({ 48000.0, 257, 2 });
	scriptnode::ParameterDataList params;
	player.createParameters(params);
	auto& enabled = params.getReference(7);
	expect(enabled.info.getId() == "LoopEnabled" && enabled.info.defaultValue == 0);
	enabled.callback.call(1.0);
	auto check = [&](int start, int count, int first, int end)
	{
		juce::AudioBuffer<float> out(2, count);
		out.clear();
		Types::ProcessData<2> data(out.getArrayOfWritePointers(), count);
		player.process(data);
		for (int i = 0; i < count; ++i)
		{
			int index = start + i;
			if (end > first && index >= end)
				index = first + (index - first) % (end - first);
			for (int c = 0; c < 2; ++c)
			{
				const float expected = index < 16 ? audio.getSample(c, index) : 0.0f;
				expectWithinAbsoluteError<float>(out.getSample(c, i), expected, 2.0e-6f);
			}
		}
	};
	check(0, 1, 3, 8);
	check(1, 257, 3, 8);
	const auto& frame = player.getWrappedObject().info;
	expect(frame.inputPosition == 256 && frame.inputDelta == 16);
	expectEquals(player.getPosition(), 3.0 / 16.0);
	player.setLoopEnabled(0.0);
	check(3, 19, 0, 0);
	player.setParameter<7>(1.0);
	player.setPosition(7.0 / 16.0);
	check(7, 33, 3, 8);
	// Reverse moves window origins, not samples within a window. Isolate each
	// frame so the expected signal does not include overlapping neighbours.
	player.setWindowType(0);
	player.setOverlap(0.0);
	player.setInputHopSize(-1.0);
	player.setPosition(4.0 / 16.0);
	check(4, 32, 3, 8); // Only the second half of the first frame is audible.
	check(3, 32, 3, 8);
	expectEquals(player.getPosition(), 5.0 / 16.0);
	check(5, 32, 3, 8);
	check(4, 64, 3, 8);
	expectEquals(frame.inputDelta, -64.0);
	player.setInputHopSize(1.0);
	player.getCurrentSample().setLoopRange({});
	player.setPosition(0.0);
	check(0, 129, 0, 16);
	player.getCurrentSample().setLoopRange({ 6, 7 });
	player.setPosition(6.0 / 16.0);
	check(6, 33, 6, 7);
}

/** Setup: Loop a 128-sample period at 44.1 and 96 kHz in a 48 kHz player.
 *  Scenario: Seek off the host grid, change block sizes, then read backwards and freeze overlapping windows.
 *  Expected: Native pitch, continuous host-rate FFT positions, correct cursor and rejection above host Nyquist.
 */
void SnexFFTTest::testSourceRate()
{
	if (!shouldRunTest("source-rate"))
		return;

	struct Probe
	{
		Types::FFTInfo info;
		void setFFTInfo(const Types::FFTInfo& frame) { info = frame; }
		void process(Types::ProcessDataDyn&) {}
	};
	auto tone = [](double sample, double cycles)
	{
		return (float)std::sin(juce::MathConstants<double>::twoPi * sample * cycles / 128.0);
	};

	hise::MultiChannelAudioBuffer source;
	scriptnode::wrap::fft_player<FFTTestNode<Probe>> player;
	player.setFFTSize(decltype(player)::FFTSize::S64);
	player.setLoopEnabled(1.0);
	player.prepare({ 48000.0, 257, 2 });
	const auto& frame = player.getWrappedObject().info;
	for (double rate : { 44100.0, 96000.0 })
	{
		const double ratio = rate / 48000.0;
		juce::AudioBuffer<float> audio(2, 512);
		audio.clear();
		for (int i = 128; i < 256; ++i)
		{
			audio.setSample(0, i, tone(i, 3));
			audio.setSample(1, i, tone(i, rate > 48000 ? 48 : 5));
		}
		source.loadBuffer(audio, rate, { 128, 256 });
		{
			hise::SimpleReadWriteLock::ScopedWriteLock write(source.getDataLock());
			player.setExternalData(ExternalData(&source, 0), 0);
		}
		player.setWindowType(3.0);
		player.setOverlap(0.75);
		player.setInputHopSize(1.0);
		player.setPosition(193.0 / 512.0);
		auto check = [&](int start, int count)
		{
			juce::AudioBuffer<float> out(2, count);
			out.clear();
			Types::ProcessData<2> data(out.getArrayOfWritePointers(), count);
			player.process(data);
			for (int i = 0; i < count; ++i)
			{
				const double at = 193.0 + (start + i) * ratio;
				expectWithinAbsoluteError<float>(out.getSample(0, i), tone(at, 3), 0.0001f);
				const float right = rate > 48000 ? 0.0f : tone(at, 5);
				expectWithinAbsoluteError<float>(out.getSample(1, i), right, 0.0001f);
			}
		};
		int total = 0;
		for (int count : { 1, 257, 63, 91 })
		{
			check(total, count);
			total += count;
			const double cursor = 128.0 + std::fmod(65.0 + total * ratio, 128.0);
			expectWithinAbsoluteError<double>(player.getPosition(), cursor / 512.0, 1.0e-12);
		}
		expect(frame.sampleRate == 48000.0 && frame.inputDelta == 16 && frame.outputDelta == 16);
		expectEquals(frame.inputPosition, std::round(193.0 / ratio) + frame.outputPosition);

		player.setWindowType(0.0);
		player.setOverlap(0.0);
		player.setInputHopSize(-0.5);
		player.setPosition(193.0 / 512.0);
		check(0, 32);
		expectEquals(frame.inputPosition, std::round(193.0 / ratio) - 32.0);
		check(-64, 64);
		player.setInputHopSize(0.0);
		check(-96, 64);
		check(-96, 64);
		expectEquals(frame.inputDelta, 0.0);

		player.getCurrentSample().sampleRate = -1.0;
		float l = 1.0f, r = 1.0f;
		float* channels[] = { &l, &r };
		Types::ProcessData<2> data(channels, 1);
		player.process(data);
		expect(l == 0.0f && r == 0.0f);
		player.getCurrentSample().sampleRate = 0.0;
		player.setPosition(193.0 / 512.0);
		player.process(data);
		expectWithinAbsoluteError<float>(l, audio.getSample(0, 193), 2.0e-6f);
		player.setExternalData({}, 0);
	}
}

/** Setup: A 64-sample rectangular window, four overlapping frames and two constant source regions.
 *  Scenario: Scrub inside a host callback and while draining a hop, then hold and return to Playback.
 *  Expected: Centred windows, signed displacements, uninterrupted overlap and no child resets during scrubs.
 */
void SnexFFTTest::testManualPosition()
{
	if (!shouldRunTest("manual-position"))
		return;

	struct Probe
	{
		scriptnode::parameter::data* positionParam = nullptr;
		Types::FFTInfo info;
		int resets = 0;
		bool valid = true;
		void reset() { ++resets; }
		void setFFTInfo(const Types::FFTInfo& frame) { info = frame; }
		void process(Types::ProcessDataDyn& data)
		{
			if (positionParam == nullptr)
				return;
			const int i = info.frameIndex;
			valid &= info.inputPosition == (i == 4 ? 160.0 : 32.0);
			valid &= info.inputDelta == (i == 4 ? 128.0 : i == 5 ? -128.0 : 0.0);
			valid &= info.outputPosition == (i - 3) * 16.0 && info.outputDelta == (i == 0 ? 0.0 : 16.0);
			valid &= std::abs(data[0][0] - (i == 4 ? 0.75f : 0.25f)) < 1.0e-6f;
			if (i == 3)
				positionParam->callback.call(0.75);
		}
	};

	using Player = scriptnode::wrap::fft_player<FFTTestNode<Probe>>;
	for (int ratio : { 1, 2 })
	{
		hise::MultiChannelAudioBuffer source;
		juce::AudioBuffer<float> audio(1, 256 * ratio);
		for (int i = 0; i < audio.getNumSamples(); ++i)
			audio.setSample(0, i, i < 128 * ratio ? 0.25f : 0.75f);
		source.loadBuffer(audio, 48000.0 * ratio, {});
		Player player;
		scriptnode::ParameterDataList params;
		player.createParameters(params);
		auto& mode = params.getReference(8);
		expect(mode.info.getId() == "PositionMode" && mode.info.defaultValue == 0);
		expect(mode.getParameterNames().toStringArray() == juce::StringArray { "Playback", "Manual" });
		mode.callback.call(1.0);
		player.setPosition(0.25);
		player.setInputHopSize(-2.0);
		player.setFFTSize(Player::FFTSize::S64);
		player.setWindowType(0.0);
		{
			hise::SimpleReadWriteLock::ScopedWriteLock write(source.getDataLock());
			player.setExternalData(ExternalData(&source, 0), 0);
		}
		player.prepare({ 48000.0, 64, 1 });
		player.reset();
		auto& probe = player.getWrappedObject();
		probe.positionParam = &params.getReference(4);
		const int resets = probe.resets;
		int total = 0;
		auto render = [&](int count)
		{
			float samples[64] = {};
			float* ptr = samples;
			Types::ProcessData<1> data(&ptr, count);
			player.process(data);
			for (int i = 0; i < count; ++i, ++total)
			{
				const float expected = total >= 16 && total < 80 ? 0.375f : 0.25f;
				expectWithinAbsoluteError<float>(samples[i], expected, 2.0e-6f);
			}
		};
		render(17);
		expectEquals(player.getPosition(), 0.75);
		player.setParameter<4>(0.25);
		render(15);
		expectEquals(probe.info.frameIndex, 4);
		render(64);
		expect(probe.valid && probe.info.frameIndex == 8 && probe.resets == resets);
		expectEquals(player.getPosition(), 0.25);
		probe.positionParam = nullptr;
		player.setInputHopSize(1.0);
		player.setPositionMode(Player::PositionMode::Playback);
		render(1);
		expectEquals(player.getPosition(), 65.0 / 256.0);
		expectEquals(probe.resets, resets + 1);
	}
}

/** Setup: Two voices share XYZ items with differing lengths, channel counts, roots and rates.
 *  Scenario: Trigger by note, velocity and round robin, including unmapped notes and retriggers.
 *  Expected: Each voice reads its own zone at unity speed and a miss discards pending audio.
 */
void SnexFFTTest::testXYZSelection()
{
	if (!shouldRunTest("external-xyz"))
		return;

	using Buffer = hise::MultiChannelAudioBuffer;
	Buffer source;
	auto& zones = source.getXYZItems();
	auto add = [&](int key, juce::Range<int> velocity, int group, int length, int channels, float level)
	{
		Buffer::XYZItem item;
		item.keyRange = { key, key + 1 };
		item.veloRange = velocity;
		item.rrGroup = group;
		item.root = 60;
		item.data = new Buffer::SampleReference();
		item.data->sampleRate = channels == 1 ? 44100.0 : 48000.0;
		item.data->loopRange = { 2, length - 1 };
		item.data->buffer.setSize(channels, length);
		for (int c = 0; c < channels; ++c)
			juce::FloatVectorOperations::fill(item.data->buffer.getWritePointer(c), c ? -level : level, length);
		zones.add(item);
	};
	add(60, { 0, 64 }, 1, 11, 1, 0.125f);
	add(60, { 64, 128 }, 1, 77, 2, 0.25f);
	add(72, { 0, 128 }, 1, 103, 2, 0.5f);
	add(72, { 0, 128 }, 2, 117, 2, 0.75f);

	// Supply the same descriptor as an XYZ provider without loading a sample map from disk.
	ExternalData ed;
	ed.obj = &source;
	ed.dataType = ExternalData::DataType::AudioFile;
	ed.isXYZAudioData = 1;
	ed.data = zones.begin();
	ed.numSamples = zones.size();
	ed.numChannels = 1;
	ed.sampleRate = 44100.0;

	using Player = scriptnode::wrap::fft_player<FFTIdentity>;
	static_assert(std::is_same_v<Player::ObjectType, Player>);
	static_assert(std::is_base_of_v<scriptnode::data::base, Player>);
	static_assert(!std::is_base_of_v<scriptnode::data::base, scriptnode::wrap::fft<FFTIdentity>>);
	static_assert(scriptnode::prototypes::check::setExternalData<Player>::value);
	static_assert(!scriptnode::prototypes::check::setExternalData<scriptnode::wrap::fft<FFTIdentity>>::value);
	Player a, b;
	for (auto* p : { &a, &b })
	{
		p->setFFTSize(Player::FFTSize::S128);
		p->prepare({ 48000.0, 64, 2 });
		{
			hise::SimpleReadWriteLock::ScopedWriteLock write(source.getDataLock());
			p->setExternalData(ed, 0);
		}
		p->reset();
		expect(p->getCurrentSample().isEmpty());
	}

	auto check = [&](Player& p, float left, float right, int valid = 9)
	{
		float l[9], r[9];
		float* ptrs[] = { l, r };
		for (auto* ptr : ptrs)
			juce::FloatVectorOperations::fill(ptr, 99.0f, 9);
		Types::ProcessDataDyn data(ptrs, 9, 2);
		p.process(data);
		for (int i = 0; i < 9; ++i)
		{
			expectWithinAbsoluteError<float>(l[i], i < valid ? left : 0.0f, 2.0e-6f);
			expectWithinAbsoluteError<float>(r[i], i < valid ? right : 0.0f, 2.0e-6f);
		}
	};

	using Event = hise::HiseEvent;
	Event soft(Event::Type::NoteOn, 60, 32), loud(Event::Type::NoteOn, 60, 96);
	Event off(Event::Type::NoteOff, 60, 0);
	Event high(Event::Type::NoteOn, 60, 96), miss(Event::Type::NoteOn, 61, 96);
	high.setTransposeAmount(12);
	check(a, 0.0f, 0.0f);
	a.handleHiseEvent(soft);
	b.handleHiseEvent(high);
	const auto& selected = std::as_const(b).getCurrentSample();
	expectEquals(a.getCurrentSample().data[0].size(), 11);
	expectEquals(selected.data[0].size(), 103);
	expectEquals(selected.sampleRate, 48000.0);
	expectEquals(selected.getPitchFactor(), 2.0);
	expect(selected.loopRange[0] == 2 && selected.loopRange[1] == 102);
	check(a, 0.125f, 0.125f);
	expectWithinAbsoluteError<double>(a.getPosition(), 9.0 * 44100.0 / 48000.0 / 11.0, 1.0e-12);
	check(b, 0.5f, -0.5f);
	expectEquals(b.getPosition(), 9.0 / 103.0);
	a.handleHiseEvent(off);
	// Eleven source samples at 44.1 kHz occupy twelve output samples at 48 kHz.
	check(a, 0.125f, 0.125f, 3);
	a.handleHiseEvent(loud);
	check(a, 0.25f, -0.25f);
	b.getCurrentSample().roundRobin = 2;
	b.handleHiseEvent(high);
	check(b, 0.75f, -0.75f);
	b.reset();
	check(b, 0.0f, 0.0f);
	b.handleHiseEvent(high);
	check(b, 0.75f, -0.75f);
	b.handleHiseEvent(miss);
	expect(selected.isEmpty() && selected.loopRange[0] == 0 && selected.loopRange[1] == 0);
	expectEquals(selected.sampleRate, 0.0);
	check(b, 0.0f, 0.0f);
	check(a, 0.25f, -0.25f);
	{
		hise::SimpleReadWriteLock::ScopedWriteLock write(source.getDataLock());
		a.setExternalData(ed, 0);
	}
	check(a, 0.0f, 0.0f);
}

struct FFTTestGain
{
	SN_GET_SELF_AS_OBJECT(FFTTestGain);
	SN_EMPTY_PREPARE;
	SN_EMPTY_RESET;

	enum class Parameters { Gain };
	void setGain(double value) { gain = (float)value; }
	DEFINE_PARAMETERS { DEF_PARAMETER(Gain, FFTTestGain); }
	void createParameters(scriptnode::ParameterDataList& list)
	{
		scriptnode::parameter::data p("Gain");
		p.setParameterCallbackWithIndex<FFTTestGain, 0>(this);
		list.add(p);
	}

	template <class Data> void process(Data& data)
	{
		for (int c = 0; c < data.getNumChannels(); ++c)
			data[c] *= gain;
	}

	float gain = 1.0f;
};

/** Setup: A one-sample host block, a spectral probe and registered wrapper controls.
 *  Scenario: Edit settings after prepare, including duplicate and temporarily invalid settings.
 *  Expected: Rebuild only on valid changes, always from host specs, with mode-specific contention fallback.
 */
void SnexFFTTest::testReconfiguration()
{
	if (!shouldRunTest("reconfiguration"))
		return;

	struct Probe
	{
		int prepares = 0, resets = 0;
		Types::PrepareSpecs specs;
		void prepare(Types::PrepareSpecs ps) { specs = ps; ++prepares; }
		void reset() { ++resets; }
		void process(Types::ProcessDataDyn&) {}
	};

	scriptnode::wrap::fft<FFTTestNode<Probe>> node;
	auto& probe = node.getWrappedObject();
	scriptnode::ParameterDataList list;
	node.createParameters(list);
	node.prepare({ 44100.0, 1, 2 });
	for (auto& p : list)
		p.init();
	expectEquals(probe.prepares, 1);
	expectEquals(probe.specs.blockSize, 1025);
	const auto windows = list[1].getParameterNames().toStringArray();
	expectEquals(windows.size(), 8);
	expectEquals(windows[3], String("Hann"));
	expectEquals(windows[7], String("Periodic Hann"));
	expectEquals(list[3].getParameterNames().toStringArray().size(), 4);
	list.getReference(0).callback.call(1);
	expectEquals(node.getLatency(), 64);
	list.getReference(2).callback.call(0.0);
	expectEquals(probe.prepares, 2);
	list.getReference(1).callback.call(0);
	list.getReference(3).callback.call(0);
	expectEquals(probe.prepares, 4);
	expectEquals(probe.resets, 3);
	expectEquals(node.getHopSize(), 64);
	expect(probe.specs == Types::PrepareSpecs { 44100.0, 33, 4 });

	auto check = [this](auto& wrapper, float expected)
	{
		wrapper.prepare({ 48000.0, 1, 1 });
		float sample = 0.5f;
		float* ptr = &sample;
		Types::ProcessData<1> data(&ptr, 1);
		{
			hise::SimpleReadWriteLock::ScopedMultiWriteLock lock(wrapper.configurationLock);
			std::thread render([&] { wrapper.process(data); });
			render.join();
		}
		expectEquals(sample, expected);
	};
	struct Effect : scriptnode::wrap::fft<FFTIdentity> { using fft_base::configurationLock; } effect;
	struct Synth : scriptnode::wrap::fft_synthesiser<FFTIdentity> { using fft_base::configurationLock; } synth;
	check(effect, 0.5f);
	check(synth, 0.0f);
}

/** Setup: An FFT around a fixed-channel wrapper around a parameterised gain node.
 *  Scenario: Configure the FFT and connect a parameter to the innermost processor.
 *  Expected: The two accessors retain distinct types and the connected gain affects the spectrum.
 */
void SnexFFTTest::testWrapperAccess()
{
	if (!shouldRunTest("wrapper-access"))
		return;

	using Wrapper = scriptnode::wrap::fft<scriptnode::wrap::fix<2, FFTTestGain>>;
	static_assert(std::is_same_v<Wrapper::ObjectType, Wrapper>);
	static_assert(std::is_same_v<Wrapper::WrappedObjectType, FFTTestGain>);
	Wrapper node;
	node.setParameter<Wrapper::Parameters::FFTSize>(Wrapper::FFTSize::S1024);
	node.setParameter<Wrapper::Parameters::Overlap>(0.75);
	expectEquals(node.getFFTSize(), 1024);
	expectEquals(node.getHopSize(), 256);
	node.getObject().setDataFormat(Wrapper::DataFormat::Complex);
	node.getObject().setFFTSize(Wrapper::FFTSize::S128);
	node.getWrappedObject().setGain(0.75);
	const auto& view = node;
	expectEquals(view.getObject().getFFTSize(), 128);
	expectEquals(view.getWrappedObject().gain, 0.75f);

	scriptnode::ParameterDataList parameters;
	node.createParameters(parameters);
	expectEquals(parameters.size(), 5);
	if (parameters.size() == 5)
	{
		auto& child = parameters.getReference(4);
		expect(child.info.index == 4 && child.info.getId() == "Gain");
		child.callback.call(0.5);
		expectEquals(node.getWrappedObject().gain, 0.5f);
	}
	scriptnode::parameter::plain<Wrapper, 4> forwarded;
	forwarded.connect<0>(node);
	forwarded.call(0.625);
	expectEquals(node.getWrappedObject().gain, 0.625f);
	scriptnode::wrap::fft_player<FFTTestGain> player;
	player.setParameter<9>(0.375);
	expectEquals(player.getWrappedObject().gain, 0.375f);
	scriptnode::wrap::fft_synthesiser<FFTTestGain> synth;
	synth.setParameter<5>(0.875);
	expectEquals(synth.getWrappedObject().gain, 0.875f);

	scriptnode::parameter::plain<FFTTestGain, 0> gain;
	gain.connect<0>(node.getWrappedObject());
	gain.call(0.25);
	node.prepare({ 48000.0, 256, 1 });
	float samples[256] = { 1.0f };
	float* channel = samples;
	Types::ProcessDataDyn data(&channel, 256, 1);
	node.process(data);
	expectWithinAbsoluteError<float>(samples[128], 0.25f, 1.0e-6f);
}

/** Setup: Stereo analyser with a destructive spectral callback, including Hann with no overlap.
 *  Scenario: Split a constant signal across windows, then reset part way through a frame.
 *  Expected: Exact dry signal, correct completed-window cadence and no delayed output.
 */
void SnexFFTTest::testAnalysis()
{
	if (!shouldRunTest("analysis-passthrough"))
		return;

	struct Analyse
	{
		int count = 0;
		float left = 0.0f, right = 0.0f;
		void reset() { count = 0; }
		void process(Types::ProcessDataDyn& d)
		{
			++count;
			left = d[0][0];
			right = d[2][0];
			for (int c = 0; c < d.getNumChannels(); ++c)
				juce::FloatVectorOperations::fill(d[c].begin(), -99.0f, d.getNumSamples());
		}
	};

	scriptnode::wrap::fft_analyser<FFTTestNode<Analyse>> node;
	auto& analyser = node.getWrappedObject();
	node.setDataFormat(decltype(node)::DataFormat::NormalisedComplex);
	node.setFFTSize(decltype(node)::FFTSize::S256);
	for (double overlap : { 0.0, 0.75 })
	{
		node.setOverlap(overlap);
		node.prepare({ 48000.0, 541, 2 });
		expectEquals(node.getLatency(), 0);
		for (int run = 0; run < 2; ++run)
		{
			node.reset();
			int total = 0;
			for (int length : { 1, 63, 192, 541 })
			{
				juce::AudioBuffer<float> signal(2, length);
				juce::FloatVectorOperations::fill(signal.getWritePointer(0), 0.375f, length);
				juce::FloatVectorOperations::fill(signal.getWritePointer(1), -0.5f, length);
				juce::AudioBuffer<float> dry;
				dry.makeCopyOf(signal);
				Types::ProcessData<2> data(signal.getArrayOfWritePointers(), length);
				node.process(data);
				total += length;
				expectEquals(analyser.count, total / node.getHopSize());
				for (int c = 0; c < 2; ++c)
					expect(std::memcmp(signal.getReadPointer(c), dry.getReadPointer(c), length * sizeof(float)) == 0);
				if (total >= 256)
				{
					expectWithinAbsoluteError<float>(analyser.left, 0.375f, 1.0e-6f);
					expectWithinAbsoluteError<float>(analyser.right, -0.5f, 1.0e-6f);
				}
			}
		}
	}
}

/** Setup: Generate a phase-continuous tone on the left and DC plus Nyquist on the right.
 *  Scenario: Render arbitrary blocks and a non-divisor hop, then reset to an empty generator.
 *  Expected: Correct levels from sample zero, cleared spectra, no input leakage or extra callbacks.
 */
void SnexFFTTest::testSynthesis()
{
	if (!shouldRunTest("synthesis-oscillator"))
		return;

	struct Synth
	{
		Types::FFTInfo info;
		int count = 0;
		bool silent = false, valid = true, normalised = true;
		void reset() { count = 0; }
		void setFFTInfo(const Types::FFTInfo& frame) { info = frame; }
		void process(Types::ProcessDataDyn& d)
		{
			valid &= info.inputDelta == 0.0 && info.inputPosition == 0.0 && info.frameIndex == count;
			valid &= info.outputDelta == (count == 0 ? 0 : info.hopSize);
			++count;
			for (int c = 0; c < d.getNumChannels(); ++c)
				for (auto x : d[c])
					valid &= x == 0.0f;

			if (silent)
				return;

			const auto angle = juce::MathConstants<double>::twoPi * 7 * info.outputPosition / info.fftSize;
			const float tone = normalised ? 0.75f : 0.375f * info.fftSize;
			d[0][7] = tone * (float)std::cos(angle);
			d[1][7] = tone * (float)std::sin(angle);
			d[2][0] = normalised ? 0.25f : 0.25f * info.fftSize;
			const float nyquist = (int)info.outputPosition % 2 == 0 ? 0.125f : -0.125f;
			d[2][info.numBins - 1] = normalised ? nyquist : nyquist * info.fftSize;
		}
	};

	scriptnode::wrap::fft_synthesiser<FFTTestNode<Synth>> node;
	auto& synth = node.getWrappedObject();
	node.setFFTSize(decltype(node)::FFTSize::S256);
	for (double overlap : { 0.75, 0.62 })
	{
		node.setOverlap(overlap);
		for (bool normalise : { true, false })
		{
			using Format = decltype(node)::DataFormat;
			node.setDataFormat(normalise ? Format::NormalisedComplex : Format::Complex);
			synth.normalised = normalise;
			node.prepare({ 48000.0, 513, 2 });
			expectEquals(node.getLatency(), 0);
			for (bool silent : { false, true })
			{
				synth.silent = silent;
				node.reset();
				expectEquals(synth.count, 0);
				int total = 0;
				const int hop = node.getHopSize();
				for (int length : { 1, hop - 1, 513, 63 })
				{
					juce::AudioBuffer<float> signal(2, length);
					for (int c = 0; c < 2; ++c)
						juce::FloatVectorOperations::fill(signal.getWritePointer(c), 42.0f, length);
					Types::ProcessDataDyn data(signal.getArrayOfWritePointers(), length, 2);
					node.process(data);
					for (int i = 0; i < length; ++i, ++total)
					{
						const auto angle = juce::MathConstants<double>::twoPi * 7 * total / 256;
						const auto left = silent ? 0.0 : 0.75 * std::cos(angle);
						const auto right = silent ? 0.0 : ((total & 1) ? 0.125 : 0.375);
						expectWithinAbsoluteError<double>(data[0][i], left, 2.0e-6);
						expectWithinAbsoluteError<double>(data[1][i], right, 2.0e-6);
					}
					expectEquals(synth.count, 255 / hop + (total + hop - 1) / hop);
					expect(synth.valid);
				}
			}
		}
	}
}

/** Setup: Stereo transforms and deterministic input with independent DC and Nyquist components.
 *  Scenario: Compare every exposed bin to a direct DFT, then invert each channel.
 *  Expected: Aligned split planes, negative forward sign, unity round trip.
 */
void SnexFFTTest::testSpectrum()
{
	if (!shouldRunTest("canonical-spectrum"))
		return;

	scriptnode::wrap::fft_detail::RealFFT fft;
	juce::Random random(7123);

	for (int order = 4; order <= 14; ++order)
	{
		const int n = 1 << order;
		fft.prepare(order, 2);
		auto data = fft.spectrum();
		expectEquals(data.getNumSamples(), n / 2 + 1);
		expectEquals(data.getNumChannels(), 4);
		juce::AudioBuffer<float> input(2, n);

		for (int c = 0; c < 2; ++c)
		{
			auto* x = input.getWritePointer(c);
			for (int i = 0; i < n; ++i)
				x[i] = fft.time()[i] = random.nextFloat() + ((i & 1) ? -0.25f : 0.25f);

			fft.forward(c);
		}

		for (int c = 0; c < 2; ++c)
		{
			auto* x = input.getReadPointer(c);
			auto re = data[2 * c];
			auto im = data[2 * c + 1];
			expect(reinterpret_cast<uintptr_t>(re.begin()) % 64 == 0);
			expect(reinterpret_cast<uintptr_t>(im.begin()) % 64 == 0);
			expect(im[0] == 0.0f && im[n / 2] == 0.0f);

			// Check all bins at small sizes and representative bins at large sizes.
			for (int k = 0; k <= n / 2; ++k)
			{
				if (n > 256 && k != 0 && k != 3 && k != n / 2)
					continue;

				double r = 0.0, b = 0.0;
				for (int i = 0; i < n; ++i)
				{
					const auto a = juce::MathConstants<double>::twoPi * i * k / n;
					r += x[i] * std::cos(a);
					b -= x[i] * std::sin(a);
				}

				expectWithinAbsoluteError<double>(re[k], r, n * 2.0e-7);
				expectWithinAbsoluteError<double>(im[k], b, n * 2.0e-7);
			}

			fft.inverse(c);
			float error = 0.0f;
			for (int i = 0; i < n; ++i)
				error = juce::jmax(error, std::abs(x[i] - fft.time()[i]));
			expect(error < 2.0e-6f);
		}
	}
}

/** Setup: Manually populate DC, Nyquist and a sine bin, including invalid endpoint imaginary values.
 *  Scenario: Invert without a preceding forward transform.
 *  Expected: Endpoint imaginary values are ignored and the inverse is normalised by N.
 */
void SnexFFTTest::testInverse()
{
	if (!shouldRunTest("inverse-scaling"))
		return;

	scriptnode::wrap::fft_detail::RealFFT fft;
	fft.prepare(6, 1);
	fft.real(0)[0] = 64.0f;
	fft.real(0)[32] = 16.0f;
	fft.imag(0)[0] = fft.imag(0)[32] = 99.0f;
	fft.imag(0)[1] = -32.0f;
	fft.inverse(0);

	for (int i = 0; i < 64; ++i)
	{
		const double expected = ((i & 1) ? 0.75 : 1.25) + std::sin(juce::MathConstants<double>::twoPi * i / 64);
		expectWithinAbsoluteError<double>(fft.time()[i], expected, 1.0e-6);
	}
}

/** Setup: Default and forced fallback plans.
 *  Scenario: Transform the same noise with each plan.
 *  Expected: Equivalent positive spectra, including the endpoints.
 */
void SnexFFTTest::testFallback()
{
	if (!shouldRunTest("fallback-parity"))
		return;

	scriptnode::wrap::fft_detail::RealFFT a, b;
	juce::Random rng(478);
	for (int order : { 6, 11, 14 })
	{
		a.prepare(order, 1);
		b.prepare(order, 1, true);
		for (int i = 0; i < (1 << order); ++i)
			a.time()[i] = b.time()[i] = rng.nextFloat() - 0.5f;
		a.forward(0);
		b.forward(0);
		for (int k = 0; k < a.getNumBins(); ++k)
		{
			expectWithinAbsoluteError<float>(a.real(0)[k], b.real(0)[k], 0.0001f);
			expectWithinAbsoluteError<float>(a.imag(0)[k], b.imag(0)[k], 0.0001f);
		}
	}
}

/** Setup: Stereo identity and gain without an FFTInfo callback.
 *  Scenario: Repartition a render across resets, using fractional overlap and very large blocks.
 *  Expected: Exact N-sample latency, including the first and last samples and no stale overlap.
 */
void SnexFFTTest::testInplace()
{
	if (!shouldRunTest("inplace-reconstruction"))
		return;

	struct Gain
	{
		void process(Types::ProcessDataDyn& d)
		{
			for (int i = 2; i < 4; ++i)
				d[i] *= 0.5f;
		}
	};

	scriptnode::wrap::fft<FFTTestNode<Gain>> node;
	constexpr int n = 256;
	constexpr int samples = 2431;
	juce::AudioBuffer<float> source(2, samples + n);
	source.clear();
	juce::Random rng(93);
	for (int c = 0; c < 2; ++c)
		for (int i = 0; i < samples; ++i)
			source.setSample(c, i, rng.nextFloat() * 2.0f - 1.0f);
	source.setSample(0, 0, 1.0f);

	node.setFFTSize(decltype(node)::FFTSize::S256);
	for (bool normalise : { true, false })
	{
		using Format = decltype(node)::DataFormat;
		node.setDataFormat(normalise ? Format::NormalisedComplex : Format::Complex);
		for (double overlap : { 0.75, 0.61, 0.0 })
		{
			node.setWindowType(overlap == 0.0 ? 0 : 3);
			node.setOverlap(overlap);
			node.prepare({ 48000.0, 1024, 2 });
			expectEquals(node.getLatency(), n);
			for (int blockSize : { 1, 63, 512, 1024 })
			{
				node.reset();
				juce::AudioBuffer<float> audio;
				audio.makeCopyOf(source);
				for (int i = 0; i < samples + n; i += blockSize)
				{
					float* channels[] = { audio.getWritePointer(0, i), audio.getWritePointer(1, i) };
					Types::ProcessData<2> data(channels, juce::jmin(blockSize, samples + n - i));
					node.process(data);
				}

				for (int c = 0; c < 2; ++c)
				{
					float error = 0.0f;
					for (int i = 0; i < samples + n; ++i)
					{
						float ref = i < n ? 0.0f : source.getSample(c, i - n) * (c == 0 ? 1.0f : 0.5f);
						error = juce::jmax(error, std::abs(audio.getSample(c, i) - ref));
					}
					expect(error < 2.0e-6f);
				}
			}
		}
	}
}

/** Setup: DC, Nyquist and a bin-centred cosine processed together.
 *  Scenario: Observe frame zero and the first complete window with both scaling settings.
 *  Expected: Window origins, setup and amplitudes match the public spectral contract.
 */
void SnexFFTTest::testLevels()
{
	if (!shouldRunTest("spectral-levels"))
		return;

	struct Probe
	{
		Types::PrepareSpecs specs;
		Types::FFTInfo info;
		int count = 0;
		bool valid = true;
		float dc = 0, tone = 0, nyquist = 0;
		void prepare(Types::PrepareSpecs ps) { specs = ps; }
		void reset() { count = 0; }
		void setFFTInfo(const Types::FFTInfo& frame) { info = frame; }
		void process(Types::ProcessDataDyn& d)
		{
			const int hop = info.fftSize / 4;
			valid &= info.frameIndex == count && info.inputPosition == (count - 3) * hop;
			valid &= info.inputPosition == info.outputPosition && info.hopSize == hop;
			valid &= info.inputDelta == info.outputDelta && info.inputDelta == (count ? hop : 0);
			valid &= info.sampleRate == specs.sampleRate && info.numBins == d.getNumSamples();
			++count;
			dc = d[0][0];
			tone = d[0][16];
			nyquist = d[0][info.numBins - 1];
		}
	};

	scriptnode::wrap::fft<FFTTestNode<Probe>> node;
	using Size = decltype(node)::FFTSize;
	for (auto size : { Size::S256, Size::S2048 })
	{
		node.setFFTSize(size);
		const int n = node.getFFTSize();
		for (int window : { 0, 3 })
		{
			node.setWindowType(window);
			for (bool normalise : { true, false })
			{
				using Format = decltype(node)::DataFormat;
				node.setDataFormat(normalise ? Format::NormalisedComplex : Format::Complex);
				node.prepare({ 48000.0, n, 1 });
				node.reset();
				juce::AudioBuffer<float> signal(1, n);
				for (int i = 0; i < n; ++i)
				{
					auto a = juce::MathConstants<double>::twoPi * 16 * i / n;
					signal.setSample(0, i, ((i & 1) ? 0.125f : 0.375f) + 0.5f * (float)std::cos(a));
				}
				auto* p = signal.getWritePointer(0);
				Types::ProcessDataDyn data(&p, n, 1);
				node.process(data);
				auto& probe = node.getWrappedObject();
				expect(probe.valid && probe.specs.numChannels == 2 && probe.specs.blockSize == n / 2 + 1);
				expectEquals(probe.count, 4);
				const float scale = normalise ? 1.0f : (window == 0 ? (float)n : (n - 1) * 0.5f);
				expectWithinAbsoluteError<float>(probe.dc / scale, 0.25f, 0.0001f);
				expectWithinAbsoluteError<float>(probe.nyquist / scale, 0.125f, 0.0001f);
				expectWithinAbsoluteError<float>(probe.tone / scale, normalise ? 0.5f : 0.25f, 0.0001f);
			}
		}
	}
}

/** Setup: A sine plus negative DC and Nyquist, rectangular 64-point frames.
 *  Scenario: Inspect and attenuate bins in all formats, starting with the implicit default.
 *  Expected: Correct phase sign, endpoint scaling and reconstruction without scaling angles.
 */
void SnexFFTTest::testFormats()
{
	if (!shouldRunTest("data-formats"))
		return;

	struct Gain
	{
		bool polar = true;
		float x = 0, y = 0, dc = 0, nyquist = 0;
		void process(Types::ProcessDataDyn& d)
		{
			x = d[0][5];
			y = d[1][5];
			dc = d[0][0];
			nyquist = d[0][32];
			d[0] *= 0.5f;
			if (!polar)
				d[1] *= 0.5f;
		}
	};

	for (int index : { 3, 0, 1, 2 })
	{
		scriptnode::wrap::fft<FFTTestNode<Gain>> node;
		node.setFFTSize(decltype(node)::FFTSize::S64);
		node.setOverlap(0.0);
		node.setWindowType(0.0);
		if (index != 3)
			node.setDataFormat(index);
		auto& gain = node.getWrappedObject();
		gain.polar = index == 1 || index == 3;
		node.prepare({ 48000.0, 64, 1 });
		float samples[64], reference[64];
		float* ptr = samples;
		for (int i = 0; i < 64; ++i)
		{
			const float tone = 0.5f * (float)std::sin(juce::MathConstants<double>::twoPi * 5 * i / 64);
			reference[i] = samples[i] = tone - 0.25f + ((i & 1) ? 0.125f : -0.125f);
		}
		Types::ProcessDataDyn data(&ptr, 64, 1);
		node.process(data);
		const float scale = index >= 2 ? 1.0f : 64.0f;
		const float tone = index >= 2 ? 0.5f : 16.0f;
		expectWithinAbsoluteError<float>(gain.dc, scale * (gain.polar ? 0.25f : -0.25f), 1.0e-5f);
		expectWithinAbsoluteError<float>(gain.nyquist, scale * (gain.polar ? 0.125f : -0.125f), 1.0e-5f);
		expectWithinAbsoluteError<float>(gain.x, gain.polar ? tone : 0.0f, 1.0e-5f);
		expectWithinAbsoluteError<float>(gain.y, gain.polar ? -juce::MathConstants<float>::halfPi : -tone, 1.0e-5f);
		node.process(data);
		for (int i = 0; i < 64; ++i)
			expectWithinAbsoluteError<float>(samples[i], reference[i] * 0.5f, 1.0e-6f);
	}
}
}
