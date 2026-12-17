/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2026 Christoph Hart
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
*   Commercial licences for using HISE in a closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licensing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licensed for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/

namespace snex
{
namespace mir_runtime
{
/** Recreate the optional analysis imports only for the concrete layouts supplied by this program.
    Writer heaps remain normal nested heap roots; the pass itself lives only on the callback stack. */
struct PortableAnalysis
{
	using Writer = analysis_binding::Writer;
	using Reader = analysis_binding::Reader;
	using Pass = analysis_binding::Pass;

	static std::map<String, void*> imports(const mir::LoweringInput& input)
	{
		std::map<String, void*> result;
		for (const auto& layout : input.dataLayouts)
		{
			const auto id = layout.getProperty("CanonicalID", layout["ID"]).toString();
			if (id == "MonoSample" || id == "StereoSample")
			{
				const bool mono = id == "MonoSample";
				const auto size = mono ? sizeof(MonoSample) : sizeof(StereoSample);
				const auto field = mono ? offsetof(MonoSample, analysisData) : offsetof(StereoSample, analysisData);
				if ((int64)layout["NumBytes"] != (int64)size
				    || (int64)layout.getChildWithProperty("ID", "analysisData")["offset"] != (int64)field)
					throw String("Incompatible sample layout, re-export required: ") + id;
			}
			if (id == "AnalysisPass")
			{
				if ((int64)layout["NumBytes"] != sizeof(Pass))
					throw String("Incompatible analysis pass layout");

				result.emplace("AnalysisPass_AnalysisPass_v", (void*)Pass::construct);
				result.emplace("AnalysisPass__destAnalysisPass_v", (void*)Pass::destroy);
				result.emplace("AnalysisPass_start_vp_ExternalData", (void*)Pass::bind);
				result.emplace("AnalysisPass_next_i", (void*)Pass::advance);
				result.emplace("AnalysisPass_file_p", (void*)Pass::source);
				result.emplace("AnalysisPass_select_vii", (void*)Pass::select);
				result.emplace("AnalysisPass_dimensions_vii", (void*)Pass::dimensions);
				result.emplace("AnalysisPass_begin_iii", (void*)Pass::child);
				result.emplace("AnalysisPass_ok_i", (void*)Pass::healthy);
				result.emplace("AnalysisPass_specs_p", (void*)Pass::prepare);
				result.emplace("AnalysisPass_commit_ii", (void*)Pass::publish);
				result.emplace("AnalysisPass_nextBlock_i", (void*)Pass::chunk);
				result.emplace("AnalysisPass_block_p", (void*)Pass::process);
				continue;
			}

			const bool writer = id.startsWith("AnalysisWriter<");
			if (!writer && !id.startsWith("AnalysisReader<"))
				continue;

			const auto prefix = mir::MirDescriptorHelpers::getMangledMirIdentifier(NamespacedIdentifier::fromString(id)) + "_";
			const auto size = writer ? sizeof(Writer) : sizeof(Reader);
			const auto elements = layout.getChildWithProperty("ID", "elements");
			const auto offsets = layout.getChildWithProperty("ID", "offsets");
			const auto bytes = (int64)layout["NumBytes"];
			const auto dataOffset = writer ? offsetof(Writer, elements) : offsetof(Reader, elements);
			if (!elements.isValid() || (int64)elements["offset"] != dataOffset || bytes < (int64)size
			    || (offsets.isValid() && ((int64)offsets["offset"] != size || bytes < (int64)(size + 16))))
				throw String("Incompatible analysis layout: ") + id;

			if (writer)
			{
				const auto discard = layout.getChildWithProperty("ID", "discard");
				const auto start = (int64)(size + (offsets.isValid() ? sizeof(Types::HeapStorage) : 0));
				if (!discard.isValid() || (int64)discard["offset"] != start || (int64)discard["size"] <= 0
				    || (int64)discard["size"] > bytes - start)
					throw String("Incompatible analysis discard layout: ") + id;

				result.emplace(prefix + "setExternalData_vp_ExternalData_i", (void*)Writer::bind);
				result.emplace(prefix + "flushElements_vi", (void*)Writer::advance);
				result.emplace(prefix + "flushAnalysis_v", (void*)Writer::request);
				result.emplace(prefix + "fail_v", (void*)Writer::fail);
				result.emplace(prefix + "currentSlot_p", (void*)Writer::current);
				if (offsets.isValid())
				{
					result.emplace(prefix + "setNumSegments_vi", (void*)Writer::allocate);
					result.emplace(prefix + "flushSegment_v", (void*)Writer::segment);
				}
			}
			else
			{
				result.emplace(prefix + "setExternalData_vp_ExternalData_i", (void*)Reader::bind);
				result.emplace(prefix + "isValid_i", (void*)Reader::isValid);
				result.emplace(prefix + "referTo_vp_MonoSample", (void*)Reader::refer<1>);
				result.emplace(prefix + "referTo_vp_StereoSample", (void*)Reader::refer<2>);
				if (offsets.isValid())
				{
					if (bytes < (int64)(size + sizeof(Reader::Index)))
						throw String("Incompatible analysis segment layout: ") + id;
					result.emplace(prefix + "getNumSegments_i", (void*)Reader::size);
					result.emplace(prefix + "getSegment_pi", (void*)Reader::segment);
				}
			}
		}
		return result;
	}
};

/** Recover native placements from typed layouts, never from serialized hook pointers or live data. */
struct PortableInlineRoots
{
	using Info = scriptnode::NativeNodeInfo;
	struct Placement
	{
		String root;
		size_t offset;
		const Info* info;
	};

