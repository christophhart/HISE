namespace hise { using namespace juce;

#if HISE_SHADOW_PARSER_ENABLED
std::pair<var, DiagnosticBase::DiagnosticResult> HiseJavascriptEngine::RootObject::FunctionObject::invokeShadowParse(const Scope& s, const var::NativeFunctionArgs& args, Strictness lv) const
{
	std::pair<var, DiagnosticBase::DiagnosticResult> rv;

	if (auto sp = s.getShadowParser())
	{
		Range<int> r;

		if (auto bl = dynamic_cast<BlockStatement*>(body.get()))
			r = bl->getBlockCharIndexRange();

		auto scopeType = DiagnosticBase::CallScope::Unsafe;

		ObjectTypeMap::TypeScope ts(*sp, r, lv, scopeType);

		rv.second = ts.getCallscopeReport();

		if (ts.getCallscopeReport().shouldReport())
		{
			body->logDiagnostics(s, ts.getCallscopeReport(), &codeLocation);
		}
		
		auto obj = ts.getCurrentScopeObject();

		if (args.thisObject.isObject())
		{
			body->resolveTypeDefinitionInScopeTree(s, args.thisObject, "this", Statement::ReferenceType::Definition);
			obj->setProperty("this", args.thisObject);
		}
			

		Array<var> thisArgs;

		for (int i = 0; i < parameters.size(); i++)
		{
			auto id = parameters[i];

			if (isPositiveAndBelow(i, args.numArguments))
			{
				if (parameterTypes[i])
				{
					auto ok = VarTypeChecker::checkType(args.arguments[i], parameterTypes[i], false);
					if (!ok.wasOk())
					{
						auto actual = LightweightDiagnostics::Helpers::getTypeForObjectTypeCheck(args.arguments[i]);
						auto expected = VarTypeChecker::getTypeName(parameterTypes[i]).toString();

						

						auto dr = DiagnosticBase::DiagnosticResult::fail("wrong type for parameter " + String(i + 1))
							.withExpectation(expected, actual);

						return { var(), dr };
					}
				}

				obj->setProperty(id, args.arguments[i]);
				body->resolveTypeDefinitionInScopeTree(s, args.arguments[i], id.toString(), Statement::ReferenceType::Definition);
			}
				
		}

		body.get()->perform(*ts.getCurrentScope(), &rv.first);

		alreadyShadowParsed = true;
	}

	return rv;
}
#endif

struct HiseJavascriptEngine::RootObject::RegisterVarStatement : public Statement
{
	RegisterVarStatement(const CodeLocation& l) noexcept : Statement(l) {}

	ResultCode perform(const Scope& s, var*) const override
	{
#if HISE_SHADOW_PARSER_ENABLED

		if (s.isShadowParsing())
		{
			auto v = initialiser->getResult(s);
			resolveTypeDefinitionInScopeTree(s, v, name.toString(), ReferenceType::Definition);
			s.getShadowParserRootObject()->setProperty(name, v);
			return ok;
		}

#endif

        try
        {
            varRegister->addRegister(name, initialiser->getResult(s));
        }
        catch(String& error)
        {
            throw s.root->fromLocation(location, error);
        }
		
		return ok;
	}

	Statement* getChildStatement(int index) override { return index == 0 ? initialiser.get() : nullptr; };

	VarRegister* varRegister = nullptr;

	Identifier name;
	ExpPtr initialiser;
};


struct HiseJavascriptEngine::RootObject::RegisterName : public Expression
{
	RegisterName(const CodeLocation& l, const Identifier& n, VarRegister* rootRegister_, int indexInRegister_, var* data_, VarTypeChecker::VarTypes type_, const Identifier& nsId) noexcept :
	  Expression(l), 
	  rootRegister(rootRegister_),
	  indexInRegister(indexInRegister_),
      name(n),
#if ENABLE_SCRIPTING_SAFE_CHECKS
      type(type_),
#endif
#if HISE_SHADOW_PARSER_ENABLED
	  namespaceId(nsId),
#endif
	  data(data_)
	{
		ignoreUnused(nsId);
	}

	var getResult(const Scope& s) const override
	{
#if HISE_SHADOW_PARSER_ENABLED

		if (s.isShadowParsing())
		{
			auto v = s.getShadowParserRootObject(namespaceId)->getProperty(name);
			resolveTypeDefinitionInScopeTree(s, v, "reference", ReferenceType::Reference);
			return v;
		}
#endif

		return *data;
	}

	void assign(const Scope& s, const var& newValue) const override
	{
#if HISE_SHADOW_PARSER_ENABLED
		if (s.isShadowParsing())
		{
			s.getShadowParserRootObject(namespaceId)->setProperty(name, newValue);
			return;
		}
#endif

#if ENABLE_SCRIPTING_SAFE_CHECKS
        if(type)
        {
            auto ok = VarTypeChecker::checkType(newValue, VarTypeChecker::WrappedType(type), true);
            
            if(ok.failed())
            {
                throw s.root->fromLocation(location, ok.getErrorMessage());
            }
        }
#endif
        
		*data = newValue;
	}

	Identifier getVariableName() const override { return name; }

	Statement* getChildStatement(int ) override { return nullptr; };

	VarRegister* rootRegister;
	int indexInRegister;
    
#if ENABLE_SCRIPTING_SAFE_CHECKS
    VarTypeChecker::VarTypes type;
#endif

#if HISE_SHADOW_PARSER_ENABLED
	Identifier namespaceId;
#endif
	var* data;
	Identifier name;
};


struct HiseJavascriptEngine::RootObject::ApiConstant : public Expression
{
	ApiConstant(const CodeLocation& l) noexcept : Expression(l) {}
	var getResult(const Scope&) const override   { return value; }

	Statement* getChildStatement(int) override { return nullptr; };

	bool isConstant() const override { return true; }

	var value;
};

struct HiseJavascriptEngine::RootObject::ApiCall : public Expression
{
	struct DynamicCall
	{
		DynamicCall(RootObject& r, const CodeLocation& l_, ApiClass* apiClass_, int expectedNumArguments_, int functionIndex_):
		  root(r),
		  l(l_),
		  apiClass(apiClass_),
		  numArgs(expectedNumArguments_),
		  functionIndex(functionIndex_)
		{}

		var operator()(const var::NativeFunctionArgs& args)
		{
			if(args.numArguments != numArgs)
				throw root.fromLocation(l, "Expected num arguments: " + String(numArgs));

			try
			{
				return apiClass->callFunction(functionIndex, const_cast<var*>(args.arguments), args.numArguments);
			}
			catch (String& error)
			{
				throw root.fromLocation(l, error);
				RETURN_IF_NO_THROW(var());
			}
		}

	private:

		CodeLocation l;
		RootObject& root;
		ReferenceCountedObjectPtr<ApiClass> apiClass;
		int functionIndex;
		int numArgs;
	};

	ApiCall(const CodeLocation &l, ApiClass *apiClass_, int expectedArguments_, int functionIndex, const VarTypeChecker::ParameterTypes& types_) noexcept:
	Expression(l),
		expectedNumArguments(expectedArguments_),
		functionIndex(functionIndex),
#if ENABLE_SCRIPTING_SAFE_CHECKS
        types(types_),
#endif
		apiClass(apiClass_)
	{
#if ENABLE_SCRIPTING_BREAKPOINTS
		static const Identifier cId("Console");
		isDebugCall = apiClass_->getInstanceName() == cId;

		if (isDebugCall)
		{
			int unused;
			l.fillColumnAndLines(unused, lineNumber, unused);
			callbackName = l.getCallbackName(true);
		}

#endif

		for (int i = 0; i < 5; i++)
		{
			argumentList[i] = nullptr;
		}
	};

	String getProfileName() const override
	{
		auto s = apiClass->getObjectName().toString();
		s << ".";
		s << functionName;
		s << "()";
		return s;
	}

	var getResult(const Scope& s) const override
	{
#if HISE_SHADOW_PARSER_ENABLED
		
		if (auto sp = s.getShadowParser())
		{
			Array<var> thisArgs;

			for (int i = 0; i < expectedNumArguments; i++)
			{
				auto v = argumentList[i]->getResult(s);
				argumentList[i]->resolveTypeDefinitionInScopeTree(s, v, "API call argument", ReferenceType::Reference);
				thisArgs.add(v);
			}
				

			if (auto ptr = sp->getApiClassFromMap(apiClass->getObjectName()))
			{
				ObjectTypeMap::ScopedLocationSetter sls(*sp, this);
				logDiagnostics(s, ptr->runTests(sp, functionName, thisArgs));

				return ptr->getReturnType(functionName, thisArgs);
			}

			jassertfalse;
			return var();
		}

#endif

#if JUCE_ENABLE_AUDIO_GUARD
        const bool allowIllegalCalls = apiClass->allowIllegalCallsOnAudioThread(functionIndex);
		AudioThreadGuard::Suspender suspender(allowIllegalCalls);
#endif

		var results[5];

		bool isCallable = false;

		for (int i = 0; i < expectedNumArguments; i++)
		{
			results[i] = argumentList[i]->getResult(s);

#if ENABLE_SCRIPTING_SAFE_CHECKS
			logDiagnosticsOrThrow(s, HiseJavascriptEngine::checkValidParameter(i, results[i], types[i]));
#endif

#if ENABLE_SCRIPTING_BREAKPOINTS
			isCallable |= dynamic_cast<WeakCallbackHolder::CallableObject*>(results[i].getObject()) != nullptr;
#endif

		}

		CHECK_CONDITION_WITH_LOCATION(apiClass != nullptr, "API class does not exist");

		try
		{
#if ENABLE_SCRIPTING_BREAKPOINTS
			if (isDebugCall)
			{
				if (auto console = dynamic_cast<ScriptingApi::Console*>(apiClass.get()))
				{
					console->setDebugLocation(location.createUriLocation());
				}
			}
#endif

			if (isCallable)
			{
				String callId;
				callId << apiClass->getObjectName() << "." << functionName;
				RootObject::ScopedCallstackEntry scs(*s.root, Identifier(callId), &location);
				return apiClass->callFunction(functionIndex, results, expectedNumArguments);
			}
			else
			{
				return apiClass->callFunction(functionIndex, results, expectedNumArguments);
			}
		}
		catch (String& error)
		{
			throw s.root->fromLocation(location, error);
		}
	}

	Statement* getChildStatement(int index) override 
	{
		if (isPositiveAndBelow(index, expectedNumArguments))
			return argumentList[index].get();

		return nullptr;
	};

	bool isConstant() const override
	{
		if (!apiClass->isInlineableFunction(callbackName))
			return false;

		for (int i = 0; i < expectedNumArguments; i++)
		{
			if (!argumentList[i]->isConstant())
				return false;
		}

		return true;
	}

	bool replaceChildStatement(Ptr& newS, Statement* sToReplace) override
	{
		return  swapIf(newS, sToReplace, argumentList[0]) ||
				swapIf(newS, sToReplace, argumentList[1]) ||
				swapIf(newS, sToReplace, argumentList[2]) ||
				swapIf(newS, sToReplace, argumentList[3]) ||
				swapIf(newS, sToReplace, argumentList[4]);
	}

	const int expectedNumArguments;

	ExpPtr argumentList[5];
	const int functionIndex;
	
#if ENABLE_SCRIPTING_BREAKPOINTS
	bool isDebugCall = false;
	int lineNumber;
#endif
    
#if ENABLE_SCRIPTING_SAFE_CHECKS
    VarTypeChecker::ParameterTypes types;
#endif

	String functionName;
	Identifier callbackName;

	const ReferenceCountedObjectPtr<ApiClass> apiClass;
};


struct HiseJavascriptEngine::RootObject::ConstObjectApiCall : public Expression
{
	ConstObjectApiCall(const CodeLocation &l, var *objectPointer_, const Identifier& functionName_) noexcept:
	Expression(l),
		objectPointer(objectPointer_),
		functionName(functionName_),
		expectedNumArguments(-1),
		functionIndex(-1),
		initialised(false)
	{
		for (int i = 0; i < 4; i++)
		{
			argumentList[i] = nullptr;
		}
	};

	bool isConstant() const override
	{
		// this might be turned into a constant...
		jassertfalse;
		return false;
	}

	String getProfileName() const override
	{
		return functionName.toString() + "()";
	}

	var getResult(const Scope& s) const override
	{
		if (!initialised)
		{
			initialised = true;

			CHECK_CONDITION_WITH_LOCATION(objectPointer != nullptr, "Object Pointer does not exist");

			object = dynamic_cast<ConstScriptingObject*>(objectPointer->getObject());

			CHECK_CONDITION_WITH_LOCATION(object != nullptr, "Object doesn't exist");

#if ENABLE_SCRIPTING_SAFE_CHECKS
            forcedTypes = object->getForcedParameterTypes(functionIndex, expectedNumArguments);
#endif
            
			object->getIndexAndNumArgsForFunction(functionName, functionIndex, expectedNumArguments);

			CHECK_CONDITION_WITH_LOCATION(functionIndex != -1, "function " + functionName.toString() + " not found.");
		}

		var results[5];

		for (int i = 0; i < expectedNumArguments; i++)
		{
			results[i] = argumentList[i]->getResult(s);
            
#if ENABLE_SCRIPTING_SAFE_CHECKS
			logDiagnosticsOrThrow(s, HiseJavascriptEngine::checkValidParameter(i, results[i], forcedTypes[i]));
#endif
		}

		CHECK_CONDITION_WITH_LOCATION(object != nullptr, "Object does not exist");

		return object->callFunction(functionIndex, results, expectedNumArguments);
	}

	Statement* getChildStatement(int index) override
	{
		if (isPositiveAndBelow(index, 4))
			return argumentList[index].get();

		return nullptr;
	};

	bool replaceChildStatement(Ptr& newS, Statement* sToReplace) override
	{
		return  swapIf(newS, sToReplace, argumentList[0]) ||
				swapIf(newS, sToReplace, argumentList[1]) ||
				swapIf(newS, sToReplace, argumentList[2]) ||
				swapIf(newS, sToReplace, argumentList[3]);
	}

	mutable bool initialised;
	ExpPtr argumentList[4];
	mutable int expectedNumArguments;
	mutable int functionIndex;
	Identifier functionName;

#if ENABLE_SCRIPTING_SAFE_CHECKS
    mutable VarTypeChecker::ParameterTypes forcedTypes;
#endif
    
	var* objectPointer;

	mutable ReferenceCountedObjectPtr<ConstScriptingObject> object;
};

struct HiseJavascriptEngine::RootObject::IsDefinedTest : public Expression
{
	IsDefinedTest(const CodeLocation& l, Expression* expressionToTest) noexcept :
		Expression(l),
		test(expressionToTest)
	{}

	var getResult(const Scope& s) const override
	{
		auto result = test->getResult(s);

		if (result.isUndefined() || result.isVoid())
		{
			return var(false);
		}

		return var(true);
	}

	bool isConstant() const override { return test->isConstant(); }

	Statement* getChildStatement(int index) override { return index == 0 ? test.get() : nullptr; };

	ExpPtr test;
};

struct HiseJavascriptEngine::RootObject::InlineFunction
{
	struct FunctionCall;

	struct SnexCallWrapper : public ReferenceCountedObject
	{

	};

	struct Object : public DynamicObject,
					public DebugableObjectBase,
					public WeakCallbackHolder::CallableObject,
					public CyclicReferenceCheckBase,
                    public LocalScopeCreator
	{
	public:

        struct Argument
        {
            Argument(VarTypeChecker::WrappedType type_, const Identifier& id_):
              type(type_),
              id(id_)
            {};
            
            Argument(const Identifier& id_):
              type(VarTypeChecker::WrappedType()),
              id(id_)
            {};
            
            Argument():
              type(VarTypeChecker::WrappedType()),
              id(Identifier())
            {};
            
            operator Identifier() const
            {
                return id;
            }
            
            bool operator==(const Argument& other) const
            {
                return id == other.id;
            }
            
            bool operator!=(const Argument& other) const
            {
                return id != other.id;
            }
            
            String toString() const
            {
                String s;
                
                if((bool)type)
                    s << VarTypeChecker::getTypeName(type) << " ";
                
                s << id.toString();
                
                return s;
            }
            
            VarTypeChecker::WrappedType type;
            Identifier id;
        };
        
        using ArgumentList = Array<Argument>;
        
		Object(Identifier &n, const ArgumentList &p) :
			name(n)
		{
			parameterNames.addArray(p);

			functionDef = name.toString();
			functionDef << "(";

			for (int i = 0; i < parameterNames.size(); i++)
			{
				functionDef << parameterNames[i].toString();
				if (i != parameterNames.size()-1) functionDef << ", ";
			}

			functionDef << ")";

			CodeLocation lo = CodeLocation("", "", "");

			dynamicFunctionCall = new FunctionCall(lo, this, false);
		}

		~Object()
		{
			parameterNames.clear();
			body = nullptr;
			dynamicFunctionCall = nullptr;
		}

		UriLocation getLocation() const override
		{
			return location;
		}

		BlockStatement* getRootBlockStatement() const override
		{
			return body.get();
		}

        ScopeData createScope(RootObject* r) override
        {
			using LSC = HiseJavascriptEngine::RootObject::LocalScopeCreator;

			LSC::ScopeData sd;

			auto fToUse = e.get();

			if (fToUse == nullptr)
				fToUse = dynamicFunctionCall;

			if (fToUse != nullptr)
			{
				int index = 0;

				for (auto& p : parameterNames)
				{
					LSC::Item item;
					item.id = p;
					item.value = fToUse->parameterResults[index++];
					item.type = LSC::DataType::Parameter;
					item.source = this;

					sd.push_back(item);
				}
			}

			for (const auto& nv : *localProperties)
			{
				LSC::Item item;
				item.id = nv.name;
				item.value = nv.value;
				item.type = LSC::DataType::LocalVar;
				item.source = this;

				sd.push_back(item);
			}

			return sd;
        }
        
		Identifier getObjectName() const override { RETURN_STATIC_IDENTIFIER("InlineFunction"); }

		ScopedPointer<FunctionCall> callableFunctionCall;

		snex::Callable createCallable() override
		{
			snex::Callable cb;
			cb.returnType = returnType.getSnexTypeId();
			
			for (const auto& a : parameterNames)
				cb.addArgs(a.type.getSnexTypeId());

			return cb;
		}

		String getDebugValue() const override { return lastReturnValue->toString(); }

		/** This will be shown as name of the object. */
		String getDebugName() const override { return functionDef; }

		String getDebugDataType() const override { return "function"; }

		String getComment() const override { return commentDoc; }

		Identifier getCallId() const override { return name; }

		int getNumChildElements() const override
		{
			return ENABLE_SCRIPTING_BREAKPOINTS * 2;
		}

		DebugInformationBase* getChildElement(int index) override
		{
#if ENABLE_SCRIPTING_BREAKPOINTS
			WeakReference<Object> safeThis(this);

			auto vf = [safeThis, index]()
			{
				if (safeThis == nullptr)
					return var();

				SimpleReadWriteLock::ScopedReadLock s(safeThis->debugLock);
				return index == 1 ? safeThis->debugLocalProperties : safeThis->debugArgumentProperties;
			};

			String mId;
			mId << name << ".";

			mId << (index == 0 ? "args" : "locals");

			auto mi = new LambdaValueInformation(vf, Identifier(mId), {}, DebugInformation::Type::InlineFunction, location);
			mi->setAutocompleteable(false);

			return mi;
#else
			return nullptr;
#endif

		}

		void doubleClickCallback(const MouseEvent &/*event*/, Component* ed)
		{
#if USE_BACKEND
			PopupIncludeEditor::gotoUriLocation(nullptr, ed, location);
#endif
		}

		AttributedString getDescription() const override 
		{
            Array<Identifier> justIds;
            
            for(const auto& p: parameterNames)
                justIds.add((Identifier)p);
            
			return DebugableObject::Helpers::getFunctionDoc(commentDoc, justIds);
		}
        
        static mcl::TokenCollection::Token* createAutocompleteTokenFromString(const var& value)
        {
            if(value.isString() && value.toString().startsWith("INLINEFUNCTION|"))
            {
                auto parts = StringArray::fromTokens(value.toString(), "|", "");
                
                auto nt = new mcl::TokenCollection::Token(parts[1]);
                
                nt->markdownDescription << "**Inline Function:**" << parts[4] << "  \n";
                nt->markdownDescription << "**ReturnType:** " << parts[2] << "  \n";

				nt->location = UriLocation::fromEncodedString(parts[3]);

                nt->markdownDescription << "**Location:** " << nt->location.toLocationString(UriLocation::UriFormat::Compact) << "  \n";
                
                return nt;
            }
            
            return nullptr;
        }
        
        String getAutocompleteString() const
        {
            String signature;
            
            signature << "INLINEFUNCTION|";
                        
            signature << name << "(";
            
            for(auto p: parameterNames)
                signature << p.toString() << ", ";
            
            signature = signature.upToLastOccurrenceOf(", ", false, false);
            
            signature << ")";
            
            signature << "|" << VarTypeChecker::getTypeName(returnType);
			signature << "|" << location.toLocationString(UriLocation::UriFormat::Base64);
            signature << "|" << commentDoc;
            
            return signature;
        }

		bool updateCyclicReferenceList(ThreadData& data, const Identifier &id) override;

		void prepareCycleReferenceCheck() override;

		void setFunctionCall(const FunctionCall *e_)
		{
			e.get() = e_;
		}

		void cleanUpAfterExecution()
		{
            cleanLocalProperties();
			setFunctionCall(nullptr);
		}

		int getNumArguments() const override { return parameterNames.size(); }

        bool isRealtimeSafe() const override { return true; }

		var createDynamicObjectForBreakpoint()
		{

			auto functionCallToUse = *e != nullptr ? *e : dynamicFunctionCall;

			if (functionCallToUse == nullptr)
				return var();

			auto object = new DynamicObject();

#if ENABLE_SCRIPTING_BREAKPOINTS
			auto arguments = new DynamicObject();
			
			for (int i = 0; i < parameterNames.size(); i++)
				arguments->setProperty(parameterNames[i], functionCallToUse->parameterResults[i]);

			object->setProperty("args", var(arguments));
			object->setProperty("locals", debugLocalProperties);
#endif

			return var(object);
		}

#if HISE_SHADOW_PARSER_ENABLED
		using Strictness = DiagnosticBase::StrictnessLevel;

		DiagnosticBase::DiagnosticResult shadowParseIfTypedParameters(const Scope& s)
		{
			if (alreadyShadowParsed)
				return DiagnosticBase::DiagnosticResult::ok();

			Array<var> args;

			auto allArgsDefined = true;

			for (int i = 0; i < parameterNames.size(); i++)
			{
				auto p = parameterNames[i];

				allArgsDefined &= (bool)p.type;

				if ((bool)p.type)
					args.add(s.getShadowParser()->createAnonoymousDiagnosticObject(VarTypeChecker::getTypeName(p.type), "").get());
				else
					args.add(var());
			}

			if (!allArgsDefined)
				return DiagnosticBase::DiagnosticResult::unknown();

			var thisObj;

			if (thisTypeFromParameterList)
				thisObj = var(s.getShadowParser()->createAnonoymousDiagnosticObject(VarTypeChecker::getTypeName(thisTypeFromParameterList), "").get());


			var::NativeFunctionArgs a(thisObj, args.getRawDataPointer(), args.size());

			auto rv = invokeShadowParse(s, a, Strictness::AllowInit);

			if ((bool)returnType)
			{
				auto ok = VarTypeChecker::checkType(rv.first, returnType, true);

				if (ok.failed())
				{
					String msg;
					msg << "error at return value for inline function " << name.toString() << ": ";
					msg << ok.getErrorMessage();

					auto dr = DiagnosticBase::DiagnosticResult::fail(msg)
						.withErrorCode(DiagnosticBase::DiagnosticResult::ErrorCode::TypeMismatch);

					return dr;
				}
			}

			if (rv.second.shouldReport())
				return rv.second;
				
			return DiagnosticBase::DiagnosticResult::ok();
		}

		std::pair<var, DiagnosticBase::DiagnosticResult> invokeShadowParse(const Scope& s, const var::NativeFunctionArgs& args, Strictness lv)
		{
			std::pair<var, DiagnosticBase::DiagnosticResult> rv;

			if (body == nullptr)
				return rv;

			if (auto st = s.getShadowParser())
			{
				alreadyShadowParsed = true;

				auto scopeType = DiagnosticBase::CallScope::Safe;

				ObjectTypeMap::TypeScope ts(*st, body->getBlockCharIndexRange(), lv, scopeType);

				rv.second = ts.getCallscopeReport();

				auto obj = ts.getCurrentScopeObject();

				if (args.thisObject.isObject())
				{
					obj->setProperty("this", args.thisObject);
					body->resolveTypeDefinitionInScopeTree(s, args.thisObject, "this", Statement::ReferenceType::Definition);
				}
					

				Array<var> thisArgs;

				for (int i = 0; i < args.numArguments; i++)
				{
					auto id = parameterNames[i].id;

					if (isPositiveAndBelow(i, args.numArguments))
					{
						obj->setProperty(id, args.arguments[i]);
						body->resolveTypeDefinitionInScopeTree(s, args.arguments[i], id.toString(), Statement::ReferenceType::Definition);
					}
				}

				body.get()->perform(*ts.getCurrentScope(), &rv.first);
			}

			return rv;
		}

#endif

		var performDynamically(const Scope& s, const var* args, int numArgs)
		{
            LocalScopeCreator::ScopedSetter sls(s.root, this);
			
			setFunctionCall(dynamicFunctionCall);

#if ENABLE_SCRIPTING_BREAKPOINTS
#if HISE_SHADOW_PARSER_ENABLED
			if (s.isShadowParsing())
				dynamicFunctionCall->resolveTypeDefinitionInScopeTree(s, var(this), "function call",
					Statement::ReferenceType::FunctionCall);
#endif

			RootObject::ScopedCallstackEntry sc(*s.root, name, &body->location);

			if(numArgs != dynamicFunctionCall->parameterResults.size())
			{
				String e;
				e << "argument amount mismatch: " << String(dynamicFunctionCall->parameterResults.size()) << " (expected: " << String(numArgs) << ")";
				body->throwError(s, e);
			}
#endif

			auto numToSet = jmin(numArgs, dynamicFunctionCall->parameterResults.size());

			for (int i = 0; i < numToSet; i++)
			{
				dynamicFunctionCall->parameterResults.setUnchecked(i, args[i]);
			}

			

			jassert(s.root->threadAwareLocalScopeCreator.get()->getRootBlockStatement() == body.get());
			Statement::ResultCode c = body->perform(s, &lastReturnValue.get());

            for (int i = 0; i < numToSet; i++)
            {
                dynamicFunctionCall->parameterResults.setUnchecked(i, {});
            }
            
			cleanUpAfterExecution();

			if (c == Statement::returnWasHit) return lastReturnValue.get();
			else return var::undefined();
		}

		void cleanLocalProperties()
		{
#if ENABLE_SCRIPTING_SAFE_CHECKS
			if (enableCycleCheck) // Keep the scope, don't mind the leaking...
				return;
#endif

#if ENABLE_SCRIPTING_BREAKPOINTS
			if (!localProperties->isEmpty())
			{
				DynamicObject::Ptr n = new DynamicObject();

				for (auto& v : *localProperties)
					n->setProperty(v.name, v.value);

				var nObj(n.get());

				{
					SimpleReadWriteLock::ScopedMultiWriteLock sl(debugLock);
					std::swap(nObj, debugLocalProperties);
				}
			}

			if (dynamicFunctionCall != nullptr && !parameterNames.isEmpty())
			{
				DynamicObject::Ptr obj = new DynamicObject();

				int index = 0;

				for (auto& p : parameterNames)
					obj->setProperty(p, dynamicFunctionCall->parameterResults[index++]);

				var nObj(obj.get());

				{
					SimpleReadWriteLock::ScopedMultiWriteLock sl(debugLock);
					std::swap(nObj, debugArgumentProperties);
				}
			}
#endif

			if (!localProperties->isEmpty())
			{
				for (int i = 0; i < localProperties->size(); i++)
					*localProperties->getVarPointerAt(i) = var();
			}
		}

		Identifier name;
		ArgumentList parameterNames;

#if HISE_SHADOW_PARSER_ENABLED
		VarTypeChecker::WrappedType thisTypeFromParameterList;
		bool alreadyShadowParsed = false;
#endif

		typedef ReferenceCountedObjectPtr<Object> Ptr;
		ScopedPointer<BlockStatement> body;

		String functionDef;
		String commentDoc;

        ThreadLocalValue<var> lastReturnValue;
		
		ThreadLocalValue<const FunctionCall*> e;

		ScopedPointer<FunctionCall> dynamicFunctionCall;

		ThreadLocalValue<NamedValueSet> localProperties;

#if ENABLE_SCRIPTING_BREAKPOINTS
		SimpleReadWriteLock debugLock;
		var debugArgumentProperties;
		var debugLocalProperties;
#endif

		bool enableCycleCheck = false;

		var lastScopeForCycleCheck;

		UriLocation location;
        
        VarTypeChecker::WrappedType returnType;

		JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Object);
		JUCE_DECLARE_WEAK_REFERENCEABLE(Object);

	};

#if HISE_SHADOW_PARSER_ENABLED
	struct Definition : public Statement
	{
		Definition(const CodeLocation& l, Object::Ptr o) :
			Statement(l),
			obj(o)
		{}

		ResultCode perform(const Scope& s, var*) const override
		{
			if (s.isShadowParsing())
			{
				Array<var> args;

				auto allArgsDefined = true;

				for (int i = 0; i < obj->parameterNames.size(); i++)
				{
					auto p = obj->parameterNames[i];

					allArgsDefined &= (bool)p.type;

					if ((bool)p.type)
						args.add(s.getShadowParser()->createAnonoymousDiagnosticObject(VarTypeChecker::getTypeName(p.type), "").get());
					else
						args.add(var());
				}

				if (!allArgsDefined)
					return ResultCode::ok;

				var::NativeFunctionArgs a(var(), args.getRawDataPointer(), args.size());

				auto rv = obj->invokeShadowParse(s, a, DiagnosticBase::StrictnessLevel::AllowInit);

				if (rv.second.shouldReport())
					logDiagnostics(s, rv.second);

				if ((bool)obj->returnType)
				{
					auto ok = VarTypeChecker::checkType(rv.first, obj->returnType, true);

					if (ok.failed())
					{
						String msg;
						msg << "error at return value for inline function " << obj->name.toString() << ": ";
						msg << ok.getErrorMessage();

						auto dr = DiagnosticBase::DiagnosticResult::fail(msg)
							.withErrorCode(DiagnosticBase::DiagnosticResult::ErrorCode::TypeMismatch);

						logDiagnostics(s, dr);
					}
				}
			}
			else
			{
				// should never happen, only used in diagnostic mode
				jassertfalse;
			}

			return ResultCode::ok;
		}

		Object::Ptr obj;
	};
#endif

	struct FunctionCall : public Expression
	{
		FunctionCall(const CodeLocation &l, Object *referredFunction, bool storeReferenceToObject = true) :
			Expression(l),
			f(referredFunction),
			numArgs(f->parameterNames.size())
		{
			if (storeReferenceToObject)
			{
				referenceToObject = referredFunction;
			}

			for (int i = 0; i < numArgs; i++)
			{
                parameterResults.add({});
			}
		};

		~FunctionCall()
		{
			f = nullptr;
			referenceToObject = nullptr;
		}

		void addParameter(Expression *e)
		{
			parameterExpressions.add(e);
		}

		String getProfileName() const override
		{
			return referenceToObject->name.toString() + "()";
		}

		bool isStepIntoTarget() const override { return true; }

		var getResult(const Scope& s) const override
		{
#if HISE_SHADOW_PARSER_ENABLED
			if (s.isShadowParsing())
			{
				Array<var> args;

				bool skipBodyCheck = false;

				resolveTypeDefinitionInScopeTree(s, var(f), "function call", Statement::ReferenceType::FunctionCall);

				auto numActualArgs = parameterExpressions.size();

				if (numActualArgs != numArgs)
				{
					auto dr = DiagnosticBase::DiagnosticResult::fail("parameter amount mismatch")
						.withExpectation(String(numArgs), String(numActualArgs))
						.withErrorCode(DiagnosticBase::DiagnosticResult::ErrorCode::ArgMismatch);

					logDiagnostics(s, dr);

					return var();
				}

				for (int i = 0; i < numArgs; i++)
				{

					auto v = parameterExpressions[i]->getResult(s);

					auto expectedType = f->parameterNames[i].type;
					auto ok = VarTypeChecker::checkType(v, expectedType, true);

					if (expectedType && ok.failed())
					{
						auto actual = LightweightDiagnostics::Helpers::getTypeForObjectTypeCheck(v);
						auto expected = VarTypeChecker::getTypeName(expectedType).toString();

						auto dr = DiagnosticBase::DiagnosticResult::fail("wrong type for parameter " + String(i+1))
							.withExpectation(expected, actual)
							.withErrorCode(DiagnosticBase::DiagnosticResult::ErrorCode::ArgMismatch);

						logDiagnostics(s, dr);

						// do not parse the body, the parameter type is wrong...
						skipBodyCheck = true;
					}
					
					args.add(v);
				}

				if (skipBodyCheck)
					return var();

				auto lv = DiagnosticBase::StrictnessLevel::Unset;
				
				ObjectTypeMap::ScopedCallStack sc(s.currentShadowParser, this);

				auto rv = f->invokeShadowParse(s, var::NativeFunctionArgs(var(), args.getRawDataPointer(), args.size()), lv);

				if (rv.second.shouldReport())
					logDiagnostics(s, rv.second);

				return rv.first;
			}
#endif

			f->setFunctionCall(this);

            LocalScopeCreator::ScopedSetter svs(s.root, f);
            
			for (int i = 0; i < numArgs; i++)
			{
                auto v = parameterExpressions.getUnchecked(i)->getResult(s);
				parameterResults.setUnchecked(i, v);
                
#if ENABLE_SCRIPTING_SAFE_CHECKS
                if(auto et = f->parameterNames.getReference(i).type)
                {
                    auto ok = VarTypeChecker::checkType(v, f->parameterNames.getReference(i).type);
                    
                    if(!ok.wasOk())
                    {
                        f->setFunctionCall(nullptr);
                        throwError(s, "Parameter #" + String(i) + ": " + ok.getErrorMessage());
                    }
                }
#endif
			}

			RootObject::ScopedCallstackEntry sc(*s.root, f->name, &location);

			jassert(s.root->threadAwareLocalScopeCreator.get()->getRootBlockStatement() == f->body.get());

			ResultCode c = f->body->perform(s, &returnVar);

			if(f->e.get() == this)
				f->cleanUpAfterExecution();
				 
			f->lastReturnValue = returnVar;

			for (int i = 0; i < numArgs; i++)
				parameterResults.setUnchecked(i, var());

            var rv;
                
			if (c == Statement::returnWasHit)
                rv = returnVar;
				
#if ENABLE_SCRIPTING_SAFE_CHECKS
            if(f->returnType)
            {
                auto ok = VarTypeChecker::checkType(rv, f->returnType);
                    
                if(ok.failed())
                    throwError(s, "Return value: " + ok.getErrorMessage());
            }
#endif
                
            return rv;
		}

		Statement* getChildStatement(int index) override 
		{ 
			if(isPositiveAndBelow(index, parameterExpressions.size()))
				return parameterExpressions[index];
			
			return nullptr;
		};
		
		bool replaceChildStatement(Ptr& newS, Statement* sToReplace) override
		{
			return swapIfArrayElement(newS, sToReplace, parameterExpressions);
		}

		Object::Ptr referenceToObject;

		Object* f;

		OwnedArray<Expression> parameterExpressions;
		mutable Array<var> parameterResults;

		mutable var returnVar;

		const int numArgs;
	};

	struct ParameterReference : public Expression
	{
		ParameterReference(const CodeLocation &l, Object *referedFunction, int id):
			Expression(l),
			index(id),
			f(referedFunction)
		{}

		~ParameterReference()
		{
			f = nullptr;
		}

		Identifier getVariableName() const override
		{
			return f->parameterNames[index];
		}

		var getResult(const Scope& s) const override 
		{
#if HISE_SHADOW_PARSER_ENABLED
			if (s.isShadowParsing())
			{
				auto id = f->parameterNames[index];
				return s.scope->getProperty(id);
			}
#endif

			if (f->e.get() != nullptr)
			{
				return  (f->e.get()->parameterResults[index]);
			}
			else
			{
				throwError(s, "Accessing parameter reference outside the function call. The parameter is only valid during function execution.");
				RETURN_IF_NO_THROW({});
			}
		}

		Statement* getChildStatement(int) override { return nullptr; };

		Object* f;
		int index;
	};
};



