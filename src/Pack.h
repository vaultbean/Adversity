#pragma once

#include "Event.h"
#include "Util.h"

namespace Adversity
{
	class Pack
	{
	public:
		inline void Init(std::string a_context, std::string a_id) {
			if (_context.empty()) {
				_context = a_context;
				_id = a_id; 
			}
			if (_name.empty()) {
				_name = a_id.substr(a_id.find('/') + 1);
			}
		}
		inline RE::TESQuest* GetQuest() { return _quest; }
		inline std::string GetId() { return _id; }
		inline std::string GetContext() { return _context; }
		inline std::string GetName() { return _name; }
		std::vector<Event> events;
	private:
		std::string _id;
		std::string _name;
		RE::TESQuest* _quest;
		std::string _context;

		friend struct YAML::convert<Pack>;
	};
}

namespace YAML
{
	using namespace Adversity;

	template <>
	struct convert<Pack>
	{
		static bool decode(const Node& node, Pack& rhs)
		{
			// a pack runs on its quest: without it (usually its mod isn't installed) the pack is skipped. Its events load one by one
			rhs._name = Load::Value<std::string>(node, "name", "");

			const auto questEdid = Load::Value<std::string>(node, "quest", "");
			rhs._quest = questEdid.empty() ? nullptr : RE::TESForm::LookupByEditorID<RE::TESQuest>(questEdid);
			if (!rhs._quest) {
				logger::error("{}: pack skipped, {}", Load::Where(), questEdid.empty() ? "it names no quest" : "its quest " + questEdid + " doesn't exist (is its mod installed?)");
				return false;
			}

			for (auto& event : Load::List<Event>(node, "events", "event")) {
				if (event.IsValid()) {
					rhs.events.push_back(std::move(event));
				}
			}

			return true;
		}
	};
}