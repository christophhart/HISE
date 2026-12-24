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

#pragma once

#include <unordered_map>

namespace snex {
namespace interpreter {

/** Executes validated SNEX syntax trees without generating machine code.
 *  Owns interpreter scopes, function dispatch, and per-compilation breakpoint
 *  execution state. In dual-backend compilations the root scope borrows MIR
 *  symbols and retains their function collection; interpreter-only compilation
 *  owns its root storage. Reentrant function calls are rejected. Native calls
 *  and host-owned pointers are outside the interpreter's memory-safety guarantee.
 */

struct Engine: public snex::jit::FunctionCollectionBase,
			   public hise::UriBreakpoint::Executor
{
	struct CallError
	{
		UriError e;
		String callstackId;
	};

	// Base interfaces ==================================================================================

	// Forward declarations ===============================================================================

	Engine(jit::GlobalScope& scope, Statement::Ptr rootTree, UriLocationTree::Ptr locationTree,
		jit::FunctionCollectionBase* borrowedRoot = nullptr);
	~Engine();

	// Function methods

	Array<jit::NamespacedIdentifier> getFunctionIds() const override;

	jit::FunctionData getFunction(const jit::NamespacedIdentifier& functionId) override;
	
	void initialiseScriptnodeFunctions(SnexCallableObjectBase::FunctionCollection& fc,
	                                   CallbackSafety* safety = nullptr) override;

	// Data methods

	Array<jit::Symbol> getAllVariables() const override;
	VariableStorage getVariable(const Identifier& id) const override;

	size_t getMainObjectSize() const override;
	void* getVariablePtr(const Identifier& id) const override;
	juce::String dumpTable() override;
	ValueTree getDataLayout(int dataIndex) const override;

	var evaluateOnBreakpoint(const UriLocation::WithExpression& expression) override;
	UriLocation moveInstructionPointer(const UriBreakpoint& newLocation) override;

	jit::GlobalScope* getGlobalScope() { return &globalScope; }
	UriLocationTree::Ptr getLocationTree() const { return locationTree; }

	void setBreakpointChecksEnabled(bool enabled)
	{
		if (enabled)
			breakpointCheckFlags.fetch_or(kRequestedBreakpointFlag, std::memory_order_relaxed);
		else
			breakpointCheckFlags.fetch_and(~kRequestedBreakpointFlag, std::memory_order_relaxed);
	}
	bool hasBreakpointChecks() const { return breakpointCheckFlags.load(std::memory_order_relaxed) != 0; }

	struct InstructionMove {};

	struct FunctionFrame
	{
		FunctionFrame(Engine& engine, const Statement& function);
		~FunctionFrame();

		Engine& engine;
		FunctionFrame* caller;
		const Statement& function;
		const UriLocation* lastLocation = nullptr;
		const uint64_t id;
	};

	// Set and read the next action on the execution worker, not on the UI thread.
	void setNextBreakpointAction(UriBreakpoint::Owner::NextBreakpointAction action) override;
	const Statement* resolveBreakpoint(const UriBreakpoint& bp) const;
	// Resolve on the publishing thread. The execution thread only swaps complete snapshots.
	bool queueBreakpointUpdate(const Array<UriBreakpoint>& requested);
	void refreshBreakpointsAtFunctionEntry();
	// Returns true only when execution actually paused, allowing a move to be checked after that pause.
	bool beforeStatement(Statement* statement, const UriLocation& location);
	bool isInstructionMovePending() const
	{
		return pendingMove.load(std::memory_order_acquire) != nullptr;
	}
	bool isInstructionMoveForCurrentFrame();
	bool redirectInstructionPointer(Statement::BlockExecutor& block, int& index);
	bool hasMovedBranchSelection() const
	{
		return forcedMoveBranch != nullptr || isInstructionMovePending();
	}
	bool moveEntersBranch(const Statement* branch) const;
	void finishMovedBranch(const Statement* branch);

	jit::FunctionData resolveInterpretedFunctionCall(const jit::FunctionData& fd,
		const jit::StructType* receiverType = nullptr);

	static void setEnableIndexShortcut() { useIndex = true; }

	static bool useIndexShortcut() { return useIndex; }

	void setCurrentDebugLocation(const UriLocation& location, Statement* call)
	{
		debugCall = call;
		debugLocation = location;
	}

	UriError dumpAtDebugLocation();

	UriLocation getDebugLocation() const { return debugLocation; }

private:
	RootStorage getNativeRootStorage(const Identifier& id) const override;
	jit::FunctionData resolveLifecycleBody(const String& receiver, const jit::NamespacedIdentifier& id) override;

	UriLocation debugLocation;
	Statement* debugCall = nullptr;
	static var inspectStatement(Statement& statement, const Identifier& name);

	void onFunctionExit(const FunctionFrame& frame);
	void attachBreakpointCallstack(UriError& event) const;
	static bool isWithinStatement(const Statement* statement, const Statement* ancestor);

	struct MoveTarget
	{
		const Statement* block = nullptr;
		int index = 0;
		UriLocation location;
		const Statement* forcedBranch = nullptr;
	};

	static constexpr unsigned int kRequestedBreakpointFlag = 1u;
	static constexpr unsigned int kPendingStepFlag = 2u;
	static bool useIndex;

	friend class snex::interpreter::ExpressionTreeBuilder;

	struct Helpers;

	Statement::List rootFunctions;
	Statement::List rootClassDefinitions;
	Statement::List rootVariableDefinitions;

	Statement::Ptr rootTree;
	UriLocationTree::Ptr locationTree;
	Scope::Ptr rootScope;
	jit::FunctionCollectionBase::Ptr borrowedRoot;
	std::vector<MoveTarget> moveTargets;
	std::atomic<const MoveTarget*> pendingMove { nullptr };
	std::atomic<uint64_t> moveFrameId { 0 };
	std::atomic<uint64_t> pausedFrameId { 0 };
	std::atomic<const Statement*> pausedFunction { nullptr };
	std::atomic<Statement*> pausedStatement { nullptr };
	const Statement* skipMovedCheckpoint = nullptr;
	const Statement* forcedMoveBranch = nullptr;
	std::atomic<unsigned int> breakpointCheckFlags { 0 };
	FunctionFrame* currentFrame = nullptr;
	uint64_t nextFrameId = 1;
	uint64_t stepTargetFrameId = 0;
	bool stepOutReady = false;
	juce::CriticalSection pendingBreakpointLock;
	Array<UriLocationTree*> functionsAt(const UriLocation& location) const;
	Array<const Statement*> resolveBreakpointTargets(const UriBreakpoint& bp) const;
	using BreakpointMap = std::unordered_map<const Statement*, UriBreakpoint>;
	BreakpointMap pendingBreakpoints, resolvedBreakpoints;
	std::atomic<bool> breakpointUpdatePending { false };

	jit::GlobalScope& globalScope;

	JUCE_DECLARE_WEAK_REFERENCEABLE(Engine);
};

} // namespace interpreter
} // namespace snex
