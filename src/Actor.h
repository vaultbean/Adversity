#pragma once

#include "Util.h"
#include "Trait.h"
#include "Meta.h"

namespace Adversity
{
	struct AttachedTrait
	{
		std::string id;
		int8_t rank;
		float chance;
	};

	class Actor : public Meta
	{
	public:
		Actor() = default;
		Actor(RE::Actor* a_ref) :
			_ref(a_ref), _base(a_ref->GetActorBase()) {}
		inline RE::FormID GetId() const { return _ref ? _ref->GetFormID() : (_base ? _base->GetFormID() : 0); }
		inline std::vector<AttachedTrait> GetTraits() { return _traits; }
		inline RE::Actor* GetRef() const { return _ref; }
		inline RE::TESActorBase* GetBase() const { return _base; }
		// the file it was read from, which Actors::SaveConfig writes the player's copy of
		inline const fs::path& GetFile() const { return _file; }
		inline void SetFile(fs::path a_file) { _file = std::move(a_file); }
inline bool HasTrait(const std::string& a_id) const
		{
			return std::ranges::any_of(_traits, [&](const AttachedTrait& a_attached) { return a_attached.id == a_id; });
		}
		// this actor's own opinions on events, over its traits' (see Actors::GetEventMultiplier)
		inline const Opinions& GetOpinions() const { return _opinions; }
		// and on devices, over its traits' (see Actors::GetDeviceMultiplier)
		inline const DeviceOpinions& GetDeviceOpinions() const { return _deviceOpinions; }
		inline void Init(const std::string& a_context, std::vector<Trait>& a_traits) {
			_opinions.Init(a_context);

			for (const auto& attached : _traits) {
				for (const auto& trait : a_traits) {
					logger::info("Attached: {}, Trait: {}", attached.id, trait.GetID());

					if (attached.id == trait.GetID() && Util::Random(0, 100) <= attached.chance) {
						logger::info("Adding {} to {}", trait.GetID(), Util::GetFormIDString(_base));
						
						// once: a config read again (a reload, Actors::SaveConfig) mustn't list the faction twice
						const auto faction = trait.GetFaction();
						if (_base && faction && std::ranges::none_of(_base->factions, [&](const RE::FACTION_RANK& a_rank) { return a_rank.faction == faction; })) {
							_base->factions.push_back(RE::FACTION_RANK{ faction, attached.rank });
						}

						break;
					}
				}
			}
		}
	private:
		RE::Actor* _ref{ nullptr };
		RE::TESActorBase* _base{ nullptr };
		fs::path _file;
		std::vector<AttachedTrait> _traits;
		Opinions _opinions;
		DeviceOpinions _deviceOpinions;

		friend struct YAML::convert<Actor>;
	};
}

namespace YAML
{
	using namespace Adversity;

	template<>
	struct convert<AttachedTrait>
	{
		static bool decode(const Node& node, AttachedTrait& rhs)
		{
			// "- brute" is short for "- id: brute"
			if (node.IsScalar()) {
				rhs.id = Util::Lower(node.as<std::string>(""));
				rhs.rank = 0;
				rhs.chance = 100;
			} else {
				rhs.id = Util::Lower(Load::Value<std::string>(node, "id", ""));
				rhs.rank = static_cast<int8_t>(Load::Value<int>(node, "rank", 0));
				rhs.chance = Load::Value<float>(node, "chance", 100.0f);
			}
			if (rhs.id.empty()) {
				logger::warn("{}: skipped a trait with no id", Load::Where());
				return false;
			}
			return true;
		}

		static Node encode(const AttachedTrait& rhs)
		{
			Node node;

			node["id"] = rhs.id;
			node["rank"] = rhs.rank;
			node["chance"] = rhs.chance;

			return node;
		}
	};

	template <>
	struct convert<Actor>
	{
		static bool decode(const Node& node, Actor& rhs)
		{
			// the actor is the one thing that can't be missing: a reference, or a base for every one of its references
			const auto id = Load::Value<std::string>(node, "id", "");
			rhs._ref = id.empty() ? nullptr : Util::GetFormFromString<RE::Actor>(id);
			rhs._base = rhs._ref ? rhs._ref->GetActorBase() : (id.empty() ? nullptr : Util::GetFormFromString<RE::TESActorBase>(id));
			if (!rhs._ref && !rhs._base) {
				logger::error("{}: actor skipped, {} isn't a form that's loaded", Load::Where(), id.empty() ? "its id (none given)" : id);
				return false;
			}

			rhs._traits = Load::List<AttachedTrait>(node, "traits", "trait");
			rhs._opinions.Read(Load::Child(node, "events"));
			rhs._deviceOpinions.Read(Load::Child(node, "devices"));
			rhs.Read(Load::Child(node, "data"));

			return true;
		}

		static Node encode(const Actor& rhs)
		{
			Node node;

			node["id"] = rhs._ref ? Util::GetFormIDString(rhs._ref) : Util::GetFormIDString(rhs._base);
			node["traits"] = rhs._traits;
			node["data"] = rhs.Write();

			return node;
		}
	};
}