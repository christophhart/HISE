namespace scriptnode
{
namespace dsl
{

struct Base : public ReferenceCountedObject
{
	Base(int index_) :
		index(index_)
	{}

	Base(const TokenLocation& l) :
		index(l.location - l.program)
	{}

	int getCharIndex() const { return index; }

	int index;
	String comment;

	virtual Identifier getId() const = 0;
};

struct GraphAST : public Base
{
	using Ptr = ReferenceCountedObjectPtr<GraphAST>;

	GraphAST(const TokenLocation& l) :
		Base(l)
	{};

	GraphAST(int index) :
		Base(index)
	{};

	enum class ContainerType
	{
		Undefined,
		Chain,
		Split,
		Multi
	};

	enum PropertyFormat
	{
		BracedList = 0x01, // only used by metadata
		TemplateParameter = 0x02,
		Parenthesis = 0x04,
		TemplateOrParen = 0x04 | 0x02
	};

	struct PropertyItem : public Base
	{
		using Key = std::pair<int, Identifier>;

		PropertyItem(const TokenLocation& l) :
			Base(l)
		{};

		PropertyItem(int index) :
			Base(index)
		{};

		using Ptr = ReferenceCountedObjectPtr<PropertyItem>;
		using List = ReferenceCountedArray<PropertyItem>;

		Identifier getId() const override { return key.first == -1 ? key.second : Identifier("t" + String(key.first)); }

		static var getPropertyValue(const List& properties, const Key& k, const var& defaultValue)
		{
			for (const auto& p : properties)
			{
				if (k.first != -1 && p->key.first == k.first)
					return p->value;

				if (p->key.second == k.second)
					return p->value;
			}

			return defaultValue;
		}

		PropertyFormat format;
		Key key; // first == index in template definition, id supplied -> -1
		var value;
	};

	struct ParameterItem : public Base
	{
		using Ptr = ReferenceCountedObjectPtr<ParameterItem>;
		using List = ReferenceCountedArray<ParameterItem>;

		ParameterItem(const TokenLocation& l) :
			Base(l)
		{}

		ParameterItem(int index) :
			Base(index)
		{};

		Identifier getId() const override
		{
			return scheme.info.getId();
		}

		docs::Parameter scheme;
	};

	struct NodeItem : public Base
	{
		enum class PathFormat
		{
			DocScheme,
			FactoryPath
		};

		NodeItem(const TokenLocation& l) :
			Base(l)
		{};

		NodeItem(int index) :
			Base(index)
		{};

		using Ptr = ReferenceCountedObjectPtr<NodeItem>;
		using List = ReferenceCountedArray<NodeItem>;

		virtual ~NodeItem() = default;

		Identifier getId() const override { return nodeId; }
		virtual String getFactoryPath(PathFormat f) const = 0;

		Identifier nodeId;
		ParameterItem::List parameters;
		PropertyItem::List properties;
		NodeItem::List children;

		docs::Node scheme;
	};

	struct LibraryNodeItem : public NodeItem
	{
		LibraryNodeItem(const TokenLocation& l) :
			NodeItem(l)
		{};

		LibraryNodeItem(int index) :
			NodeItem(index)
		{};

		String getFactoryPath(PathFormat) const override
		{
			String p;
			p << factoryId << "." << nodeType;
			return p;
		}

		Identifier factoryId;
		Identifier nodeType;
	};

	struct WrapNodeItem : public NodeItem
	{
		WrapNodeItem(const TokenLocation& l) :
			NodeItem(l)
		{};

		WrapNodeItem(int index) :
			NodeItem(index)
		{};

		bool parseFactoryPath(const String& factoryPath)
		{
			const auto factor = factoryPath.dropLastCharacters(1).getTrailingIntValue();
			if (factor <= 0 || factoryPath != "container.oversample" + String(factor) + "x")
				return false;


			PropertyItem::Ptr p = new PropertyItem(index);
			p->key = { 0, "factor" };
			p->value = factor;
			p->format = PropertyFormat::TemplateParameter;
			properties.add(p);
			wrapType = "oversample";
			return true;
		}

		String getFactoryPath(PathFormat f) const override
		{
			String p;

			if (f == PathFormat::FactoryPath)
			{
				p << "container.";

				// TODO: this is hardcoded but ideally that logic comes from the scheme?
				auto oversamplingFactor = (int)PropertyItem::getPropertyValue(properties, { 0, "factor" }, 2);
				p << wrapType << String(oversamplingFactor) << "x";
			}
			else
			{
				p << "wrap." << wrapType;
			}

			return p;
		}

		Identifier wrapType;
	};

	struct ContainerNodeItem : public NodeItem
	{
		ContainerNodeItem(TokenLocation& l) :
			NodeItem(l)
		{};

		ContainerNodeItem(int index) :
			NodeItem(index)
		{};

		String getFactoryPath(PathFormat f) const override
		{
			String p;
			p << "container.";

			switch (type)
			{
			case ContainerType::Chain: p << "chain"; break;
			case ContainerType::Multi: p << "multi"; break;
			case ContainerType::Split: p << "split"; break;
			}
			return p;
		}

		ContainerType type = ContainerType::Undefined;
	};

	struct GraphItem : public Base
	{
		GraphItem(const TokenLocation& l) :
			Base(l)
		{};

		GraphItem(int index) :
			Base(index)
		{};

		using Ptr = ReferenceCountedObjectPtr<GraphItem>;
		using List = ReferenceCountedArray<GraphItem>;

		Identifier getId() const override { return id; }

		Identifier id;
		PropertyItem::List properties;
		NodeItem::List nodes;
	};

	struct MetadataItem : public Base
	{
		MetadataItem(const TokenLocation& l) :
			Base(l)
		{};

		MetadataItem(int index) :
			Base(index)
		{};

		using Ptr = ReferenceCountedObjectPtr<MetadataItem>;
		using List = ReferenceCountedArray<MetadataItem>;

		Identifier getId() const override { return id; }

		Identifier id;
		PropertyItem::List properties;
	};

	Identifier getId() const override { return id; }

	Identifier id;
	GraphItem::Ptr graph;
	MetadataItem::Ptr metadata;
};

} // namespace dsl
} // namespace scriptnode
