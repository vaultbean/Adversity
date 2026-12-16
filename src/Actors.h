#pragma once

#include "Actor.h"

namespace Adversity
{
	class Actors
	{
	public:
		static void Load(std::string a_id);

		// the traits an actor has, see HeldTraits
		static inline std::vector<const Trait*> GetTraits(std::string a_context, RE::Actor* a_actor)
		{
			if (!a_actor)
				return {};

			return HeldTraits(a_context, a_actor);
		}
		static inline std::vector<std::string> GetTraitIds(std::string a_context, RE::Actor* a_actor)
		{
			std::vector<std::string> ids;
			for (const auto trait : GetTraits(a_context, a_actor)) {
				ids.push_back(trait->GetID());
			}

			return ids;
		}

		// the actors a context configures (in its Actors folder), in form ID order. With a_trait, only those that have it (see
		// HeldTraits): an actor given the trait only through its faction isn't configured, so it isn't found here
		static inline std::vector<RE::Actor*> GetActors(std::string a_context, std::string a_trait = "")
		{
			const auto id = Util::Lower(a_trait);
			const auto trait = id.empty() ? nullptr : GetTrait(a_context, id);
			std::vector<RE::Actor*> actors;
			if (!id.empty() && !trait)
				return actors;

			for (const auto& [formId, actor] : _actors[a_context]) {
				if (const auto ref = actor.GetRef(); ref && (!trait || Holds(*trait, ref, actor.HasTrait(id)))) {
					actors.push_back(ref);
				}
			}

			std::ranges::sort(actors, {}, &RE::Actor::GetFormID);
			return actors;
		}

		// the actors whose data has a_key set to a_value: from their configs, or set with abPersist (GetValue's persisted layers)
		template <typename T>
		static inline std::vector<RE::Actor*> GetActorsByValue(std::string a_context, std::string a_key, T a_value)
		{
			std::set<RE::Actor*> candidates;
			{
				std::unique_lock lock{ _locks[a_context] };
				for (const auto& [id, actor] : _actors[a_context]) {
					if (const auto ref = actor.GetRef()) {
						candidates.insert(ref);
					}
				}
				for (const auto& [id, meta] : _user[a_context]) {
					if (const auto ref = RE::TESForm::LookupByID<RE::Actor>(id)) {
						candidates.insert(ref);
					}
				}
			}

			std::vector<RE::Actor*> actors;
			for (const auto ref : candidates) {
				if (HasPersistedValue<T>(a_context, ref, a_key) && GetValue<T>(a_context, ref, a_key, a_value, true) == a_value) {
					actors.push_back(ref);
				}
			}

			std::ranges::sort(actors, {}, &RE::Actor::GetFormID);
			return actors;
		}

		// the traits a context defines (in Actors/Traits), by id: the file name, lower case
		static inline std::vector<std::string> GetContextTraitIds(std::string a_context)
		{
			std::vector<std::string> ids;
			for (const auto& [id, trait] : _traits[a_context]) {
				ids.push_back(id);
			}

			std::ranges::sort(ids);
			return ids;
		}

		static inline const Trait* FindTrait(std::string a_context, std::string a_id)
		{
			return GetTrait(a_context, Util::Lower(a_id));
		}

		// An actor's data has three layers, like a context's (see Contexts). With a_persist, the player's changes that last across saves
		// (Config/actors.custom.yaml), over the actor's config (Actors/*.yaml), over the data of its traits (Actors/Traits/*.yaml, see
		// HeldTraits). Without it, this save's (the cosave), on its own. Data is keyed by the actor reference, so an actor needn't be
		// configured to have some
		template <typename T>
		static inline T GetValue(std::string a_context, RE::Actor* a_actor, std::string a_key, T a_default, bool a_persist = true)
		{
			// the getters run off the main thread (registered no-wait, see Papyrus.h), so nothing here may add to the maps: a context
			// that hasn't loaded has no data, and the per-context maps are only looked in
			const auto locks = _locks.find(a_context);
			if (!a_actor || locks == _locks.end())
				return a_default;

			std::unique_lock lock{ locks->second };
			const auto id = a_actor->GetFormID();

			if (!a_persist) {
				const auto runtime = _runtime.find(a_context);
				if (runtime == _runtime.end())
					return a_default;
				const auto iter = runtime->second.find(id);
				return iter != runtime->second.end() ? iter->second.GetValue<T>(a_key, a_default) : a_default;
			}

			if (const auto user = _user.find(a_context); user != _user.end()) {
				if (const auto iter = user->second.find(id); iter != user->second.end() && iter->second.HasValue<T>(a_key)) {
					return iter->second.GetValue<T>(a_key, a_default);
				}
			}

			if (const auto& actor = GetActor(a_context, a_actor); actor && actor->HasValue<T>(a_key)) {
				return actor->GetValue<T>(a_key, a_default);
			}

			for (const auto trait : HeldTraits(a_context, a_actor)) {
				if (trait->HasValue<T>(a_key)) {
					return trait->GetValue<T>(a_key, a_default);
				}
			}

			return a_default;
		}

