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
 *   which also must be licenced for commercial applications:
 *
 *   http://www.juce.com
 *
 *   ===========================================================================
 */

#pragma once

namespace scriptnode { using namespace juce;


namespace prototypes
{
	using namespace snex;
	using namespace Types;

	typedef void(*prepare)(void*, PrepareSpecs*);
	typedef void(*reset)(void*);
	typedef void(*setParameter)(void*, double);
	typedef void(*handleHiseEvent)(void*, HiseEvent*);
	typedef void(*initialise)(void*, ObjectWithValueTree*);
	typedef void(*destruct)(void*);
	typedef int(*handleModulation)(void*, double*);
	typedef void(*setExternalData)(void*, const ExternalData*, int);
    typedef void(*connectRuntimeTarget)(void*, bool, const runtime_target::connection&);

	template <typename ProcessDataType> using process = void(*)(void*, ProcessDataType*);
	template <typename FrameDataType> using processFrame = void(*)(void*, FrameDataType*);

	namespace check
	{
		template <typename T> class setFFTInfo
		{
			typedef char one; struct two { char x[2]; };
			template <typename C> static one test(decltype(&C::setFFTInfo));
			template <typename C> static two test(...);
		public:
			enum { value = sizeof(test<T>(0)) == sizeof(char) };
		};

		template <typename T> class setExternalData
		{
			typedef char one; struct two { char x[2]; };
			template <typename C> static one test(decltype(&C::setExternalData));
			template <typename C> static two test(...);
		public:
			enum { value = sizeof(test<T>(0)) == sizeof(char) };
		};

		template <typename T> class initialise
		{
			typedef char one; struct two { char x[2]; };
			template <typename C> static one test(decltype(&C::initialise));
			template <typename C> static two test(...);
		public:
			enum { value = sizeof(test<T>(0)) == sizeof(char) };
		};

		template <typename T> class processSample
		{
			typedef char one; struct two { char x[2]; };
			template <typename C> static one test(decltype(&C::processSample));
			template <typename C> static two test(...);
		public:
			enum { value = sizeof(test<T>(0)) == sizeof(char) };
		};

		template <typename T> class isPolyphonic
		{
			typedef char one; struct two { char x[2]; };
			template <typename C> static one test(decltype(&C::isPolyphonic));
			template <typename C> static two test(...);
		public:
			enum { value = sizeof(test<T>(0)) == sizeof(char) };
		};

		template <typename T> class isSuspendedOnSilence
		{
			typedef char one; struct two { char x[2]; };
			template <typename C> static one test(decltype(&C::isSuspendedOnSilence));
			template <typename C> static two test(...);
		public:
			enum { value = sizeof(test<T>(0)) == sizeof(char) };
		};

		template <typename T> class hasTail
		{
			typedef char one; struct two { char x[2]; };
			template <typename C> static one test(decltype(&C::hasTail));
			template <typename C> static two test(...);
		public:
			enum { value = sizeof(test<T>(0)) == sizeof(char) };
		};

		template <typename T> class createParameters
		{
			typedef char one; struct two { char x[2]; };
			template <typename C> static one test(decltype(&C::createParameters));
			template <typename C> static two test(...);
		public:
			enum { value = sizeof(test<T>(0)) == sizeof(char) };
		};

		template <typename T> class createExternalModulationInfo
		{
			typedef char one; struct two { char x[2]; };
			template <typename C> static one test(decltype(&C::createExternalModulationInfo));
			template <typename C> static two test(...);
		public:
			enum { value = sizeof(test<T>(0)) == sizeof(char) };
		};

		template <typename T> class prepare
		{
			typedef char one; struct two { char x[2]; };
			template <typename C> static one test(decltype(&C::prepare));
			template <typename C> static two test(...);
		public:
			enum { value = sizeof(test<T>(0)) == sizeof(char) };
		};
    
        template <typename T> class process
        {
            typedef char one; struct two { char x[2]; };
            template <typename C> static one test(decltype(&C::process));
            template <typename C> static two test(...);
        public:
            enum { value = sizeof(test<T>(0)) == sizeof(char) };
        };

		template <typename T, typename PD = void> class processWithArgs
		{
			typedef char one;
			struct two { char x[2]; };

			template <typename C>
			static one test(decltype(
				static_cast<void (C::*)(PD&)>(&C::process)
				));

			template <typename C>
			static two test(...);

		public:
			enum { value = sizeof(test<T>(0)) == sizeof(one) };
		};

		template <typename T> class processWithArgs<T, void>
		{
			typedef char one;
			struct two { char x[2]; };

			template <typename C>
			static one test(decltype(&C::process));

			template <typename C>
			static two test(...);

		public:
			enum { value = sizeof(test<T>(0)) == sizeof(one) };
		};

        template <typename T> class processFrame
        {
            typedef char one; struct two { char x[2]; };
            template <typename C> static one test(decltype(&C::processFrame));
            template <typename C> static two test(...);
        public:
            enum { value = sizeof(test<T>(0)) == sizeof(char) };
        };

		template <typename T, typename Span = void> class processFrameWithArgs
		{
			typedef char one;
			struct two { char x[2]; };

			template <typename C>
			static one test(decltype(
				static_cast<void (C::*)(Span&)>(&C::processFrame)
				));

			template <typename C>
			static two test(...);

		public:
			enum { value = sizeof(test<T>(0)) == sizeof(one) };
		};

		template <typename T> class processFrameWithArgs<T, void>
		{
			typedef char one;
			struct two { char x[2]; };

			template <typename C>
			static one test(decltype(&C::processFrame));

			template <typename C>
			static two test(...);

		public:
			enum { value = sizeof(test<T>(0)) == sizeof(one) };
		};
    
