/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2016 Christoph Hart
*
*   HISE is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option) any later version.
*
*   HISE is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
*
*   Commercial licenses for using HISE in an closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licensing:
*
*   http://www.hise.audio/
*
*   HISE is based on the JUCE library,
*   which must be separately licensed for closed source applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/

#pragma once

namespace scriptnode {
using namespace juce;
using namespace hise;

namespace analyse
{

/** Passive cable target. The test harness owns the setter sequence and reads reports synchronously.
    Only the latest scalar crosses from the processing thread to the live display. */
struct cable_probe : public mothernode, public control::pimpl::no_processing
{
	SN_GET_SELF_AS_OBJECT(cable_probe);
	SN_NODE_ID("cable_probe");
	SN_DESCRIPTION("Displays the latest unscaled cable value without modifying the signal.");

	cable_probe() : control::pimpl::no_processing(getStaticId())
	{
		cppgen::CustomNodeProperties::addUnscaledParameter(getStaticId(), "Value");
	}

	static constexpr bool isProcessingHiseEvent() { return false; }

	struct Report
	{
		double value = 0.0;
		double tolerance = 0.001;
		int testIndex = -1;
		double expected = 0.0;
		uint64 sequence = 0;
	};

	DEFINE_PARAMETERS
	{
		auto& probe = *static_cast<cable_probe*>(obj);
		if constexpr (P == 0)
		{
			probe.latest.store(value, std::memory_order_relaxed);
			probe.tolerance.store(probe.pending.tolerance, std::memory_order_relaxed);
			probe.testIndex.store(probe.pending.testIndex, std::memory_order_relaxed);
			probe.expected.store(probe.pending.expected, std::memory_order_relaxed);
			probe.sequence.fetch_add(1, std::memory_order_relaxed);
		}
		if constexpr (P == 1) probe.pending.tolerance = value;
		if constexpr (P == 2) probe.pending.testIndex = (int)value;
		if constexpr (P == 3) probe.pending.expected = value;
	}
	SN_PARAMETER_MEMBER_FUNCTION;

	void createParameters(ParameterDataList& parameters)
	{
		parameter::data p("Value");
		registerCallback<0>(p);
		parameters.add(std::move(p));
	}

	/** Read only from the synchronous injection thread, never concurrently with setters. */
	Report getLastReport() const
	{
		return { getLatestValue(), tolerance.load(), testIndex.load(), expected.load(), sequence.load() };
	}

	/** Lock-free display read, independent of the test harness. */
	double getLatestValue() const { return latest.load(std::memory_order_relaxed); }

private:
	static_assert(std::atomic<double>::is_always_lock_free);
	std::atomic<double> latest { 0.0 };
	static_assert(std::atomic<int>::is_always_lock_free && std::atomic<uint64>::is_always_lock_free);
	Report pending;
	std::atomic<double> tolerance { 0.001 }, expected { 0.0 };
	std::atomic<int> testIndex { -1 };
	std::atomic<uint64> sequence { 0 };
	JUCE_DECLARE_WEAK_REFERENCEABLE(cable_probe);
};

struct Helpers
{
	struct AnalyserDataProvider: public data::display_buffer_base<true>
	{
		AnalyserDataProvider()
		{
		}

		SimpleRingBuffer::Ptr getRingBuffer() { return dynamic_cast<SimpleRingBuffer*>(externalData.obj); }

		virtual ~AnalyserDataProvider() {};

		template <typename ProcessDataType> void updateBuffer(ProcessDataType& data)
		{
			if (rb != nullptr && rb->isActive())
				rb->write(const_cast<const float**>(data.getRawDataPointers()), data.getNumChannels(), data.getNumSamples());
		}

		PrepareSpecs lastSpecs;

		JUCE_DECLARE_WEAK_REFERENCEABLE(AnalyserDataProvider);
	};

	static Colour getColourBase(int colourId)
	{
		if (colourId == RingBufferComponentBase::ColourId::bgColour)
			return Colour(0xFF333333);
		if (colourId == RingBufferComponentBase::ColourId::fillColour)
			return Colours::white.withAlpha(0.7f);
		if (colourId == RingBufferComponentBase::ColourId::lineColour)
			return Colours::white;

		return Colours::transparentBlack;
	}

	struct FFT: public SimpleRingBuffer::PropertyObject
	{
		static constexpr int PropertyIndex = 3001;

		int getClassIndex() const override { return PropertyIndex; }

		SN_NODE_ID("fft");


		static constexpr int NumChannels = 1;
		
		FFT(SimpleRingBuffer::WriterBase* w) : PropertyObject(w)
		{
			initProperties({
				"BufferLength",
				"WindowType",
				"Overlap",
				"DecibelRange",
				"UsePeakDecay",
				"UseDecibelScale",
				"YGamma",
				"Decay",
				"UseLogarithmicFreqAxis"
			});
		};