struct HiseJavascriptEngine::RootObject::GlobalVarStatement : public Statement
{
	GlobalVarStatement(const CodeLocation& l) noexcept : Statement(l) {}

	ResultCode perform(const Scope& s, var*) const override
	{
		s.root->hiseSpecialData.globals->setProperty(name, initialiser->getResult(s));
		return ok;
	}

	Statement* getChildStatement(int index) override { return index == 0 ? initialiser.get() : nullptr; };
	
	Identifier name;
	ExpPtr initialiser;
};

struct HiseJavascriptEngine::RootObject::GlobalReference : public Expression
{
	GlobalReference(const CodeLocation& l, DynamicObject *globals_, const Identifier &id_) noexcept : Expression(l), globals(globals_), id(id_) {}

	var getResult(const Scope& s) const override
	{
		return s.root->hiseSpecialData.globals->getProperty(id);
	}

	void assign(const Scope& s, const var& newValue) const override
	{
		s.root->hiseSpecialData.globals->setProperty(id, newValue);
	}

	Statement* getChildStatement(int) override { return nullptr; };

	DynamicObject::Ptr globals;
	const Identifier id;

	int index;
};



struct HiseJavascriptEngine::RootObject::LocalVarStatement : public Expression
{
	LocalVarStatement(const CodeLocation& l, InlineFunction::Object* parentFunction_) noexcept : Expression(l), parentFunction(parentFunction_) {}

