/* ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2016 Christoph Hart
*
*   HISE is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option any later version.
*
*   HISE is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
*
*   Commercial licences for using HISE in an closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licencing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licenced for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/


namespace snex {
namespace interpreter {

namespace nodes {
struct Function;
}

struct Statement::Helpers
{
	static void annotateType(UriLocationTree& d, const jit::TypeInfo& type)
	{
		DynamicObject::Ptr ti = new DynamicObject();

		if (type.isComplexType())
			ti->setProperty("type", type.getComplexType().get());
		else
			ti->setProperty("type", Types::Helpers::getTypeName(type.getType()));

		ti->setProperty("isConst", type.isConst());
		ti->setProperty("isRef", type.isRef());
		ti->setProperty("isStatic", type.isStatic());
		ti->setProperty("label", type.toString());

		d.data->setProperty("typeInfo", ti.get());
	}

	static UriLocation createUriLocation(UriLocationBuilder::Ptr builder, const ValueTree& v)
	{
		return builder->createLocation((int)v[AstIds::charIndex]);
	}

	static NamespacedIdentifier getNamespacedIdentifier(const ValueTree& astNode, const Identifier& id)
	{
		return NamespacedIdentifier::fromString(astNode[id].toString());
	}

	static jit::Symbol getSymbol(Factory& f, const ValueTree& astNode, const Identifier& id = Identifier())
	{
		auto idToUse = id.isValid() ? id : AstIds::Symbol;
		auto symbolString = astNode[idToUse].toString();
		TypeParserBase p(symbolString, true, f.typeLibrary);
		jit::Symbol s;
		s.typeInfo = p.getTypeInfo();
		s.id = p.parseNamespacedIdentifier();
		return s;
	}

	static ComplexType* getObjectType(Factory& f, const ValueTree& astNode)
	{
		auto ti = getType(f, astNode, AstIds::ObjectType);

		if (ti.isComplexType())
			return ti.getComplexType().get();

		return nullptr;
	}

	static bool isNativeTypeReference(Factory& f, const ValueTree& v)
	{
		auto t = getType(f, v);
		return !t.isComplexType() && t.isRef();
	}

	static TypeInfo getType(Factory& f, const ValueTree& astNode, const Identifier& id = Identifier())
	{
		auto idToUse = id.isValid() ? id : AstIds::Type;
		auto typeString = astNode[idToUse].toString();

		if (typeString.isEmpty())
			return TypeInfo();

		TypeParserBase p(typeString, true, f.typeLibrary);
		return p.getTypeInfo();
	}

	static FunctionData getFunctionData(Factory& f, const ValueTree& astNode)
	{
		auto signature = astNode[AstIds::Signature].toString();
		TypeParserBase p(signature, true, f.typeLibrary);
		return p.parseFunctionData();
	}

	static MemoryBlock getInitData(const ValueTree& v)
	{
		MemoryBlock mb;
		mb.fromBase64Encoding(v[AstIds::InitValuesB64].toString());
		return mb;
	}

	static Expression::ExprPtr getChildExpression(Statement* parent, int childIndex)
	{
		if (auto cn = parent->childStatements[childIndex])
			return cn->getTyped<Expression>();

		return nullptr;
	}

	
};

#define INLINER(Class, method) { #Class "::" #method, Class::method }
#define INLINER_NC(Class, C, method) { #Class "<" #C ">::" #method, Class<C>::method }
#define INLINER_16CH(Class, method) INLINER_NC(Class, 1, method), INLINER_NC(Class, 2, method), \
									INLINER_NC(Class, 3, method), INLINER_NC(Class, 4, method)

#define SNEX_GETTER(ClassName, C) static snex::Types::ClassName<C>& get(const Args& a) { return a.template getTypedObject<snex::Types::ClassName<C>>(); }

#define CASE(O, TYPE, func) case Ops::O: return func<Types::ID::TYPE, Ops::O>;
#define ALL_CASES(TYPE) CASE(ADD, TYPE, opFunction); \
						CASE(SUB, TYPE, opFunction); \
						CASE(MUL, TYPE, opFunction); \
						CASE(DIV, TYPE, opFunction); \
						CASE(EQ_, TYPE, opFunction); \
						CASE(NEQ, TYPE, opFunction); \
						CASE(GT_, TYPE, opFunction); \
						CASE(GET, TYPE, opFunction); \
						CASE(LT_, TYPE, opFunction); \
						CASE(LET, TYPE, opFunction); \
						CASE(AND, TYPE, opFunction); \
						CASE(OR_, TYPE, opFunction); \
						CASE(NEG, TYPE, opFunction); 

#define INTEGER_CASES(TYPE)	CASE(MOD, TYPE, opFunctionInt); \
							CASE(BO_, TYPE, opFunctionInt); \
							CASE(BA_, TYPE, opFunctionInt); 

struct Statement::OpFunctions
{
	struct Inliners
	{
		struct Args
		{
			Args(Statement& s_) :
				s(s_)
			{};
			
			void fillElementData(const TypeInfo& ot)
			{
				if (auto ar = ot.getTypedIfComplexType<ArrayTypeBase>())
				{
					auto et = ar->getElementType();
					elementSize = et.getRequiredByteSizeNonZero();
					elementAlignment = et.getRequiredAlignment();

					if (auto sp = ot.getTypedIfComplexType<SpanType>())
						elementSize = sp->getNumElements();
				}
				if (auto st = ot.getTypedIfComplexType<StructType>())
				{
					if (st->id.id == Identifier("PolyData"))
					{
						auto tl = st->getTemplateInstanceParameters();
						elementSize = tl[0].type.getRequiredByteSizeNonZero();
						numElements = tl[1].constant;

						auto ph = st->getCompiler()->getGlobalScope().getPolyHandler();

						polyphonyEnabled = numElements > 1 &&
							ph->isEnabled();
					}
				}
			}

			void throwRuntimeError(const String& error) const
			{
				s.throwRuntimeError(error);
			}

			int getIndexArg(int argsId, int upperLimit) const
			{
				auto index = getTypedArgument<int>(argsId);

				if (!isPositiveAndBelow(index, upperLimit))
					s.throwRuntimeError("out of bounds: " + String(index) + " - maxIndex: " + String(upperLimit - 1));

				return index;
			}

			template <typename T> T& getTypedObject() const
			{
				jassert(args[0].getType() == Types::ID::Pointer);
				jassert(argTypePtrs[0] != nullptr);
				if (args[0].getDataPointer() == nullptr)
					throwRuntimeError("null inliner receiver");

				return *reinterpret_cast<T*>(args[0].getDataPointer());
			}

			template <typename T> T getTypedArgument(int index) const
			{
				static constexpr Types::ID TID = Types::Helpers::getTypeFromTypeId<T>();

				if (!isPositiveAndBelow(index, getNumArgs()))
					s.throwRuntimeError("invalid arg index " + String(index));

				if (TID != args[index].getType())
					s.throwRuntimeError("invalid type");
				
				return args[index].toType<TID>();
			}

			int getNumArgs() const 
			{ 
				jassert(args.size() == argTypePtrs.size());
				return args.size(); 
			}

			template <typename T> VariableStorage copyToReturnData(const T& obj) const
			{
				int NumBytesRequired = sizeof(obj);

				if (preallocatedReturnData.begin() == nullptr || preallocatedReturnData.size() < NumBytesRequired)
					throwRuntimeError("missing inliner return storage");

				memcpy(preallocatedReturnData.begin(), &obj, NumBytesRequired);
				return VariableStorage(preallocatedReturnData.begin());
			}

			Statement& s;

			dyn<uint8> preallocatedReturnData;
			dyn<VariableStorage> args;
			dyn<ComplexType*> argTypePtrs;

			// additional data used by some subscript / loop inliners
			size_t elementSize = 0;
			size_t elementAlignment = 0;
			size_t numElements = 0;
			bool polyphonyEnabled = false;
		};

		struct ArgContainer
		{
			heap<uint8> returnData;
			std::vector<VariableStorage> args;
			std::vector<ComplexType*> argTypes;

			void fillArgs(Args& a)
			{
				a.preallocatedReturnData = { returnData.begin(), (size_t)returnData.size() };
				a.args = { args.data(), args.size() };
				a.argTypePtrs = { argTypes.data(), argTypes.size() };
			}

			void allocateReturnType(const Expression& e)
			{
				auto ti = e.getTypeInfo();

				if (ti.isComplexType() && !ti.isRef())
				{
					auto numBytes = ti.getRequiredByteSize();
					// pad to 16 byte boundary
					numBytes += (16 - (numBytes % 16));
					returnData.setSize(numBytes);
				}
			}
		};

		typedef VariableStorage(*Prototype)(const Args&);

		struct HeapMethods
		{
			static VariableStorage size(const Args& a) { return a.getTypedObject<Types::HeapStorage>().size_; }
			static VariableStorage isEmpty(const Args& a)
			{
				return (int)(a.getTypedObject<Types::HeapStorage>().size_ == 0);
			}

			static VariableStorage setSize(const Args& a)
			{
				a.getTypedObject<Types::HeapStorage>().trySetSize(a.getTypedArgument<int>(1),
				                                                 a.elementSize, a.elementAlignment);
				return {};
			}

			template <bool To, bool Fixed> static VariableStorage transfer(const Args& a)
			{
				auto& owner = a.getTypedObject<Types::HeapStorage>();
				void* other;
				int count;
				if constexpr (Fixed)
				{
					other = a.getTypedArgument<void*>(1);
					count = (int)a.numElements;
				}
				else
				{
					auto view = Data::readDynView(a.args[1]);
					other = view.data;
					count = view.size;
				}

				if constexpr (To)
					Types::HeapStorage::transfer(other, count, owner.data.get(), owner.size_, (int)a.elementSize);
				else
					Types::HeapStorage::transfer(owner.data.get(), owner.size_, other, count, (int)a.elementSize);
				return {};
			}

			static VariableStorage copySpan(const Args& a)
			{
				auto& owner = a.getTypedObject<Types::HeapStorage>();
				owner.tryMakeCopyOf(a.getTypedArgument<void*>(1), (int)a.numElements,
				                    a.elementSize, a.elementAlignment);
				return {};
			}

			static VariableStorage copyDescriptor(const Args& a)
			{
				auto source = Data::readDynView(a.args[1]);
				a.getTypedObject<Types::HeapStorage>().tryMakeCopyOf(source.data, source.size,
				                                                    a.elementSize, a.elementAlignment);
				return {};
			}
		};

		struct dyn
		{
			static VariableStorage referTo(const Args& a)
			{
				auto source = Data::readDynView(a.args[1]);
				return bindView(a, source.data, source.size);
			}

			static VariableStorage referToSpan(const Args& a)
			{
				return bindView(a, a.getTypedArgument<void*>(1), (int)a.numElements);
			}

			static VariableStorage bindView(const Args& a, void* sourceData, int totalSize)
			{
				auto size = a.getTypedArgument<int>(2);
				auto offset = a.getTypedArgument<int>(3);

				if (size == -1)
					size = totalSize;

				if (size < 0 || offset < 0 || offset > totalSize || size > totalSize - offset)
					a.throwRuntimeError("illegal dyn referTo size or offset");

				auto& destination = asBlock(a);

				if (size == 0)
					destination.referToNothing();
				else
				{
					if (sourceData == nullptr)
						a.throwRuntimeError("null dyn referTo source");

					auto data = reinterpret_cast<uint8*>(sourceData) + (size_t)offset * a.elementSize;
					destination.referToRawData(reinterpret_cast<float*>(data), size);
				}

				return a.copyToReturnData(destination);
			}

			static VariableStorage size(const Args& a)
			{
				jassert(a.getNumArgs() == 1);
				return asBlock(a).size();
			}

		private:

			static block& asBlock(const Args& a)
			{
				if (a.args[0].getDataPointer() == nullptr)
					a.throwRuntimeError("null dyn receiver");

				return *static_cast<block*>(a.args[0].getDataPointer());
			}
		};

		struct PolyData
		{
			// The 64-bit PolyData header reserves 16 bytes before the element array.
			static constexpr size_t kVoicePtrOffset = 0;
			static constexpr size_t kLastVoiceIndexOffset = 8;
			static constexpr size_t kDataOffset = 16;

			static VariableStorage prepare(const Args& a)
			{
				auto obj = static_cast<uint8*>(a.getTypedArgument<void*>(0));
				auto specs = static_cast<snex::Types::PrepareSpecs*>(a.getTypedArgument<void*>(1));
				if (obj == nullptr || specs == nullptr)
					a.throwRuntimeError("null PolyData prepare argument");

				*reinterpret_cast<snex::Types::PolyHandler**>(obj + kVoicePtrOffset) = specs->voiceIndex;
				return {};
			}

			static VariableStorage begin(const Args& a)
			{
				auto obj = static_cast<uint8*>(a.getTypedArgument<void*>(0));
				if (obj == nullptr)
					a.throwRuntimeError("null PolyData receiver");

				auto data = obj + kDataOffset;

				if (a.polyphonyEnabled)
				{
					auto ph = *reinterpret_cast<snex::Types::PolyHandler**>(obj + kVoicePtrOffset);
					auto index = ph != nullptr ? ph->getVoiceIndex() : -1;
					*reinterpret_cast<int*>(obj + kLastVoiceIndexOffset) = index;
					data += (size_t)jmax(0, index) * a.elementSize;
				}

				return VariableStorage(data);
			}

			static VariableStorage size(const Args& a)
			{
				if (!a.polyphonyEnabled)
					return 1;

				auto obj = static_cast<uint8*>(a.getTypedArgument<void*>(0));
				if (obj == nullptr)
					a.throwRuntimeError("null PolyData receiver");

				auto index = *reinterpret_cast<int*>(obj + kLastVoiceIndexOffset);
				return index == -1 ? (int)a.numElements : 1;
			}

			static VariableStorage get(const Args& a) { return begin(a); }
		};

		struct ProcessDataDyn
		{
			static VariableStorage getNumSamples(const Args& a) { return get(a).getNumSamples(); }
			static VariableStorage getNumChannels(const Args& a) { return get(a).getNumChannels(); }
			static VariableStorage subscript(const Args& a)
			{
				auto& data = get(a);
				return data[a.getIndexArg(1, data.getNumChannels())];
			}
			static VariableStorage toChannelData(const Args& a)
			{
				auto ptr = a.getTypedArgument<void*>(1);
				return get(a).toChannelData(ChannelPtr::fromRawPointer(ptr));
			}
			static VariableStorage toEventData(const Args& a)
			{
				auto d = get(a).toEventData();
				return block(reinterpret_cast<float*>(d.begin()), d.size());
			}
			static VariableStorage begin(const Args& a) { return get(a).begin(); }
			static VariableStorage size(const Args& a) { return get(a).getNumChannels(); }

		private:
			static Types::ProcessDataDyn& get(const Args& a)
			{
				return a.getTypedObject<Types::ProcessDataDyn>();
			}
		};

		template <int C> struct FrameProcessor
		{
			static VariableStorage next(const Args& a) { return get(a).next(); }
			static VariableStorage subscript(const Args& a) { return &get(a)[a.getIndexArg(1, C)]; }
			static VariableStorage begin(const Args& a) { return get(a).begin(); }
			static VariableStorage size(const Args& a) { return C; }

		private:

			SNEX_GETTER(FrameProcessor, C);
		};

		template <int C> struct ProcessData
		{
			static VariableStorage getNumSamples(const Args& a) { return get(a).getNumSamples(); }
			static VariableStorage getNumChannels(const Args& a) { return get(a).getNumChannels(); }
			static VariableStorage toFrameData(const Args& a) { return a.copyToReturnData(get(a).toFrameData()); }
			static VariableStorage subscript(const Args& a) { return get(a)[a.getIndexArg(1, C)]; }

			static VariableStorage toChannelData(const Args& a) 
			{ 
				auto ptr = a.getTypedArgument<void*>(1);
				return get(a).toChannelData(ChannelPtr::fromRawPointer(ptr));
			}

			static VariableStorage toEventData(const Args& a)
			{
				auto d = get(a).toEventData();

				if(d.begin() != nullptr)
					return block(reinterpret_cast<float*>(d.begin()), d.size());

				return block();
			}

			static VariableStorage begin(const Args& a) { return get(a).begin(); }
			static VariableStorage size(const Args& a) { return C; }

		private:

			SNEX_GETTER(ProcessData, C);
		};


		static Prototype getInliner(Factory& f, const ValueTree& v)
		{
			if (auto objectType = Helpers::getObjectType(f, v))
			{
				auto fData = Helpers::getFunctionData(f, v);
				auto pid = OpFunctions::getInlinerPrototypeId(objectType, fData.id);
				return getInliner(pid);
			}

			return nullptr;
		}

		static Prototype getInliner(ComplexType* typePtr, jit::FunctionClass::SpecialSymbols ss)
		{
			if (auto st = dynamic_cast<StructType*>(typePtr))
			{
				jit::FunctionClass::Ptr fc = st->getFunctionClass();
				auto id = jit::FunctionClass::getSpecialSymbol(st->id, ss);
				auto pId = OpFunctions::getInlinerPrototypeId(st, st->id.getChildId(id));
				return OpFunctions::Inliners::getInliner(pId);
			}

			return nullptr;
		}

		static Prototype getInliner(const String& s)
		{
			static const std::map<String, Prototype> inlinerMap{
				{ "heap::size", HeapMethods::size },
				{ "heap::isEmpty", HeapMethods::isEmpty },
				{ "heap::setSize", HeapMethods::setSize },
				{ "heap::makeCopyOf", HeapMethods::copyDescriptor },
				{ "heap::copyFrom", HeapMethods::transfer<false, false> },
				{ "heap::copyTo", HeapMethods::transfer<true, false> },
				INLINER(dyn, size),
				INLINER(dyn, referTo),
				INLINER(PolyData, prepare),
				INLINER(PolyData, get),
				INLINER(PolyData, begin),
				INLINER(PolyData, size),
				INLINER_16CH(ProcessData, subscript),
				INLINER(ProcessDataDyn, subscript),
				INLINER(ProcessDataDyn, getNumSamples),
				INLINER(ProcessDataDyn, getNumChannels),
				INLINER(ProcessDataDyn, begin),
				INLINER(ProcessDataDyn, size),
				INLINER(ProcessDataDyn, toChannelData),
				INLINER(ProcessDataDyn, toEventData),
				INLINER_16CH(ProcessData, getNumSamples),
				INLINER_16CH(ProcessData, toFrameData),
				INLINER_16CH(ProcessData, getNumChannels),
				INLINER_16CH(ProcessData, begin),
				INLINER_16CH(ProcessData, size),
				INLINER_16CH(ProcessData, toChannelData),
				INLINER_16CH(ProcessData, toEventData),
				INLINER_16CH(FrameProcessor, next),
				INLINER_16CH(FrameProcessor, subscript),
				INLINER_16CH(FrameProcessor, begin),
				INLINER_16CH(FrameProcessor, size),
			};

			if (inlinerMap.find(s) != inlinerMap.end())
				return inlinerMap.at(s);

			return nullptr;
		}
	};

	struct BinaryOp
	{
		using OpType = juce_wchar;

		enum class Ops: OpType
		{
			ADD = '+', // +
			SUB = '-', // -
			MUL = '*', // *
			DIV = '/', // /
			SET = '=', // =
			NEG = '!', // !
			MOD = '%', // %
			EQ_ = 'e', // ==
			NEQ = 'q', // !=
			GT_ = 'G', // >
			GET = 'g', // >=
			LT_ = 'L', // <
			LET = 'l', // <=
			AND = 'A', // &&
			BA_ = 'a', // &
			OR_ = 'O', // ||
			BO_ = 'o', // |
			unknown = 0
		};

		static Ops getFromString(const String& opType)
		{
			static const std::map<String, Ops> map({
			{ "+", Ops::ADD },
			{ "-", Ops::SUB },
			{ "*", Ops::MUL },
			{ "/", Ops::DIV },
			{ "=", Ops::SET },
			{ "!", Ops::NEG },
			{ "%", Ops::MOD },
			{ "==", Ops::EQ_ },
			{ "!=", Ops::NEQ },
			{ ">", Ops::GT_ },
			{ ">=", Ops::GET },
			{ "<", Ops::LT_ },
			{ "<=", Ops::LET },
			{ "&&", Ops::AND },
			{ "&", Ops::BA_ },
			{ "||", Ops::OR_ },
			{ "|", Ops::BO_ }
			});
			
			if (map.find(opType) != map.end())
				return map.at(opType);

			jassertfalse;
			return Ops::unknown;
		}

		typedef VariableStorage(*Function)(const VariableStorage&, const VariableStorage&);

		static Ops getOpType(const ValueTree& astNode, const Identifier& id = Identifier())
		{
			auto idToUse = id.isValid() ? id : AstIds::OpType;
			auto opString = astNode[idToUse].toString();
			return getFromString(opString.getCharPointer().getAddress());
		}

		static Function getFunctionPtr(const TypeInfo& t, Ops opMode)
		{
			if (opMode == Ops::SET)
				return nullptr;

			auto opType = t.getType();
							
			if (opType == Types::ID::Pointer)
			{
				if (opMode == Ops::EQ_) return opFunction<Types::ID::Pointer, Ops::EQ_>;
				if (opMode == Ops::NEQ) return opFunction<Types::ID::Pointer, Ops::NEQ>;
			}
			if (opType == Types::ID::Integer) { switch (opMode) { ALL_CASES(Integer); INTEGER_CASES(Integer); }}
			if (opType == Types::ID::Double) { switch (opMode) { ALL_CASES(Double); }}
			if (opType == Types::ID::Float)  { switch (opMode) { ALL_CASES(Float);  }}

			jassertfalse;
			return nullptr;
		}

		static Function getVectorFunctionPtr(Ops opMode, Types::ID floatType, bool scalar)
		{
			return getVectorOpInternal<float>(opMode, scalar);
		}

	private:

		template <typename FloatType> static Function getVectorOpInternal(Ops opMode, bool scalar)
		{
			if (scalar)
			{
				switch (opMode)
				{
				case Ops::MUL: return vOpFunction<true, FloatType, Ops::MUL>;
				case Ops::ADD: return vOpFunction<true, FloatType, Ops::ADD>;
				case Ops::SUB: return vOpFunction<true, FloatType, Ops::SUB>;
				case Ops::SET: return vOpFunction<true, FloatType, Ops::SET>;
				case Ops::DIV: return vOpFunction<true, FloatType, Ops::DIV>;
				default:	   jassertfalse; return nullptr;
				}
			}
			else
			{
				switch (opMode)
				{
				case Ops::MUL: return vOpFunction<false, FloatType, Ops::MUL>;
				case Ops::ADD: return vOpFunction<false, FloatType, Ops::ADD>;
				case Ops::SUB: return vOpFunction<false, FloatType, Ops::SUB>;
				case Ops::SET: return vOpFunction<false, FloatType, Ops::SET>;
				case Ops::DIV: return vOpFunction<false, FloatType, Ops::DIV>;
				default:	   jassertfalse; return nullptr;
				}
			}
		}

		template <bool Scalar, typename FloatType, Ops OpType> static VariableStorage vOpFunction(const VariableStorage& src, const VariableStorage& value)
		{
			static constexpr Types::ID FID = Types::Helpers::getTypeFromTypeId<FloatType>();

			auto bl = src.toBlock();

			if (bl.size() > 0 && bl.begin() == nullptr)
			{
				Scope::ScopeError e;
				e.errorMessage = "null vector data";
				throw e;
			}

			if constexpr (Scalar)
			{
				auto v = value.toType<FID>();

				switch (OpType)
				{
				case Ops::MUL: FloatVectorOperations::multiply(bl.begin(), v, bl.size()); break;
				case Ops::ADD: FloatVectorOperations::add(bl.begin(), v, bl.size()); break;
				case Ops::SUB: FloatVectorOperations::add(bl.begin(), FloatType(-1) * v, bl.size()); break;
				case Ops::SET: FloatVectorOperations::fill(bl.begin(), v, bl.size()); break;
				case Ops::DIV: FloatVectorOperations::multiply(bl.begin(), FloatType(1) / v, bl.size()); break;
				default:	   jassertfalse; return VariableStorage();
				}
			}
			else
			{
				auto vb = value.toBlock();

				if (vb.size() < bl.size() || (bl.size() > 0 && vb.begin() == nullptr))
				{
					Scope::ScopeError e;
					e.errorMessage = "vector source too small or null";
					throw e;
				}

				switch (OpType)
				{
				case Ops::MUL: FloatVectorOperations::multiply(bl.begin(), vb.begin(), bl.size()); break;
				case Ops::ADD: FloatVectorOperations::add(bl.begin(), vb.begin(), bl.size()); break;
				case Ops::SUB: FloatVectorOperations::subtract(bl.begin(), vb.begin(), bl.size()); break;
				case Ops::SET: FloatVectorOperations::copy(bl.begin(), vb.begin(), bl.size()); break;
				case Ops::DIV: 
				default:	   jassertfalse; return VariableStorage();
				}
			}

			return src;
		}

		template <Types::ID T, Ops OpType> static VariableStorage opFunctionInt(const VariableStorage& v1, const VariableStorage& v2)
		{
			if constexpr (OpType == Ops::MOD)
			{
				const auto lhs = v1.toInt();
				const auto rhs = v2.toInt();
				if (rhs == 0 || (lhs == std::numeric_limits<int>::min() && rhs == -1))
				{
					Scope::ScopeError e;
					e.errorMessage = "invalid integer remainder";
					throw e;
				}

				return VariableStorage(lhs % rhs);
			}
			if constexpr (OpType == Ops::BA_) return VariableStorage((int)v1 &  (int)v2);
			if constexpr (OpType == Ops::BO_) return VariableStorage((int)v1 |  (int)v2);

			jassertfalse;
			return VariableStorage(0);
		}

		template <Types::ID T, Ops OpType> static VariableStorage opFunction(const VariableStorage& v1, const VariableStorage& v2)
		{
			if constexpr (OpType == Ops::ADD) return VariableStorage(v1.toType<T>() +  v2.toType<T>());
			if constexpr (OpType == Ops::SUB) return VariableStorage(v1.toType<T>() -  v2.toType<T>());
			if constexpr (OpType == Ops::MUL) return VariableStorage(v1.toType<T>() *  v2.toType<T>());
			if constexpr (OpType == Ops::DIV)
			{
				if constexpr (T == Types::ID::Integer)
				{
					const auto lhs = v1.toInt();
					const auto rhs = v2.toInt();
					if (rhs == 0 || (lhs == std::numeric_limits<int>::min() && rhs == -1))
					{
						Scope::ScopeError e;
						e.errorMessage = "invalid integer division";
						throw e;
					}
				}

				return VariableStorage(v1.toType<T>() / v2.toType<T>());
			}
			if constexpr (OpType == Ops::EQ_) return VariableStorage(v1.toType<T>() == v2.toType<T>());
			if constexpr (OpType == Ops::NEQ) return VariableStorage(v1.toType<T>() != v2.toType<T>());
			if constexpr (OpType == Ops::GT_) return VariableStorage(v1.toType<T>() >  v2.toType<T>());
			if constexpr (OpType == Ops::GET) return VariableStorage(v1.toType<T>() >= v2.toType<T>());
			if constexpr (OpType == Ops::LT_) return VariableStorage(v1.toType<T>() <  v2.toType<T>());
			if constexpr (OpType == Ops::LET) return VariableStorage(v1.toType<T>() <= v2.toType<T>());
			
			if constexpr (OpType == Ops::NEG) return VariableStorage(v1.toInt() != 0);
			if constexpr (OpType == Ops::AND) return VariableStorage(v1.toInt() && v2.toInt());
			if constexpr (OpType == Ops::OR_) return VariableStorage(v1.toInt() || v2.toInt());

			jassertfalse;
			return VariableStorage(T, var(0));
		}
	};

	struct Cast
	{
		typedef VariableStorage(*Function)(const VariableStorage&);

		Function static getFunctionPtr(const TypeInfo& t)
		{
			switch (t.getType())
			{
			case Types::ID::Integer: return castStatic<Types::ID::Integer>;
			case Types::ID::Double:  return castStatic<Types::ID::Double>;
			case Types::ID::Float:   return castStatic<Types::ID::Float>;
			default:				 jassertfalse; return {};
			}
		}

	private:

		template <Types::ID TargetType> static VariableStorage castStatic(const VariableStorage& source)
		{
			return VariableStorage(source.template toType<TargetType>());
		}
	};

	struct Data
	{
		struct DynView
		{
			void* data = nullptr;
			int size = 0;
		};

		static DynView readDynView(const VariableStorage& value)
		{
			// Block and Pointer values both expose the dyn view header through getDataPointer().
			auto* header = static_cast<const uint8*>(value.getDataPointer());
			if (header == nullptr)
			{
				Scope::ScopeError e;
				e.errorMessage = "null dyn view";
				throw e;
			}

			DynView view;
			memcpy(&view.data, header + offsetof(block, data), sizeof(view.data));
			memcpy(&view.size, header + offsetof(block, size_), sizeof(view.size));

			if (view.size < 0 || (view.size > 0 && view.data == nullptr))
			{
				Scope::ScopeError e;
				e.errorMessage = "invalid dyn view";
				throw e;
			}

			return view;
		}

		using Functions = std::pair<Scope::ReadFunction, Scope::WriteFunction>;

		static Functions getFunctionPtr(const TypeInfo& t)
		{
			Functions f;

			switch (t.getType())
			{
			case Types::ID::Integer:
				f.first = readStatic<int>;
				f.second = writeStatic<int>;
				break;
			case Types::ID::Float:
				f.first = readStatic<float>;
				f.second = writeStatic<float>;
				break;
			case Types::ID::Double:
				f.first = readStatic<double>;
				f.second = writeStatic<double>;
				break;
			case Types::ID::Pointer:
				f.first = readStatic<void*>;
				f.second = writeStatic<void*>;
				break;
			default:
				jassertfalse;
			}

			return f;
		}

		static Scope::ReadFunction getReadFunction(Factory& f, const ValueTree& v)
		{
			auto rt = Helpers::getType(f, v);
			return rt.isRef() ? readPointerValue : nullptr;
		}

		static void checkAddress(Scope::LValue d)
		{
			if (d.first == nullptr)
			{
				Scope::ScopeError e;
				e.errorMessage = "reading/writing nullptr";
				throw e;
			}
		}

		static VariableStorage readPointerValue(Scope::LValue d)
		{
			checkAddress(d);
			auto ptr = reinterpret_cast<uint8*>(d.first) + d.second;
			return VariableStorage(*reinterpret_cast<void**>(ptr));
		}

		template <typename T> static VariableStorage readStatic(Scope::LValue d)
		{
			checkAddress(d);
			auto [data, offset] = d;
			auto ptr = reinterpret_cast<uint8*>(data) + offset;

			if constexpr (std::is_same<void*, T>())
				return VariableStorage(reinterpret_cast<void*>(ptr));
			else
				return VariableStorage(*reinterpret_cast<T*>(ptr));
		}

		template <typename T> static void writeStatic(Scope::LValue d, const VariableStorage& value)
		{
			checkAddress(d);
			auto [data, offset] = d;
			static constexpr auto TID = Types::Helpers::getTypeFromTypeId<T>();

			auto ptr = reinterpret_cast<uint8*>(data) + offset;

			T v = value.template toType<TID>();
			*reinterpret_cast<T*>(ptr) = v;
		}
	};

	static String getInlinerPrototypeId(jit::ComplexType* typePtr, const NamespacedIdentifier& functionId)
	{
		int first = -1;

		if (auto st = dynamic_cast<ComplexTypeWithTemplateParameters*>(typePtr))
		{
			auto tp = st->getTemplateInstanceParameters()[0];

			if (tp.constantDefined)
				first = tp.constant;
		}

		String sig;

		if (first != -1)
		{
			sig << functionId.getParent().toString();
			sig << "<" << String(first) << ">::";
			sig << functionId.id;
		}
		else
			sig << functionId.toString();

		if (sig.contains("operator[]"))
			sig = sig.replace("operator[]", "subscript");

		return sig;
	}

	static String getSigString(const jit::FunctionData& functionData, bool addThisPointer)
	{
		String sig;

		auto getChar = [](const TypeInfo& t)
		{
			if(t.isRef())
				return 'p';

			switch (t.getType())
			{
			case Types::ID::Void:    return 'v';
			case Types::ID::Integer: return 'i';
			case Types::ID::Float:   return 'f';
			case Types::ID::Double:  return 'd';
			case Types::ID::Pointer: return 'p';
			default:                 return '?';
			}
		};

		sig << getChar(functionData.returnType);

		if (addThisPointer)
			sig << 'p';

		for (const auto& a : functionData.args)
			sig << getChar(a.typeInfo);

		return sig;
	}
};

#undef SNEX_GETTER
#undef INLINER
#undef INLINER_NC
#undef INLINER_16CH

#undef CASE
#undef ALL_CASES
#undef INTEGER_CASES

struct Statement::BlockExecutor
{
	BlockExecutor(Factory& f, Statement& parent_) :
		parent(parent_)
	{
		jassert(dynamic_cast<StatementWithBlockExecutor*>(&parent) != nullptr);

		for (auto c : parent.childStatements)
			locations.push_back(Helpers::createUriLocation(f.locationBuilder, c->astNode));

		auto closeChar = (int)parent.astNode[AstIds::closeCharIndex];
		locations.push_back(parent.locationBuilder->createLocation(closeChar));
	}

	bool applyInstructionMove(Engine& engine, int& index, bool& enteringMovePath)
	{
		if (!engine.isInstructionMoveForCurrentFrame())
			return false;

		if (!engine.redirectInstructionPointer(*this, index))
		{
			if (engine.isInstructionMovePending())
				throw Engine::InstructionMove();

			return false;
		}

		enteringMovePath = engine.isInstructionMovePending();
		return true;
	}

	ResultCode perform(Scope* s, VariableStorage* returnValue)
	{
		auto* engine = s->engine;
		bool enteringMovePath = false;

		for (int i = instructionPointer; i <= parent.childStatements.size();)
		{
			try
			{
				if (!enteringMovePath && engine->isInstructionMovePending() &&
					applyInstructionMove(*engine, i, enteringMovePath))
					continue;

				auto* child = i < parent.childStatements.size()
					? parent.childStatements.getUnchecked(i).get() : &parent;

				if (!enteringMovePath && engine->hasBreakpointChecks() &&
					engine->beforeStatement(child, locations[(size_t)i]) &&
					engine->isInstructionMovePending() && applyInstructionMove(*engine, i, enteringMovePath))
					continue;

				enteringMovePath = false;

				if (i == parent.childStatements.size())
					return ResultCode::ok;

				if (auto r = child->perform(s, returnValue))
					return r;

				++i;
			}
			catch (Engine::InstructionMove&)
			{
				// Unwind to the active block that contains the target, without replaying a block.
				if (engine->redirectInstructionPointer(*this, i))
				{
					enteringMovePath = engine->isInstructionMovePending();
					continue;
				}

				throw;
			}
			catch (Engine::CallError& ne)
			{
				auto callstackLocation = locations[(size_t)i];
				ne.e.callstack.push_back({ ne.callstackId, callstackLocation });
				throw ne.e;
			}
			catch (Scope::ScopeError& e)
			{
				auto ue = UriError::fail(e.toString());
				ue.fillLocation(locations[(size_t)i]);
				throw ue;
			}
		}

		return ResultCode::ok;
	}

	Statement& parent;
	int instructionPointer = 0;
	std::vector<UriLocation> locations;
};


void Statement::resolveDataPointersRecursive(Scope* s)
{
	if (auto def = getTyped<DefinitionBase>())
	{
		if (def->statementScope.get() != nullptr)
			s = def->statementScope.get();
	}

	resolveDataPointers(s);

	for (auto cs : childStatements)
		cs->resolveDataPointersRecursive(s);
}

VariableStorage Statement::throwRuntimeError(const String& errorMessage)
{
	UriError e;
	e.fillLocation(Helpers::createUriLocation(locationBuilder, astNode));
	e.errorType = UriError::ErrorType::Error;
	e.errorMessage = errorMessage;

	if(!e.wasOk())
		throw e;

	return VariableStorage();
}

Scope::Ptr DefinitionBase::findNextParentScope(Statement& statement)
{
	auto s = &statement;

	while (s != nullptr)
	{
		if (auto db = s->getTyped<DefinitionBase>())
		{
			if (db->statementScope != nullptr)
				return db->statementScope;
		}

		s = s->parent;
	}

	return nullptr;
}

Result DefinitionBase::allocateChildStatements(Statement* thisAsStatement, Scope* scopeToUse)
{
	if (auto def = thisAsStatement->getTyped<DefinitionBase>())
	{
		if (auto c = def->createScope(scopeToUse))
		{
			def->statementScope = c;
			scopeToUse = c.get();
		}

		for (auto c : thisAsStatement->childStatements)
		{
			auto ok = allocateChildStatements(c, scopeToUse);

			if (ok.failed())
				c->throwRuntimeError(ok.getErrorMessage());
		}

		auto ok = def->allocateInScope(scopeToUse);

		if(!ok.wasOk())
			thisAsStatement->throwRuntimeError(ok.getErrorMessage());

		// Namespace storage follows the root's ownership choice, including borrowed MIR data.
		if (def->statementScope != nullptr && def->statementScope->scopeType != Scope::ScopeType::Namespace)
			return def->statementScope->finalise();

		return ok;
	}
	else
	{
		for (auto c : thisAsStatement->childStatements)
		{
			auto ok = allocateChildStatements(c, scopeToUse);

			if (ok.failed())
				c->throwRuntimeError(ok.getErrorMessage());
		}
			
		return Result::ok();
	}

	return Result::ok();
}	

UriLocation interpreter::StatementWithBlockExecutor::getLocation(Statement& childStatement)
{
	auto s = &childStatement;

	while (s != nullptr)
	{
		if (auto typed = s->getTyped<StatementWithBlockExecutor>())
		{
			auto be = typed->getBlockExecutor();

			
		}

		s = s->parent;
	}

	return UriLocation();
}

} // namespace interpreter
} // namespace snex
