namespace snex::docs::parameter
{
inline auto call(const juce::String& summary, const juce::String& value)
{
	return Method("call").withDescription(summary).withArgument("double", "value", value);
}

inline auto connection(const juce::String& name, const juce::String& summary)
{
	return Class(name).withInclude("parameter")
		.withDescription(summary + " Bind the receiving node with `connect<0>()` before calling `call()`.")
		.withTypeTemplateParameter("NodeType", "Node that implements `setParameter<ParameterIndex>(double)`.")
		.withIntTemplateParameter("ParameterIndex", "Declared index on the target node, not a connection slot.")
		.withMember("const pointer", "target", "Borrowed node address. Initially null; bind it with `connect<0>()`.")
		.withMethod(Method("connect")
			.withDescription("Binds or replaces the target without sending a value.")
			.withIntTemplateParameter("Index", "Use 0 for the only connection slot.")
			.withArgument("NodeType&", "target", "Keep this node alive for as long as the connection is in use."));
}

namespace empty
{
inline auto create()
{
	/** @class parameter::empty
	 *  Use as the first container argument when no controls need to be exposed. There is no valid parameter index,
	 *  but you can still access processors with `get()`.
	 */
	return Class("parameter::empty").withInclude("parameter")
		.withMethod(call("Discards the update without changing any node.", "Ignored input value."));
}
}

namespace plain
{
inline auto create()
{
	return connection("parameter::plain", "Use when the input is already in the target parameter's units.")
		.withMethod(call("Forwards the value unchanged if a target is connected.", "Value in the target's range."));
}
}

namespace expression
{
inline auto create()
{
	return connection("parameter::expression", "Apply a custom calculation to each update before it reaches the node.")
		.withTypeTemplateParameter("ExpressionClass", "Provide `static double op(double input)` in this class.")
		.withMethod(call("Sends the result of `ExpressionClass::op` to the connected node.",
		                 "Input to the calculation, before conversion."));
}
}

namespace from0To1
{
inline auto create()
{
	return connection("parameter::from0To1", "Map a normalised control to the target's native units.")
		.withTypeTemplateParameter("RangeClass", "Target range with `static double from0To1(double input)`.")
		.withMethod(call("Expands the input through `RangeClass::from0To1` for the connected node.",
		                 "Normalised position from 0 to 1."));
}
}

namespace to0To1
{
inline auto create()
{
	return connection("parameter::to0To1", "Drive a normalised target from a control in physical units.")
		.withTypeTemplateParameter("RangeClass", "Input range with `static double to0To1(double input)`.")
		.withMethod(call("Sends the normalised result of `RangeClass::to0To1` to the connected node.",
		                 "Value in the input range's units."));
}
}

namespace chain
{
inline auto create()
{
	/** @class parameter::chain
	 *  Drive several targets from one control. Connect each slot separately and use `parameter::from0To1` for
	 *  targets that need different output ranges.
	 *  @param InputRange: Normalise the shared input with `static double to0To1(double input)`.
	 *  @param Parameters: One or more connections accepting a normalised value.
	 */
	return Class("parameter::chain").withInclude("parameter")
		.withTypeTemplateParameter("InputRange", "")
		.withVariadicTypeTemplateParameter("Parameters", "")
		/** @method parameter::chain.get
		 *  Access an individual connection without updating the others.
		 *  @param Index: Zero-based position in `Parameters`, excluding `InputRange`.
		 *  @returns Borrowed reference to the connection type at that position.
		 */
		.withMethod(Method("get")
			.withIntTemplateParameter("Index", "")
			.withReturnType("auto&", ""))
		/** @method parameter::chain.connect
		 *  Forwards the binding to one connection in the chain.
		 *  @param Index: Zero-based connection position in `Parameters`.
		 *  @param target: Live node matching the selected connection's target type.
		 */
		.withMethod(Method("connect")
			.withIntTemplateParameter("Index", "")
			.withArgument("auto&", "target", ""))
		.withMethod(call("Normalises the input once and calls every connection in declaration order.",
		                 "Control value in `InputRange` units."));
}
}

namespace list
{
inline auto create()
{
	/** @class parameter::list
	 *  Expose independently addressable controls on a container. Unlike `parameter::chain`, each update reaches
	 *  only the selected entry. Bind targets through `get<Index>()`.
	 *  @param Parameters: One or more parameter classes in control index order.
	 */
	return Class("parameter::list").withInclude("parameter")
		.withVariadicTypeTemplateParameter("Parameters", "")
		/** @method parameter::list.get
		 *  Select a connection to configure its target.
		 *  @param Index: Zero-based position in `Parameters`.
		 *  @returns Borrowed reference to the parameter object stored at that position.
		 */
		.withMethod(Method("get")
			.withIntTemplateParameter("Index", "")
			.withReturnType("auto&", ""))
		/** @method parameter::list.call
		 *  Calls one entry without changing the other controls.
		 *  @param P: Zero-based list position, not the target's parameter index.
		 *  @param value: Input in the selected connection's units, before conversion.
		 */
		.withMethod(Method("call")
			.withIntTemplateParameter("P", "")
			.withArgument("double", "value", ""));
}
}
}