	ResultCode perform(const Scope& s, var*) const override
	{
#if HISE_SHADOW_PARSER_ENABLED
		if (s.isShadowParsing())
		{
			auto v = initialiser->getResult(s);
			resolveTypeDefinitionInScopeTree(s, v, name.toString(), ReferenceType::Definition);
			s.scope->setProperty(name, v);
			return ok;
		}
#endif

		parentFunction->localProperties->set(name, initialiser->getResult(s));
		return ok;
	}

	Statement* getChildStatement(int index) override { return index == 0 ? initialiser.get() : nullptr; };
	
	bool replaceChildStatement(Ptr& newS, Statement* sToReplace) override
	{
		return swapIf(newS, sToReplace, initialiser);
	}

	mutable InlineFunction::Object* parentFunction;
	Identifier name;
	ExpPtr initialiser;
};



struct HiseJavascriptEngine::RootObject::LocalReference : public Expression
{
	LocalReference(const CodeLocation& l, InlineFunction::Object *parentFunction_, const Identifier &id_) noexcept : Expression(l), parentFunction(parentFunction_), id(id_) {}

	var getResult(const Scope& s) const override
	{
#if HISE_SHADOW_PARSER_ENABLED
		if (s.isShadowParsing())
		{
			return s.scope->getProperty(id);
		}
#endif

		return (parentFunction->localProperties.get())[id];
	}

