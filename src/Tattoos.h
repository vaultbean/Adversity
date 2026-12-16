#pragma once

#include "Util.h"

namespace Adversity
{

	struct Tattoo
	{
		std::string section;
		std::string name;
	};

	struct Group
	{
		std::vector<Tattoo> tattoos;
		std::unordered_set<std::string> tags;
	};

	class Tattoos
	{

	public:
		static void Load(std::string a_context, std::string a_pack);
		static std::vector<Group*> GetGroups(std::string a_context, std::string a_name);
	private:
		static inline std::unordered_map<std::string, std::vector<Group>> _groups;
		static inline std::unordered_set<std::string> _tags;
	};
}

namespace YAML
{
	using namespace Adversity;

	template <>
	struct convert<Group>
	{
		static bool decode(const Node& node, Group& rhs)
		{
			rhs.tattoos = Load::List<Tattoo>(node, "tattoos", "tattoo");
			const auto tags = Load::Strings(node, "tags");
			rhs.tags = std::unordered_set<std::string>{ tags.begin(), tags.end() };

			return !rhs.tattoos.empty();
		}
	};

	template <>
	struct convert<Tattoo>
	{
		static bool decode(const Node& node, Tattoo& rhs)
		{
			rhs.name = Load::Value<std::string>(node, "name", "");
			rhs.section = Load::Value<std::string>(node, "section", "");

			return !rhs.name.empty() && !rhs.section.empty();
		}
	};
}