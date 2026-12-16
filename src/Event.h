#pragma once

#include "Util.h"
#include "Meta.h"
#include "Conditions/Conditional.h"

using namespace Conditions;

namespace Adversity
{
	struct Conflict
	{
		enum Type
		{
			Unknown,
			Wear,
			Naked,
			Filth,
			Outfit,
			HeavyBondage,
			Clean
		};

		enum Location
		{
			None,
			Outside,
			Town
		};

		Type type;
		std::unordered_set<int> slots;
		std::unordered_set<Location> locations;
		bool exclusive;
		bool With(const Conflict& a_other);
	};

	class Event : public Conditional, public Meta
	{
	public:
		enum Status
		{
			Disabled,
			Enabled,
			Reserved,
			Selected,
			Paused,
			Active,
			Held  // done for now but waiting on something (e.g. a follow-up): not active, not selectable, no conflicts
			// 7-15 are reserved for the framework; contexts declare their own from 16 up, see Statuses
		};

		inline void Init(std::string a_context, std::string a_pack, ConditionParser::RefMap a_refMap)
		{
			if (_id.empty()) {
				_context = a_context;
				_packId = a_pack;
				_id = std::format("{}/{}", a_pack, Util::Lower(_name));
			}

			InitConditions(_rawConditions, a_refMap, { _context, _id });

			_rawConditions.clear();
		}
		inline std::string GetPackId() { return _packId; }
		inline std::string GetName() { return _name; }
		inline std::string GetDesc() { return _desc; }
		inline std::vector<std::string> GetTags() { return std::vector<std::string>{ _tags.begin(), _tags.end() }; }
		inline std::string GetId() const { return _id; }
		inline std::string GetContext() { return _context; }
		inline int GetSeverity() { return _severity; }
		inline bool CanOffer(int a_severity) { return a_severity == _severity || _scales.contains(a_severity); }
		// the highest severity up to a_severity it can be offered at, at least its own
		inline int ClampOffer(int a_severity)
		{
			int offer = _severity;
			for (const auto scale : _scales) {
				if (scale <= a_severity && scale > offer)
					offer = scale;
			}
			return offer;
		}
		inline Status GetStatus() { 
			if (!ReqsMet())
				SetStatus(Event::Status::Disabled);

			return static_cast<Status>(_global->value); 
		}
		inline void SetStatus(Status a_status)
		{
			_global->value = (float)a_status;
		}
		inline int GetRawStatus() { return static_cast<int>(GetStatus()); }
		// the core status the event's status behaves as: its own, or what its context declares for a custom one.
		// A custom status nothing declares (say the mod that set it is gone) resets the event to Enabled
		Status GetBaseStatus();
		inline bool IsActive() { return GetBaseStatus() == Status::Active; }
		bool HasTags(std::vector<std::string> a_tags, bool a_all) const;
		bool HasTag(std::string a_tag) const;
		bool Conflicts(Event* a_rule);
		bool ReqsMet();
		inline bool IsCooldownComplete() { return _timer->value <= Util::GetGameTime(); }
		inline bool SetCooldown(float a_delta) { return _timer->value = Util::GetGameTime() + a_delta; }
		inline bool IsExclusive() { return _exclusive; }
		inline bool IsValid() { return !_name.empty() && _global; }
		inline std::vector<RE::BGSKeyword*> GetKwds() { return _kwds; }
	private:
		std::string _id;
		std::string _packId;
		std::string _name;
		RE::TESGlobal* _global = nullptr;
		std::string _desc;
		std::vector<Conflict> _conflicts;
		std::unordered_set<std::string> _tags;
		std::string _context;
		std::vector<std::string> _reqs;
		std::unordered_set<std::string> _excludes;
		std::unordered_set<std::string> _compatible;

		std::vector<std::string> _rawConditions;
		
		std::vector<RE::BGSKeyword*> _kwds;

		RE::TESGlobal* _timer;
		bool _exclusive;
		int _severity;
		std::unordered_set<int> _scales;

		friend struct YAML::convert<Event>;
	};
}