	void assign(const Scope& /*s*/, const var& newValue) const override
	{
		parentFunction->localProperties->set(id, newValue);
	}

	Identifier getVariableName() const override { return id; }

	Statement* getChildStatement(int) override { return nullptr; };

	InlineFunction::Object* parentFunction;
	const Identifier id;

	int index;
};



struct HiseJavascriptEngine::RootObject::CallbackParameterReference: public Expression
{
	CallbackParameterReference(const CodeLocation& l, var* data_) noexcept : Expression(l), data(data_) {}

	var getResult(const Scope& /*s*/) const override
	{
		return *data;
	}

	Statement* getChildStatement(int) override { return nullptr; };

	var* data;
};

struct HiseJavascriptEngine::RootObject::CallbackLocalStatement : public Expression
{
	CallbackLocalStatement(const CodeLocation& l, Callback* parentCallback_) noexcept : Expression(l), parentCallback(parentCallback_) {}

	ResultCode perform(const Scope& s, var*) const override
	{
		parentCallback->localProperties.set(name, initialiser->getResult(s));
		return ok;
	}

	Statement* getChildStatement(int index) override { return index == 0 ? initialiser.get() : nullptr; };
	
	mutable Callback* parentCallback;
	Identifier name;
	ExpPtr initialiser;
};