		// whether an actor has a trait: it's in the trait's faction, since a trait's chance may not have come up this session (see
		// Actor::Init) and scripts give or take one through its faction. A trait without a faction can't be given or taken, so it
		// goes by a_listed, whether the actor's config lists it
		static inline bool Holds(const Trait& a_trait, RE::Actor* a_actor, bool a_listed)
		{
			const auto faction = a_trait.GetFaction();
			return faction ? a_actor->IsInFaction(faction) : a_listed;
		}

		// the traits an actor has (see Holds), which everything that asks about an actor's traits goes by. The ones its config lists
		// come first, in that order, then any others by id, so where two set the same data the config decides which wins
		static inline std::vector<const Trait*> HeldTraits(std::string a_context, RE::Actor* a_actor)
		{
			std::vector<const Trait*> held;
			const auto context = _traits.find(a_context);
			if (context == _traits.end())
				return held;
			const auto& traits = context->second;

			std::unordered_set<std::string> listed;
			if (const auto actor = GetActor(a_context, a_actor)) {
				for (const auto& attached : actor->GetTraits()) {
					listed.insert(attached.id);
					if (const auto iter = traits.find(attached.id); iter != traits.end() && Holds(iter->second, a_actor, true)) {
						held.push_back(&iter->second);
					}
				}
			}

			std::vector<std::string> others;
			for (const auto& [id, trait] : traits) {
				if (!listed.contains(id) && Holds(trait, a_actor, false)) {
					others.push_back(id);
				}
			}
			std::ranges::sort(others);
			for (const auto& id : others) {
				held.push_back(&traits.at(id));
			}

			return held;
		}

		// how much an actor's opinions multiply an event's weight (for a device, GetDeviceMultiplier). Its own (its config's "events:") decide when it has one on the
		// event; otherwise the opinions of every trait it has (see HeldTraits) multiply together, each raised to the power
		// 1 + rank / 2 by the actor's rank in the trait's faction, so rank 2 makes a like count as much as two. 1 without opinions
		static inline float GetEventMultiplier(std::string a_context, RE::Actor* a_actor, const Event* a_event)
		{
			if (!a_actor || !a_event)
				return 1.0f;

			if (const auto actor = GetActor(a_context, a_actor)) {
				if (const auto own = actor->GetOpinions().Of(a_event)) {
					return *own;
				}
			}

			float multiplier = 1.0f;
			for (const auto trait : HeldTraits(a_context, a_actor)) {
				if (const auto opinion = trait->GetOpinions().Of(a_event)) {
					const auto faction = trait->GetFaction();
					const auto rank = faction ? (std::max)(0, a_actor->GetFactionRank(faction, a_actor->IsPlayerRef())) : 0;
					multiplier *= std::pow(*opinion, 1.0f + rank / 2.0f);
				}
			}

			return multiplier;
		}

		// the same for a device, from "devices:" (see Devices::Pick)
		static inline float GetDeviceMultiplier(std::string a_context, RE::Actor* a_actor, const Device& a_device)
		{
			if (!a_actor)
				return 1.0f;

			if (const auto actor = GetActor(a_context, a_actor)) {
				if (const auto own = actor->GetDeviceOpinions().Of(a_device)) {
					return *own;
				}
			}

			float multiplier = 1.0f;
			for (const auto trait : HeldTraits(a_context, a_actor)) {
				if (const auto opinion = trait->GetDeviceOpinions().Of(a_device)) {
					const auto faction = trait->GetFaction();
					const auto rank = faction ? (std::max)(0, a_actor->GetFactionRank(faction, a_actor->IsPlayerRef())) : 0;
					multiplier *= std::pow(*opinion, 1.0f + rank / 2.0f);
				}
			}

			return multiplier;
		}

		template <typename T>
		static inline bool SetValue(std::string a_context, RE::Actor* a_actor, std::string a_key, T a_val, bool a_persist = true)
		{
			if (!a_actor)
				return false;

			const auto id = a_actor->GetFormID();
			if (a_persist && a_actor->IsDynamicForm()) {
				// a reference made in game has no plugin to name it by after a restart
				logger::warn("{}: {} was made in game, so its {} can only be kept in this save (abPersist false)", a_context, id, a_key);
				return false;
			}

			std::unique_lock lock{ _locks[a_context] };
			if (a_persist) {
				_user[a_context][id].SetValue<T>(a_key, a_val);
				_dirty[a_context] = true;
			} else {
				_runtime[a_context][id].SetValue<T>(a_key, a_val);
			}
			return true;
		}

