#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace hise
{
namespace mcp
{
using namespace juce;

struct Registry::Impl
{
	struct Tool
	{
		String name;
		Callback callback;
		Preflight check;
		Policy policy;
		ValidatedJSON input { nullptr }, output { nullptr };
		var descriptor { new DynamicObject() };
		bool hasOutput = false;

		Result define(const Identifier& key, const var& schema, ValidatedJSON& root)
		{
			if (auto r = ValidatedJSON::Schema::importSchema(root, key, schema); r.failed())
				return r;

			var exported;
			if (auto r = ValidatedJSON::Schema::exportSchema(exported, root); r.failed())
				return r;

			if (exported["type"].toString() != "object")
				return Result::fail(key.toString() + " must describe an object");

			descriptor.getDynamicObject()->setProperty(key, exported);
			return Result::ok();
		}
	};

	// Entries are append-only. Their addresses remain stable after releasing the catalog lock.
	CriticalSection catalogLock;
	OwnedArray<Tool> tools;

	Tool* find(const String& name) const
	{
		const ScopedLock lock(catalogLock);
		for (auto* tool : tools)
			if (tool->name == name)
				return tool;

		return nullptr;
	}

	// Only access under Execution. Even a failed write may have changed the target.
	uint64 revision = 1;
	std::mutex gate;
	std::condition_variable released;
	std::thread::id owner;
	bool waiting = false;

	struct Execution
	{
		explicit Execution(Impl& state) : registry(state) {}

		bool enter(const Context& context)
		{
			std::unique_lock<std::mutex> lock(registry.gate);
			const auto self = std::this_thread::get_id();
			if (registry.waiting || registry.owner == self)
				return false;

			// Reserve at most one waiting worker. Cancellation does not signal this condition.
			const ScopedValueSetter<bool> reservation(registry.waiting, true);
			while (registry.owner != std::thread::id())
			{
				if (context.shouldStop())
					return false;

				registry.released.wait_for(lock, std::chrono::milliseconds(5));
			}

			registry.owner = self;
			entered = true;
			return true;
		}

		~Execution()
		{
			if (entered)
			{
				std::lock_guard<std::mutex> lock(registry.gate);
				registry.owner = {};
				registry.released.notify_one();
			}
		}

		Impl& registry;
		bool entered = false;
	};

	static var result(const String& text, bool isError, const var& structured = {})
	{
		var block(new DynamicObject());
		block.getDynamicObject()->setProperty("type", "text");
		block.getDynamicObject()->setProperty("text", text);
		var response(new DynamicObject());
		auto* object = response.getDynamicObject();
		object->setProperty("content", Array<var> { block });
		object->setProperty("isError", isError);
		if (!isError)
			object->setProperty("structuredContent", structured);
		return response;
	}

	static var stopped()
	{
		return result("Tool call cancelled or deadline exceeded", true);
	}

	static var diagnostic(const String& name, const String& message, const String& detail)
	{
		Logger::writeToLog("MCP tool " + name + ": " + message + ": " + detail);
		return result(message, true);
	}

	static Result validate(ValidatedJSON& schema, const var& data)
	{
		ValidatedJSON::ScopedEvaluator evaluation(schema);
		schema = data;
		return schema.getResult();
	}

	var invoke(Tool& tool, const var& arguments, const Context& context, CallControl* control)
	{
		if (auto error = ValidatedJSON::Schema::checkJSON(arguments, "arguments"); !error.wasOk())
			return result("Invalid arguments: " + error.getErrorMessage(), true);

		const auto input = arguments.clone();
		if (auto r = validate(tool.input, input); r.failed())
			return result("Invalid arguments: " + r.getErrorMessage(), true);

		if (tool.check)
			if (auto r = tool.check(input); r.failed())
				return result("Invalid arguments: " + r.getErrorMessage(), true);

		if (context.shouldStop())
			return stopped();

		if (control != nullptr)
		{
			if (control->revision != 0 && control->revision != revision)
				return result("Target changed since confirmation was requested", true);

			if (control->validateOnly)
			{
				control->revision = revision;
				return result("Validated", false, var(new DynamicObject()));
			}
			control->dispatched = true;
		}
		if (!tool.policy.readOnly)
			++revision;

		var output;
		const auto status = tool.callback(context, input, output);
		if (status.failed())
			return result(status.getErrorMessage(), true);

		if (context.shouldStop())
			return stopped();

		if (auto error = ValidatedJSON::Schema::checkJSON(output, "output"); !error.wasOk())
			return diagnostic(tool.name, "Invalid tool output", error.getErrorMessage());

		if (tool.hasOutput)
		{
			if (auto r = validate(tool.output, output); r.failed())
				return diagnostic(tool.name, "Invalid tool output", r.getErrorMessage());
		}
		else if (output.getDynamicObject() == nullptr)
			return diagnostic(tool.name, "Invalid tool output", "Expected an object");

		const auto snapshot = output.clone();
		const auto text = JSON::toString(snapshot, true, 17);
		return context.shouldStop() ? stopped() : result(text, false, snapshot);
	}
};

Registry::Registry() : impl(std::make_unique<Impl>()) {}
Registry::~Registry() = default;

Result Registry::add(const String& name, const String& description, const var& inputSchema,
                     const var& outputSchema, Callback callback, Policy policy, Preflight check)
{
	if (name.isEmpty() || name.length() > 128
		|| !name.containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-"))
		return Result::fail("Invalid MCP tool name: " + name);

	if (!callback)
		return Result::fail("Missing callback for " + name);

	auto tool = std::make_unique<Impl::Tool>();
	tool->name = name;
	tool->callback = std::move(callback);
	tool->policy = policy;
	tool->check = std::move(check);
	tool->descriptor.getDynamicObject()->setProperty("name", name);
	tool->descriptor.getDynamicObject()->setProperty("description", description);
	if (auto r = tool->define("inputSchema", inputSchema, tool->input); r.failed())
		return r;

	tool->hasOutput = !outputSchema.isVoid();
	if (tool->hasOutput)
		if (auto r = tool->define("outputSchema", outputSchema, tool->output); r.failed())
			return r;

	const ScopedLock lock(impl->catalogLock);
	if (contains(name))
		return Result::fail("Duplicate MCP tool: " + name);

	impl->tools.add(tool.release());
	return Result::ok();
}

var Registry::list() const
{
	const ScopedLock lock(impl->catalogLock);
	Array<var> descriptors;
	for (auto* tool : impl->tools)
		descriptors.add(tool->descriptor.clone());
	return descriptors;
}

bool Registry::contains(const String& name) const
{
	return impl->find(name) != nullptr;
}

Policy Registry::policyFor(const String& name) const
{
	if (auto* tool = impl->find(name))
		return tool->policy;
	return {};
}

var Registry::call(const String& name, const var& arguments, const Context& context, CallControl* control)
{
	// The protocol handler uses contains() to report unknown names as JSON-RPC errors.
	auto* tool = impl->find(name);
	if (tool == nullptr)
		return {};

	Impl::Execution execution(*impl);
	if (context.shouldStop())
		return Impl::stopped();
	if (!execution.enter(context))
		return context.shouldStop() ? Impl::stopped() : Impl::result("Tool execution busy", true);
	if (context.shouldStop())
		return Impl::stopped();

	try
	{
		return impl->invoke(*tool, arguments, context, control);
	}
	catch (const ValidatedJSON::Error& error)
	{
		return Impl::diagnostic(name, "Tool validation exception", error.getErrorMessage());
	}
	catch (const String& error)
	{
		return Impl::diagnostic(name, "Tool execution exception", error);
	}
	catch (const std::exception& error)
	{
		return Impl::diagnostic(name, "Tool execution exception", String::fromUTF8(error.what()));
	}
	catch (...)
	{
		return Impl::diagnostic(name, "Tool execution exception", "Unknown exception");
	}
}
}
}
