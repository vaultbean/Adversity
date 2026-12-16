#include "Tattoos.h"
#include "Util.h"

using namespace Adversity;

void Tattoos::Load(std::string a_context, std::string a_pack)
{
	// group by group: a bad one is skipped and logged
	Util::ProcessEntities<YAML::Node>(a_context, a_pack, "tattoos", [](std::string a_id, YAML::Node a_node) {
		_groups.insert_or_assign(a_id, Load::List<Group>(a_node, "tattoo group"));
	});
}

std::vector<Group*> Tattoos::GetGroups(std::string a_context, std::string a_name)
{
	std::vector<Group*> groups;
	const auto id{ Util::Lower(std::format("{}/{}", a_context, a_name)) };
	if (!_groups.count(id)) {
		return groups;
	}

	auto& found = _groups[id];
	groups.reserve(found.size());
	for (auto& group : found) {
		groups.push_back(&group);
	}

	return groups;
}