namespace snex::docs::container
{
inline auto processors(Class owner)
{
	auto result = owner.withInclude("container")
		.withTypeTemplateParameter("ParameterClass", "Include `<parameter>` and choose `parameter::empty`, "
		                           "a single connection or `parameter::list` for independent controls.")
		.withVariadicTypeTemplateParameter("ProcessorTypes", "One or more native or `SNEX_NODE` processors in order. "
		                                   "Match the first processor's channel count if fixed.")
		.withMember("ParameterClass", "parameters", "Owned connections. Bind their targets before sending updates.")
		.withMethod(Method("get")
			.withDescription("Select a processor to configure it or bind it to a control.")
			.withIntTemplateParameter("Index", "Zero-based processor position, excluding `ParameterClass`.")
			.withReturnType("auto&", "Borrowed reference to the node exposed by the selected processor."))
		.withMethod(Method("getParameter")
			.withDescription("Access a control to connect its target. `parameter::empty` has no controls.")
			.withIntTemplateParameter("Index", "Zero-based list position or 0 for a single parameter class.")
			.withReturnType("auto&", "Reference to the stored list entry or the single parameter object."))
		.withMethod(Method("setParameter")
			.withDescription("Send an update through one control. `parameter::empty` has no valid index.")
			.withIntTemplateParameter("P", "Zero-based list position or 0 for a single parameter class.")
			.withArgument("double", "value", "Control input before the selected connection's conversion."))
		.withMethod(Method("prepare").withDescription("Prepare each processor before audio processing starts.")
			.withArgument("PrepareSpecs", "specs", "Audio and voice settings shared by the processors."))
		.withMethod(Method("reset").withDescription("Clear the processing state of every child."))
		.withMethod(Method("handleHiseEvent").withDescription("Pass the same event to each processor in order.")
			.withArgument("HiseEvent&", "e", "Incoming event, including any changes made by earlier processors."));

	for (int channels : { 1, 2 })
	{
		auto count = juce::String(channels);
		auto process = Method("process").withDescription("Pass the audio block through the processors in place.")
			.withArgument("ProcessData<" + count + ">&", "data", "Writable channels and events for this block.");
		auto frame = Method("processFrame").withDescription("Process one sample per channel in place.")
			.withArgument("span<float, " + count + ">&", "frame", "Writable samples in channel order.");
		if (channels == 2)
		{
			process = process.withAvailability("Requires stereo support in the host.");
			frame = frame.withAvailability("Requires stereo support in the host.");
		}
		result = result.withMethod(process).withMethod(frame);
	}
	return result;
}

namespace chain
{
inline auto create()
{
	/** @class container::chain
	 *  Process audio in series, with each node receiving the previous node's output. Bind controls in the
	 *  constructor: parameter slots and processor positions are independent.
	 *  @example
	 *  ```cpp
	 *  #include <math>
	 *  #include <parameter>
	 *  #include <container>
	 *  template <int NV> struct Network: public container::chain<
	 *  	parameter::plain<math::add<NV>, 0>, math::tanh<NV>, math::add<NV>>
	 *  {
	 *  	Network() { getParameter<0>().connect<0>(get<1>()); }
	 *  };
	 *  ```
	 */
	return processors(Class("container::chain"));
}
}

namespace split
{
inline auto create()
{
	/** @class container::split
	 *  Group processors behind the same controls and callbacks as `container::chain`. Use `get<Index>()` to
	 *  configure the children.
	 *  @warning SNEX currently forwards the same audio to each child in order. It does not copy the input and sum
	 *  parallel branches.
	 */
	return processors(Class("container::split"));
}
}
}

namespace snex::docs
{
void addParameterContainerDocs(Item& root)
{
	root.children.add(parameter::empty::create().toMetadata());
	root.children.add(parameter::plain::create().toMetadata());
	root.children.add(parameter::expression::create().toMetadata());
	root.children.add(parameter::from0To1::create().toMetadata());
	root.children.add(parameter::to0To1::create().toMetadata());
	root.children.add(parameter::chain::create().toMetadata());
	root.children.add(parameter::list::create().toMetadata());
	root.children.add(container::chain::create().toMetadata());
	root.children.add(container::split::create().toMetadata());
}
}