struct HiseJavascriptEngine::RootObject::CallbackLocalReference : public Expression
{
	CallbackLocalReference(const CodeLocation& l, Callback* parent_, const Identifier& name_) noexcept : 
	Expression(l), 
	parentCallback(parent_),
	name(name_)
	{}

	var getResult(const Scope& /*s*/) const override
	{
		return parentCallback->localProperties[name];
	}

	void assign(const Scope& /*s*/, const var& newValue) const
	{ 
		parentCallback->localProperties.set(name, newValue);
	}

	Identifier getVariableName() const override { return name; }


	Statement* getChildStatement(int) override { return nullptr; };

	Callback* parentCallback;
	Identifier name;

	CallbackLocalStatement* target;
};

struct ConstantFolding : public HiseJavascriptEngine::RootObject::OptimizationPass
{
	using Statement = HiseJavascriptEngine::RootObject::Statement;

	ConstantFolding()
	{}

	String getPassName() const override { return "Constant Folding"; };

	Statement* getOptimizedStatement(Statement* parent, Statement* statementToOptimize) override
	{
		if (statementToOptimize->isConstant() && dynamic_cast<HiseJavascriptEngine::RootObject::LiteralValue*>(statementToOptimize) == nullptr)
		{
			HiseJavascriptEngine::RootObject::Scope s(nullptr, nullptr, nullptr);
			auto immValue = dynamic_cast<HiseJavascriptEngine::RootObject::Expression*>(statementToOptimize)->getResult(s);
			return new HiseJavascriptEngine::RootObject::LiteralValue(statementToOptimize->location, immValue);
		}

		return statementToOptimize;
	}
};