	static const Info& heapInfo()
	{
		using Owner = Types::HeapStorage;
		static const auto info = []
		{
			Info result;
			result.size = sizeof(Owner);
			result.alignment = alignof(Owner);
			result.construct = [](void* p) { new (p) Owner(); };
			result.destruct = [](void* p) { static_cast<Owner*>(p)->~Owner(); };
			return result;
		}();
		return info;
	}

	static bool isHeap(const ValueTree& layout)
	{
		return layout.hasProperty("ElementAlignment") || layout["ID"].toString().startsWith("heap<")
		       || layout["CanonicalID"].toString().startsWith("heap<");
	}

	using Layouts = std::map<String, ValueTree>;

	static void checkHeapLayout(const ValueTree& layout, const Layouts& layouts)
	{
		auto stride = (size_t)(int64)layout["ElementSize"];
		auto alignment = (size_t)(int64)layout["ElementAlignment"];
		auto element = layout.getChildWithName("TemplateParameter")["Type"].toString();
		size_t expected = 0;
		if (element == "int" || element == "float")
			expected = 4;
		else if (element == "double")
			expected = 8;
		else if (auto found = layouts.find(element); found != layouts.end())
		{
			const auto& child = found->second;
			expected = (size_t)(int64)child.getProperty("NumBytes", child["size"]);
		}

		auto count = layout.getChildWithProperty("ID", "size");
		auto data = layout.getChildWithProperty("ID", "data");
		if (expected != stride || !Types::HeapStorage::supportsLayout(stride, alignment)
		    || (size_t)(int64)layout["size"] != sizeof(Types::HeapStorage)
		    || !count.hasType("Member") || count["type"].toString() != "int"
		    || (int64)count["offset"] != offsetof(Types::HeapStorage, size_)
		    || !data.hasType("Member") || data["type"].toString() != "void*"
		    || (int64)data["offset"] != offsetof(Types::HeapStorage, data))
			throw String("Invalid portable heap element layout: ") + layout["ID"].toString();
	}