		void initProperties(const StringArray& ids)
		{
			for (auto& s : ids)
				properties.add({s, getProperty(s)});
		}

		void initialiseRingBuffer(SimpleRingBuffer* b) override
		{
			PropertyObject::initialiseRingBuffer(b);

			fftBufferSize = getPropertyInternal("BufferLength", 8192);
			refreshFFTSize();

			b->setEnableProfiling("Process FFT buffer");
		}

		RingBufferComponentBase* createComponent();

		Path createPath(Range<int> sampleRange, Range<float> valueRange, Rectangle<float> targetBounds, double) const override;

		void setProperty(const Identifier& id, const var& newValue) override
		{
			auto key = id.toString();

			if (key == "WindowType")
			{
				auto wt = newValue.toString();
				auto types = FFTHelpers::getAvailableWindowTypes();

				for (int i = 0; i < types.size(); i++)
				{
					if (FFTHelpers::getWindowType(types[i]).compare(wt) == 0)
					{
						if (currentWindow != types[i])
						{
							currentWindow = types[i];

							if(buffer != nullptr)
								buffer->getUpdater().sendContentChangeMessage(sendNotificationAsync, -1);

							refreshWindow();
						}
					}
				}
			}
			if(key == "Overlap")
			{
				overlap = jlimit(0.0, 0.875, (double)newValue);
				refreshFFTSize();
			}
			if (key == "DecibelRange")
			{
				if (auto ar = newValue.isArray())
				{
					Range<float> newRange((float)newValue[0], (float)newValue[1]);

					if (newRange != dbRange)
					{
						dbRange = newRange;

						if(buffer != nullptr)
							buffer->getUpdater().sendContentChangeMessage(sendNotificationAsync, -1);
					}
				}

			}
			if (key == "UsePeakDecay")
			{
				usePeakDecay = (bool)newValue;
			}
			if (key == "UseDecibelScale")
			{
				auto shouldUse = (bool)newValue;

				if (useDb != shouldUse)
				{
					useDb = shouldUse;

					if(buffer != nullptr)
						buffer->getUpdater().sendContentChangeMessage(sendNotificationAsync, -1);
				}
			}
			if (key == "YGamma")
			{
				yGamma = jlimit(0.1f, 32.0f, (float)newValue);
			}
			if (key == "Decay")
			{
				decay = jlimit(0.0f, 0.99999f, (float)newValue);
			}
			if (key == "UseLogarithmicFreqAxis")
			{
				auto shouldUseLogX = (bool)newValue;

				if (useLogX != shouldUseLogX)
				{
					useLogX = shouldUseLogX;

					if(buffer != nullptr)
						buffer->getUpdater().sendContentChangeMessage(sendNotificationAsync, -1);
				}
			}
			if ((key == "BufferLength"))
			{
				setPropertyInternal(key, newValue);
				fftBufferSize = (int)newValue;
				refreshFFTSize();
				return;
			}
			
			PropertyObject::setProperty(id, newValue);
		}

		void refreshFFTSize()
		{
			if(buffer == nullptr)
				return;

			if(auto numActual = addOverlap(fftBufferSize))
				buffer->setRingBufferSize(1, numActual);
		}

		var getProperty(const Identifier& id) const override
		{
			if (id.toString() == "BufferLength")
			{
				if (buffer == nullptr)
					return 8192;
				return removeOverlap(buffer->getReadBuffer().getNumSamples());
			}
			if(id.toString() == "Overlap")
				return var(overlap);
			if (id.toString() == "Decay")
			{
				return var(decay);
			}
			if (id.toString() == "YGamma")
			{
				return var(yGamma);
			}
			if (id.toString() == "UsePeakDecay")
			{
				return var(usePeakDecay);
			}
			if (id.toString() == "WindowType")
			{
				return var(FFTHelpers::getWindowType(currentWindow));
			}
			if (id.toString() == "UseLogarithmicFreqAxis")
			{
				return var(useLogX);
			}
			if (id.toString() == "UseDecibelScale")
			{
				return var(useDb);
			}
			if (id.toString() == "DecibelRange")
			{
				Array<var> r;
				r.add(dbRange.getStart());
				r.add(dbRange.getEnd());
				return var(r);
			}

			return PropertyObject::getProperty(id);
		}

		int addOverlap(int bufferSizeWithoutOverlap) const
		{
			jassert(isPowerOfTwo(bufferSizeWithoutOverlap));
			return roundToInt((double)bufferSizeWithoutOverlap * (1.0 + overlap));
		}

		int removeOverlap(int bufferSizeWithOverlap) const
		{
			auto num = roundToInt((double)bufferSizeWithOverlap / (1.0 + overlap));
			jassert(isPowerOfTwo(num));
			return num;
		}