struct LocationInjector : public HiseJavascriptEngine::RootObject::OptimizationPass
{
	using Statement = HiseJavascriptEngine::RootObject::Statement;

	LocationInjector()
	{}

	String getPassName() const override { return "Location Injector"; };

	Statement* getOptimizedStatement(Statement* parent, Statement* statementToOptimize) override
	{
		if (auto dot = dynamic_cast<HiseJavascriptEngine::RootObject::DotOperator*>(statementToOptimize))
		{
			if (auto cr = dynamic_cast<HiseJavascriptEngine::RootObject::ConstReference*>(dot->parent.get()))
			{
				HiseJavascriptEngine::RootObject::Scope s(nullptr, nullptr, nullptr);

				auto obj = cr->getResult(s);

				if (auto cso = dynamic_cast<ConstScriptingObject*>(obj.getObject()))
				{

					UriLocation loc;
					dot->location.fillLocation(loc, false);

					try
					{
						cso->addLocationForFunctionCall(dot->child, loc);
					}
					catch (String& e)
					{
						jassertfalse;
					}
					
				}
			}
		}

		return statementToOptimize;
	}
};

struct BlockRemover : public HiseJavascriptEngine::RootObject::OptimizationPass
{
	using Statement = HiseJavascriptEngine::RootObject::Statement;