namespace YAML
{
	using namespace Adversity;

	template <>
	struct convert<Conflict>
	{
		static bool decode(const Node& node, Conflict& rhs)
		{
			const auto type = Load::Value<std::string>(node, "type", "");
			rhs.type = magic_enum::enum_cast<Conflict::Type>(type, magic_enum::case_insensitive).value_or(Conflict::Type::Unknown);
			if (rhs.type == Conflict::Type::Unknown) {
				logger::warn("{}: skipped a conflict of unknown type {}", Load::Where(), type.empty() ? "(none given)" : type);
				return false;
			}

			const auto slots = Load::List<int>(node, "slots", "slot");
			rhs.slots = std::unordered_set<int>{ slots.begin(), slots.end() };
			rhs.exclusive = Load::Value<std::string>(node, "exclusive", "") == "true";

			for (const auto& loc : Load::Strings(node, "loc")) {
				if (const auto location = magic_enum::enum_cast<Conflict::Location>(loc, magic_enum::case_insensitive)) {
					rhs.locations.insert(*location);
				} else {
					logger::warn("{}: ignored unknown conflict location {}", Load::Where(), loc);
				}
			}

			return true;
		}
	};

	template <>
	struct convert<Event>
	{
		static bool decode(const Node& node, Event& rhs)
		{
			// an event is its name and its global (what tracks it); without either it's skipped, anything else just loses itself
			rhs._name = Load::Value<std::string>(node, "name", "");
			const auto global = Load::Value<std::string>(node, "global", "");
			rhs._global = global.empty() ? nullptr : RE::TESForm::LookupByEditorID<RE::TESGlobal>(global);
			if (rhs._name.empty() || !rhs._global) {
				logger::error("{}: event {} skipped, {}", Load::Where(), rhs._name.empty() ? "(no name)" : rhs._name,
					rhs._name.empty() ? "it has no name" : (global.empty() ? "it has no global" : "its global " + global + " doesn't exist"));
				return false;
			}

			rhs._desc = Load::Value<std::string>(node, "desc", "");
			rhs._severity = Load::Value<int>(node, "severity", 0);
			const auto scales = Load::List<int>(node, "scales", "scale");
			rhs._scales = std::unordered_set<int>{ scales.begin(), scales.end() };
			rhs._tags = std::unordered_set<std::string>{};
			for (const auto& tag : Load::Strings(node, "tags")) {
				rhs._tags.insert(Util::Lower(tag));
			}

			const auto timer = Load::Value<std::string>(node, "timer", "");
			if (!timer.empty()) {
				rhs._timer = RE::TESForm::LookupByEditorID<RE::TESGlobal>(timer);
				if (!rhs._timer)
					logger::warn("{}: {} has no timer, its global {} doesn't exist", Load::Where(), rhs._name, timer);
			}

			rhs._reqs = Load::Strings(node, "requirements");

			const auto excludes = Load::Strings(node, "excludes");
			rhs._excludes = std::unordered_set<std::string>{ excludes.begin(), excludes.end() };

			const auto compatible = Load::Strings(node, "compatible");
			rhs._compatible = std::unordered_set<std::string>{ compatible.begin(), compatible.end() };

			for (const auto& kwdStr : Load::Strings(node, "keywords")) {
				if (const auto& kwd = RE::TESForm::LookupByEditorID<RE::BGSKeyword>(kwdStr)) {
					rhs._kwds.push_back(kwd);
				} else {
					logger::warn("{}: {} ignored keyword {}, which doesn't exist", Load::Where(), rhs._name, kwdStr);
				}
			}

			rhs._conflicts = Load::List<Conflict>(node, "conflicts", "conflict");

			rhs._exclusive = Load::Value<std::string>(node, "exclusive", "") == "true";

			rhs._rawConditions = Load::Strings(node, "conditions");

			rhs.Read(Load::Child(node, "config"));

			logger::info("{} has {} weight", rhs._name, rhs.GetValue("weight", 0));

			return true;
		}
	};
}