		void resizeBuffers(int requiredSize)
		{
			auto windowSize = removeOverlap(requiredSize);

			if (lastBuffer.getNumSamples() != windowSize)
			{
				lastBuffer.setSize(1, windowSize, true, true, true);
				lastBuffer.clear();
			}

			if (windowBuffer.getNumSamples() / 2 != windowSize)
			{
				windowBuffer.setSize(1, windowSize * 2);
				refreshWindow();
			}
		}

		void refreshWindow()
		{
			if (windowBuffer.getNumSamples() > 0)
			{
				FloatVectorOperations::fill(windowBuffer.getWritePointer(0, 0), 1.0f, windowBuffer.getNumSamples() / 2);
				FFTHelpers::applyWindow(currentWindow, windowBuffer);
			}
		}

		bool validateInt(const Identifier& id, int& desiredSize) const override
		{
			if (id == RingBufferIds::BufferLength)
			{
				auto x = removeOverlap (desiredSize);

				auto capped = jlimit<int>(1024.0, 32768.0, x);
				auto ns = roundToInt(addOverlap(capped));
				
				if (ns != desiredSize)
				{
					desiredSize = ns;
					return true;
				}

				return false;
			}
			if (id == RingBufferIds::NumChannels)
				return SimpleRingBuffer::toFixSize<1>(desiredSize);
			
			return false;
		}

		void transformReadBuffer(AudioSampleBuffer& b) override;

		int currentProfileTrack = 0;

		FFTHelpers::WindowType currentWindow = FFTHelpers::BlackmanHarris;

		bool useLogX = true;
		bool useDb = true;
		Range<float> dbRange = { -100.0f, 0.0 };
		float yGamma = 1.0f;
		float decay = 0.7f;
		float overlap = 0.0f;
		int fftBufferSize = 0;

		mutable AudioSampleBuffer windowBuffer;
		mutable AudioSampleBuffer lastBuffer;

		bool usePeakDecay = false;
	};

	struct Oscilloscope: public SimpleRingBuffer::PropertyObject
	{
		static constexpr int PropertyIndex = 3002;

		int getClassIndex() const override { return PropertyIndex; }

		SN_NODE_ID("oscilloscope");


		void initialiseRingBuffer(SimpleRingBuffer* b) override
		{
			PropertyObject::initialiseRingBuffer(b);

			auto l = (int)getProperty(RingBufferIds::BufferLength);
			auto c = (int)getProperty(RingBufferIds::NumChannels);

			if (l == 0)
				l = 8192;

			if (c == 0)
				c = 1;

			b->setRingBufferSize(c, l);
		}

		Oscilloscope(SimpleRingBuffer::WriterBase* w) : PropertyObject(w)
		{
			setProperty(RingBufferIds::BufferLength, 8192);
			setProperty(RingBufferIds::NumChannels, 1);
		};

		Path createPath(Range<int> sampleRange, Range<float> valueRange, Rectangle<float> targetBounds, double startValue) const override;

		static constexpr int NumChannels = 2;

		RingBufferComponentBase* createComponent() override;

		bool validateInt(const Identifier& id, int& v) const override
		{
			if(id == RingBufferIds::BufferLength)
				return SimpleRingBuffer::withinRange<128, 32768*2>(v);
			if(id == RingBufferIds::NumChannels)
				return SimpleRingBuffer::withinRange<1, 2>(v);

			return false;
		}

	private:

		void drawPath(Path& p, Rectangle<float> bounds, int channelIndex) const;
	};

	struct GonioMeter : public SimpleRingBuffer::PropertyObject
	{
		static constexpr int PropertyIndex = 3003;

		int getClassIndex() const override { return PropertyIndex; }


		SN_NODE_ID("goniometer");

		GonioMeter(SimpleRingBuffer::WriterBase* w) : PropertyObject(w) {};

		static constexpr int NumChannels = 2;

		RingBufferComponentBase* createComponent() override;