		template <typename T> class reset
		{
			typedef char one; struct two { char x[2]; };
			template <typename C> static one test(decltype(&C::reset));
			template <typename C> static two test(...);
		public:
			enum { value = sizeof(test<T>(0)) == sizeof(char) };
		};
    
        template <typename T> class connectToRuntimeTarget
        {
            typedef char one; struct two { char x[2]; };
            template <typename C> static one test(decltype(&C::connectToRuntimeTarget));
            template <typename C> static two test(...);
        public:
            enum { value = sizeof(test<T>(0)) == sizeof(char) };
        };

		template <typename T> class getDescription
		{
			typedef char one; struct two { char x[2]; };
			template <typename C> static one test(decltype(&C::getDescription));
			template <typename C> static two test(...);
		public:
			enum { value = sizeof(test<T>(0)) == sizeof(char) };
		};

		template <typename T> class getDefaultValue
		{
			typedef char one; struct two { char x[2]; };
			template <typename C> static one test(decltype(&C::getDefaultValue));
			template <typename C> static two test(...);
		public:
			enum { value = sizeof(test<T>(0)) == sizeof(char) };
		};

		template <typename T> class isNormalisedModulation
		{
			typedef char one; struct two { char x[2]; };
			template <typename C> static one test(decltype(&C::isNormalisedModulation));
			template <typename C> static two test(...);
		public:
			enum { value = sizeof(test<T>(0)) == sizeof(char) };
		};

		template <typename T> class handleHiseEvent
		{
			typedef char one; struct two { char x[2]; };
			template <typename C> static one test(decltype(&C::handleHiseEvent));
			template <typename C> static two test(...);
		public:
			enum { value = sizeof(test<T>(0)) == sizeof(char) };
		};

		template <typename T> class handleModulation
		{
			typedef char one; struct two { char x[2]; };
			template <typename C> static one test(decltype(&C::handleModulation));
			template <typename C> static two test(...);
		public:
			enum { value = sizeof(test<T>(0)) == sizeof(char) };
		};

		template <typename T> class getFixChannelAmount
		{
			typedef char one; struct two { char x[2]; };
			template <typename C> static one test(decltype(&C::getFixChannelAmount));
			template <typename C> static two test(...);
		public:
			enum { value = sizeof(test<T>(0)) == sizeof(char) };
		};

		template <typename T> class isProcessingHiseEvent
		{
			typedef char one; struct two { char x[2]; };
			template <typename C> static one test(decltype(&C::isProcessingHiseEvent));
			template <typename C> static two test(...);
		public:
			enum { value = sizeof(test<T>(0)) == sizeof(char) };
		};
	}

	template <typename T> struct static_wrappers
	{
		static T* create(void* obj) { return new (obj)T(); };
		static void destruct(void* obj) { static_cast<T*>(obj)->~T(); }

		static void prepare(void* obj, PrepareSpecs* ps)
		{
#if THROW_SCRIPTNODE_ERRORS
			static_cast<T*>(obj)->prepare(*ps);
#else
			prepareForDll(obj, ps);
#endif
		}

		static void prepareForDll(void* obj, PrepareSpecs* ps) noexcept
		{
			try
			{
				static_cast<T*>(obj)->prepare(*ps);
			}
			catch (const scriptnode::Error& e)
			{
				ps->reportError(e.error, e.expected, e.actual);
			}
			catch (...)
			{
				// Third-party nodes must not unwind across the project DLL boundary.
				ps->reportError(scriptnode::Error::InitialisationError, 0, 0);
			}
		}

		template <typename PD> static void process(void* obj, PD* data) { static_cast<T*>(obj)->process(*data); }
		template <typename PD> static void process_ref(void* obj, PD& data) { static_cast<T*>(obj)->process(data); }
		template <typename FD> static void processFrame(void* obj, FD* data) { static_cast<T*>(obj)->processFrame(*data); }
		template <typename FD> static void processFrame_ref(void* obj, FD& data) { static_cast<T*>(obj)->processFrame(data); }
		static void reset(void* obj) { static_cast<T*>(obj)->reset(); }
		static void handleHiseEvent(void* obj, HiseEvent* e) { static_cast<T*>(obj)->handleHiseEvent(*e); };
		static void initialise(void* obj, ObjectWithValueTree* n) { static_cast<T*>(obj)->initialise(n); };
		static int handleModulation(void* obj, double* modValue) { return (int)static_cast<T*>(obj)->handleModulation(*modValue); }
		static void setExternalData(void* obj, const ExternalData* d, int index) { static_cast<T*>(obj)->setExternalData(*d, index); }
        
        static void connectToRuntimeTarget(void* obj, bool add, const runtime_target::connection& c) { static_cast<T*>(obj)->connectToRuntimeTarget(add, c); }
	};

	struct noop
	{
		static void prepare(void* obj, PrepareSpecs* ps) { ignoreUnused(obj, ps); }
		template <typename ProcessDataType> static void process(void* obj, ProcessDataType* data) { ignoreUnused(obj, data); }
		template <typename FrameDataType> static void processFrame(void* obj, FrameDataType* data) { ignoreUnused(obj, data); };
		static void reset(void* obj) { ignoreUnused(obj); }
		static void handleHiseEvent(void* obj, HiseEvent* e) { ignoreUnused(obj, e); };
		static void initialise(void* obj, ObjectWithValueTree* n) { ignoreUnused(obj, n); };
		static int handleModulation(void* obj, double* modValue) { ignoreUnused(obj, modValue); return 0; }
		static void setExternalData(void* obj, const ExternalData* d, int index) { ignoreUnused(obj, d, index); }
	};
}





} 