		static inline void PersistAll()
		{
			std::vector<std::string> dirty;
			for (const auto& [id, isDirty] : _dirty) {
				if (isDirty) {
					dirty.push_back(id);
				}
			}
			for (const auto& id : dirty) {
				Persist(id);
			}
		}

		// writes the persisted layer, by "0xID|Plugin.esp" so it survives a change in load order
		static inline void Persist(std::string a_context)
		{
			std::unique_lock lock{ _locks[a_context] };

			YAML::Node node{ YAML::NodeType::Map };
			for (const auto& [id, meta] : _user[a_context]) {
				if (const auto form = RE::TESForm::LookupByID(id); form && form->GetFile(0)) {
					node[Util::GetFormIDString(form)] = meta.Write();
				}
			}

			const fs::path file{ CustomFile(a_context) };
			std::error_code ec;
			fs::create_directories(file.parent_path(), ec);
			std::ofstream fout(file);
			if (!fout) {
				logger::error("{}: couldn't write {}", a_context, file.string());
				return;
			}
			fout << node;
			logger::info("{}: persisted actor data for {} actors", a_context, node.size());

			_dirty[a_context] = false;
		}

		// this save's layer, to the cosave
		static void Save(SKSE::SerializationInterface* a_intfc);
		static void Load(SKSE::SerializationInterface* a_intfc);
		static inline void Revert()
		{
			for (auto& [context, runtime] : _runtime) {
				std::unique_lock lock{ _locks[context] };
				runtime.clear();
			}
		}
	private:
		static inline Actor* GetActor(std::string a_context, RE::Actor* a_actor)
		{
			if (!a_actor)
				return nullptr;

			// looks only, never adds (see GetValue)
			const auto context = _actors.find(a_context);
			if (context == _actors.end())
				return nullptr;
			auto& actors = context->second;

			if (const auto iter = actors.find(a_actor->GetFormID()); iter != actors.end()) {
				return &iter->second;
			}

			const auto base = a_actor->GetActorBase();
			if (const auto iter = base ? actors.find(base->GetFormID()) : actors.end(); iter != actors.end()) {
				return &iter->second;
			}

			return nullptr;
		}

		template <typename T>
		static inline bool HasPersistedValue(std::string a_context, RE::Actor* a_actor, std::string a_key)
		{
			std::unique_lock lock{ _locks[a_context] };
			const auto& user = _user[a_context];
			if (const auto iter = user.find(a_actor->GetFormID()); iter != user.end() && iter->second.HasValue<T>(a_key)) {
				return true;
			}
			const auto& actor = GetActor(a_context, a_actor);
			return actor && actor->HasValue<T>(a_key);
		}

		static inline std::string CustomFile(const std::string& a_context)
		{
			return std::format("Data/SKSE/AdversityFramework/Contexts/{}/Config/actors.custom.yaml", a_context);
		}

		static void LoadCustom(const std::string& a_context);

	public:
		// Writes an actor's config as the player's file, for every game: Actors/X.custom.yaml beside the mod's X.yaml (a copy of
		// it, see Util::EntityFiles), or a new Actors/<Name>.custom.yaml for an actor the context doesn't configure. Its traits
		// become the ones it holds now: a held trait is added, and a listed one it doesn't hold is dropped unless its chance just
		// didn't come up. The actor's persisted data (actors.custom.yaml) moves into the file's data, so there's one place to edit.
		// The config is read again at once. Returns the file's name, "" if it couldn't be written
		static std::string SaveConfig(const std::string& a_context, RE::Actor* a_actor);
		// the name of the file an actor's config is read from, "" without one
		static std::string GetConfigFile(const std::string& a_context, RE::Actor* a_actor);

	private:

		static inline Trait* GetTrait(std::string a_context, std::string a_id)
		{
			const auto context = _traits.find(a_context);
			if (context == _traits.end())
				return nullptr;
			const auto iter = context->second.find(a_id);
			return iter != context->second.end() ? &iter->second : nullptr;
		}

		static inline std::unordered_map<std::string, std::unordered_map<RE::FormID, Actor>> _actors;
		static inline std::unordered_map<std::string, std::unordered_map<std::string, Trait>> _traits;
		static inline std::unordered_map<std::string, std::unordered_map<RE::FormID, Meta>> _user;     // persisted: actors.custom.yaml
		static inline std::unordered_map<std::string, std::unordered_map<RE::FormID, Meta>> _runtime;  // this save: the cosave
		static inline std::unordered_map<std::string, bool> _dirty;
		static inline std::unordered_map<std::string, std::mutex> _locks;
	};
}