	static std::vector<Placement> collect(const mir::LoweringInput& input, const StringArray& labels,
	                                      const PortableFFT* fft);
};

std::vector<PortableInlineRoots::Placement> PortableInlineRoots::collect(const mir::LoweringInput& input,
                                                                        const StringArray& labels,
                                                                        const PortableFFT* fft)
{
	std::vector<Placement> placements;
	std::set<String> required;
	bool heapImport = false;
	for (const auto& label : labels)
	{
		if (fft != nullptr && fft->imports.count(label))
			required.insert(label.upToFirstOccurrenceOf("_", false, false));
		heapImport |= mir::MirDescriptorHelpers::getHeapImports().count(label) != 0;
	}
	const bool analysis = labels.contains("AnalysisPass_AnalysisPass_v");
	if (!fft && !heapImport && !analysis && std::none_of(input.dataLayouts.begin(), input.dataLayouts.end(), isHeap))
		return placements;

	// The same layout can describe several global instances. Resolve aliases before walking members.
	Layouts layouts;
	for (const auto& layout : input.dataLayouts)
	{
		layouts.emplace(layout["ID"].toString(), layout);
		if (layout.hasProperty("CanonicalID"))
			layouts.emplace(layout["CanonicalID"].toString(), layout);
	}

	for (const auto& layout : input.dataLayouts)
		if (isHeap(layout))
			checkHeapLayout(layout, layouts);

	bool foundHeap = false;
	std::set<String> resolved;
	auto visit = [&](auto& self, const ValueTree& layout, const String& root, size_t base, size_t extent) -> void
	{
		const auto owner = layout["ID"].toString();
		if (isHeap(layout))
		{
			const auto& info = heapInfo();
			checkHeapLayout(layout, layouts);
			if (extent != info.size || base % info.alignment != 0)
				throw String("Incompatible portable heap layout: ") + root;
			placements.push_back({ root, base, &info });
			foundHeap = true;
			return;
		}

		// Compact spans store one child layout rather than an item per element.
		if (layout.hasProperty("NumElements") && layout.hasProperty("ElementSize"))
		{
			auto child = layout.getChildWithName("DataLayout");
			const auto count = (size_t)(int64)layout["NumElements"];
			const auto stride = (size_t)(int64)layout["ElementSize"];
			if (!child.isValid() || stride < sizeof(Types::HeapStorage) || count <= 16
			    || extent > PortableAst::maxBytes || count != extent / stride || extent % stride != 0
			    || extent != (size_t)(int64)layout["size"])
				throw String("Invalid portable heap span: ") + root;
			for (size_t i = 0; i < count; ++i)
				self(self, child, root, base + i * stride, stride);
			return;
		}

		bool hasEngine = false;
		for (const auto& member : layout)
		{
			if (!member.hasType("Member") && !member.hasType("Item"))
				continue;
			auto child = member.getChildWithName("DataLayout");
			if (!child.isValid())
				continue;
			const auto type = child["ID"].toString();
			const auto offset = (size_t)(int64)member["offset"];
			const auto size = (size_t)(int64)member["size"];
			const auto* engineInfo = fft && fft->engines.count(type) ? &fft->engines.at(type) : nullptr;
			if (engineInfo == nullptr)
			{
				// An invalid enclosing extent must not hide another native object of an already resolved type.
				if (offset > extent || size > extent - offset)
					self(self, child, root, base, 0);
				else
					self(self, child, root, base + offset, size);
				continue;
			}
			const auto& engine = *engineInfo;
			if (hasEngine || member["ID"].toString() != "engine" || !owner.startsWith(engine.labelRoot)
			    || offset > extent || size > extent - offset || size != engine.size
			    || (size_t)(int64)child["NumBytes"] != size || (base + offset) % engine.alignment != 0)
				throw String("Incompatible portable FFT engine layout: ") + type;
			hasEngine = true;
			placements.push_back({ root, base + offset, &engine });
			resolved.insert(type);
		}
		if (fft && !hasEngine)
			for (const auto& entry : fft->engines)
				if (owner.startsWith(entry.second.labelRoot))
					throw String("Missing portable FFT engine member: ") + owner;
	};

	auto scan = [&](auto& self, const ValueTree& node, bool local) -> void
	{
		if (node.hasType("ComplexTypeDefinition"))
		{
			const auto type = node["Type"].toString();
			const auto size = (int64)node["NumBytes"];
			if (analysis && type == "AnalysisPass")
			{
				if (!local || size != (int64)sizeof(analysis_binding::Pass))
					throw String("Incompatible portable analysis pass");
			}
			else if (fft && fft->sessions.count(type))
			{
				if (!local || size != (int64)fft->sessions.at(type))
					throw String("Incompatible portable FFT session layout: ") + type;
				resolved.insert(type);
			}
			else if (!local && size > 0)
			{
				auto layout = layouts.find(type);
				if (layout != layouts.end())
				{
					for (auto id : StringArray::fromTokens(node["Ids"].toString(), ",", ""))
					{
						if (id.trim().isEmpty())
							continue;
						auto symbol = NamespacedIdentifier::fromString(id.trim());
						visit(visit, layout->second, mir::MirDescriptorHelpers::getMangledMirIdentifier(symbol),
						      0, (size_t)size);
					}
				}
			}
		}
		for (const auto& child : node)
			self(self, child, local || node.hasType("Function") || node.hasType("ClassStatement") || node.hasType("Class"));
	};
	scan(scan, input.ast, false);
	if (heapImport && !foundHeap)
		throw String("Missing portable heap storage");
	for (const auto& type : required)
		if (!resolved.count(type))
			throw String("Missing portable FFT storage: ") + type;
	return placements;
}
} // namespace mir_runtime
} // namespace snex
