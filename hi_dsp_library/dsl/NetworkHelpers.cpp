namespace scriptnode
{
namespace dsl
{

struct NetworkHelpers
{
	struct PropertyItem
	{
		Identifier id;
		bool isNodeProperty = false;

	};

	static PropertyItem convertPropertyId(bool getAstId, const Identifier& id)
	{
		const Identifier channels("fixChannels");
		if (id == (getAstId ? PropertyIds::CompileChannelAmount : channels))
			return { getAstId ? channels : PropertyIds::CompileChannelAmount, false };

		return { id, false };
	}
};

} // namespace dsl
} // namespace scriptnode