	String getPassName() const override { return "Redundant StatementBlock Remover"; }

	Statement* getOptimizedStatement(Statement* parentStatement, Statement* statementToOptimize) override
	{
		if (auto sb = dynamic_cast<HiseJavascriptEngine::RootObject::BlockStatement*>(statementToOptimize))
		{
			if (sb->scopedBlockStatements.isEmpty())
			{
				if (sb->statements.isEmpty())
					return nullptr;

				if (sb->statements.size() == 1)
					return sb->statements.removeAndReturn(0);
			}
		}

		return statementToOptimize;
	}
};

struct FunctionInliner : public HiseJavascriptEngine::RootObject::OptimizationPass
{
	using Statement = HiseJavascriptEngine::RootObject::Statement;

	String getPassName() const override { return "Function inliner"; }

	Statement* getOptimizedStatement(Statement* parentStatement, Statement* statementToOptimize) override
	{
		if (auto apiCall = dynamic_cast<HiseJavascriptEngine::RootObject::ApiCall*>(statementToOptimize))
		{
			if (apiCall->isConstant())
			{
				jassertfalse;
				auto apiClass = apiCall->apiClass;
				auto fId = apiCall->callbackName;

				if (apiClass->isInlineableFunction(fId))
				{
					int numArgs, idx;
					apiClass->getIndexAndNumArgsForFunction(fId, idx, numArgs);

					HiseJavascriptEngine::RootObject::Scope s(nullptr, nullptr, nullptr);
					
					auto immValue = apiCall->getResult(s);

					return new HiseJavascriptEngine::RootObject::LiteralValue(apiCall->location, immValue);
				}
			}
		}

	return statementToOptimize;
	}
};

void HiseJavascriptEngine::RootObject::HiseSpecialData::registerOptimisationPasses()
{


	bool shouldOptimize = false;

#if USE_BACKEND

	auto enable = GET_HISE_SETTING(processor->mainController->getMainSynthChain(), HiseSettings::Scripting::EnableOptimizations).toString();
	
	shouldOptimize = enable == "1";

	optimizations.add(new LocationInjector());
#endif

	if (shouldOptimize)
	{
		optimizations.add(new ConstantFolding());
		optimizations.add(new BlockRemover());
		optimizations.add(new FunctionInliner());
	}
}

} // namespace hise