		bool validateInt(const Identifier& id, int& v) const override
		{
			if(id == RingBufferIds::BufferLength)
				return SimpleRingBuffer::withinRange<512, 32768>(v);
			if (id == RingBufferIds::NumChannels)
				return SimpleRingBuffer::toFixSize<2>(v);

			return false;
		}
	};

};

template <class T> class analyse_base : public Helpers::AnalyserDataProvider,
				                        public AsyncUpdater
{
public:

	SN_NODE_ID(T::getStaticId());
    SN_GET_SELF_AS_OBJECT(analyse_base);
    
	SN_EMPTY_MOD;
	
	constexpr bool isProcessingHiseEvent() const { return std::is_same<T, Helpers::Oscilloscope>(); }

	analyse_base()
	{
		
	}


	virtual ~analyse_base() {};

	void reset()
	{
		if (rb != nullptr)
			rb->clear();
	}

	void registerPropertyObject(SimpleRingBuffer::Ptr rb) override
	{
		rb->registerPropertyObject<T>();
	}

	void handleHiseEvent(HiseEvent& e)
	{
		if(isProcessingHiseEvent() && rb != nullptr && e.isNoteOn())
		{
			auto sr = rb->getSamplerate();
			auto numSamplesForCycle = 1.0 / e.getFrequency() * sr;
			rb->setMaxLength(numSamplesForCycle);
		}
	}

	void handleAsyncUpdate() override
	{
		rb->setRingBufferSize(2, syncSamples);
	}

	template <typename ProcessDataType> void process(ProcessDataType& data) noexcept
	{
		ProcessData<T::NumChannels> pd(data.getRawDataPointers(), data.getNumSamples());
		updateBuffer(pd);
	}

	template <typename FrameDataType> void processFrame(FrameDataType& data) noexcept
	{
	
	}

	int syncSamples = 0;

	JUCE_DECLARE_WEAK_REFERENCEABLE(analyse_base);
};

template class analyse_base<Helpers::FFT>;
/** @node analyse.fft
 *  Displays the frequency spectrum of the first audio channel without changing the signal.
 *  @callback reset: Clears the samples accumulated in the display buffer.
 *  @tags analyse, fft, spectrum
 *  @see analyse.oscilloscope
 *  @warning The display receives audio blocks, not individual frames.
 */
using fft = analyse_base<Helpers::FFT>;

template class analyse_base<Helpers::Oscilloscope>;
/** @node analyse.oscilloscope
 *  Displays the stereo waveform over time without changing the signal.
 *  @callback handleHiseEvent: Sets the display length to one cycle at the incoming note-on frequency.
 *  @callback reset: Clears the waveform history in the display buffer.
 *  @tags analyse, waveform, oscilloscope, midi
 *  @see analyse.fft
 *  @see analyse.goniometer
 *  @hint Route note events to the analyser to synchronize the display with the played pitch.
 */
using oscilloscope = analyse_base<Helpers::Oscilloscope>;

template class analyse_base<Helpers::GonioMeter>;
/** @node analyse.goniometer
 *  Plots the left and right channels against each other to show stereo correlation.
 *  @callback reset: Clears the stereo samples accumulated in the display buffer.
 *  @tags analyse, stereo, correlation
 *  @see analyse.oscilloscope
 *  @warning The display receives audio blocks, not individual frames.
 */
using goniometer = analyse_base<Helpers::GonioMeter>;


namespace ui
{

struct simple_osc_display : public hise::OscilloscopeBase,
						    public ComponentWithMiddleMouseDrag,
							public ComponentWithDefinedSize
{
	simple_osc_display() = default;

	Colour getColourForAnalyserBase(int colourId) override
	{
		return Helpers::getColourBase(colourId);
	}
	
	Rectangle<int> getFixedBounds() const override { return { 0, 0, 512, 200 }; }

	void paint(Graphics& g) override
	{
		OscilloscopeBase::drawWaveform(g);
	}

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(simple_osc_display);
};


struct simple_fft_display : public hise::FFTDisplayBase,
							public ComponentWithMiddleMouseDrag,
							public ComponentWithDefinedSize
{
	simple_fft_display();

	Colour getColourForAnalyserBase(int colourId) override
	{
		return Helpers::getColourBase(colourId);

	}

	juce::Rectangle<int> getFixedBounds() const override { return { 0, 0, 512, 256 }; }

	double getSamplerate() const override
	{
		if (rb != nullptr)
			return rb->getSamplerate();

		return 44100.0;
	}

	void paint(Graphics& g) override
	{
		g.setColour(Colour(0xFF717171));
		g.drawRect(getLocalBounds(), 1.0f);
		FFTDisplayBase::drawSpectrum(g);
	}

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(simple_fft_display);
};

struct simple_gon_display : public hise::GoniometerBase,
						    public Component,
							public ComponentWithDefinedSize
{
	simple_gon_display() = default;
	
	Colour getColourForAnalyserBase(int colourId) override
	{
		if(useCustomColours)
			return findColour(colourId, false);
		else
			return Helpers::getColourBase(colourId);
	}

	Rectangle<int> getFixedBounds() const override { return { 0, 0, 256, 256 }; }

	void paint(Graphics& g) override
	{
		auto laf = getSpecialLookAndFeel<LookAndFeelMethods>(this);
		laf->drawOscilloscopeBackground(g, *this, getLocalBounds().toFloat());

		GoniometerBase::paintSpacialDots(g);
	}

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(simple_gon_display);
};
	
}

}

}
