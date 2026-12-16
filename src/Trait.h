#pragma once

#include "Device.h"
#include "Event.h"
#include "Meta.h"

namespace Adversity
{
	// how someone feels about events, read from a trait's or an actor's "events:" (see Actors::GetEventMultiplier). Each level is a
	// list of event names (as in the context, e.g. core/armor) or tags (tag:bondage). A level multiplies an event's weight. Their
	// "devices:" works the same way for devices (DeviceOpinions)
	class Opinions
	{
	public:
		// checked in this order, so where an event is in two levels the first wins. A name beats a tag in any level
		static constexpr auto& Levels = OpinionLevels;

		inline void Read(const YAML::Node& a_node)
		{
			// a config without "events:" has none: indexing the missing node would throw
			if (!a_node || !a_node.IsMap())
				return;
			for (std::size_t i = 0; i < Levels.size(); i++) {
				_raw[i] = Load::Strings(a_node, Levels[i].key);
			}
		}

		// event names are kept as context/name, the id an event has
		inline void Init(const std::string& a_context)
		{
			for (std::size_t i = 0; i < Levels.size(); i++) {
				_names[i].clear();
				_tags[i].clear();
				for (const auto& entry : _raw[i]) {
					if (entry.starts_with("tag:")) {
						_tags[i].push_back(Util::Lower(entry.substr(4)));
					} else {
						_names[i].insert(a_context + "/" + Util::Lower(entry));
					}
				}
			}
		}

		inline std::vector<std::string> Unmatched(const std::string& a_context, const std::vector<Event*>& a_events) const
		{
			std::vector<std::string> unmatched;
			for (const auto& level : _raw) {
				for (const auto& entry : level) {
					const auto name = Util::Lower(entry);
					const auto matches = [&](const Event* a_event) {
						return name.starts_with("tag:") ? a_event->HasTag(name.substr(4)) : a_event->GetId() == a_context + "/" + name;
					};
					if (std::ranges::none_of(a_events, matches)) {
						unmatched.push_back(entry);
					}
				}
			}
			return unmatched;
		}

		// the multiplier for an event, or none without an opinion on it
		inline std::optional<float> Of(const Event* a_event) const
		{
			for (std::size_t i = 0; i < Levels.size(); i++) {
				if (_names[i].contains(a_event->GetId()))
					return Levels[i].multiplier;
			}
			for (std::size_t i = 0; i < Levels.size(); i++) {
				for (const auto& tag : _tags[i]) {
					if (a_event->HasTag(tag))
						return Levels[i].multiplier;
				}
			}
			return std::nullopt;
		}

	private:
		std::array<std::vector<std::string>, Levels.size()> _raw;
		std::array<std::unordered_set<std::string>, Levels.size()> _names;
		std::array<std::vector<std::string>, Levels.size()> _tags;
	};

	class Trait : public Meta
	{
	public:
		inline void Init(std::string a_context, std::string a_id)
		{
			_id = a_id;
			if (_name.empty()) {
				_name = a_id;
			}
			_opinions.Init(a_context);
		}
		inline std::string GetID() const { return _id; }
		inline std::string const GetName() const { return _name; }
		inline std::string GetDesc() const { return _desc; }
		inline RE::TESFaction* const GetFaction() const { return _faction; }
		inline const Opinions& GetOpinions() const { return _opinions; }
		inline const DeviceOpinions& GetDeviceOpinions() const { return _deviceOpinions; }
		// for WeighEventsByActor: 1 if it thinks better of the event, -1 if worse, 0 without an opinion
		inline int Prefers(const Event* a_event) const
		{
			const auto multiplier = _opinions.Of(a_event);
			return !multiplier || *multiplier == 1.0f ? 0 : (*multiplier > 1.0f ? 1 : -1);
		}
	private:
		std::string _id;
		std::string _name;
		std::string _desc;
		std::string _context;
		RE::TESFaction* _faction;
		Opinions _opinions;
		DeviceOpinions _deviceOpinions;

		friend struct YAML::convert<Trait>;
	};
}

namespace YAML
{
	using namespace Adversity;

	template <>
	struct convert<Trait>
	{
		static bool decode(const Node& node, Trait& rhs)
		{
			// the faction is what holding the trait means, so a trait is nothing without one; the rest is optional (the name falls
			// back to the id in Init)
			rhs._name = Load::Value<std::string>(node, "name", "");
			rhs._desc = Load::Value<std::string>(node, "desc", "");

			const auto faction = Load::Value<std::string>(node, "faction", "");
			rhs._faction = faction.empty() ? nullptr : RE::TESForm::LookupByEditorID<RE::TESFaction>(faction);
			if (!rhs._faction) {
				logger::error("{}: trait skipped, its faction {} doesn't exist", Load::Where(), faction.empty() ? "(none given)" : faction);
				return false;
			}

			rhs._opinions.Read(Load::Child(node, "events"));
			rhs._deviceOpinions.Read(Load::Child(node, "devices"));
			rhs.Read(Load::Child(node, "data"));

			return true;
		}
	};
}