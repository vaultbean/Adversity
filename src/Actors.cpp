#include "Util.h"
#include "Actors.h"
#include "Events.h"
#include "Serialization.h"

using namespace Adversity;

namespace
{
	// also warns about packs that aren't installed
	void WarnUnmatched(const std::string& a_context, const Opinions& a_opinions, const std::vector<Event*>& a_events)
	{
		for (const auto& entry : a_opinions.Unmatched(a_context, a_events)) {
			logger::warn("{}: events: {} matches no loaded event", Load::Where(), entry);
		}
	}
}

void Actors::Load(std::string a_context)
{
	_locks[a_context];
	_actors[a_context];

	const std::string base{ std::format("Data/SKSE/AdversityFramework/Contexts/{}/Actors", a_context) };

	if (!fs::exists(base)) {
		return;
	}

	std::vector<Trait> traits;
	const auto events = Events::GetInContext(a_context);
	
	// a trait's id is its file name; the player's Traits/x.custom.yaml replaces the mod's x.yaml (see Util::EntityFiles)
	for (const auto& [id, file] : Util::EntityFiles(base + "/Traits")) {
		try {
			const auto path{ file.string() };
			Load::Scope scope{ path };
			auto config = YAML::LoadFile(path);
			auto trait = config.as<Trait>();
			trait.Init(a_context, id);
			WarnUnmatched(a_context, trait.GetOpinions(), events);
			traits.push_back(trait);

			_traits[a_context].insert({ trait.GetID(), trait });
			logger::info("added trait data for {} from {}", trait.GetID(), file.filename().string());
		}
		catch (std::exception& e) {
			logger::error("failed to load trait data {}: {}", id, e.what());
		}
		catch (...) {
			logger::error("failed to load trait data {}", id);
		}
	}
	
	// the same for actors: Actors/x.custom.yaml replaces x.yaml, or adds an actor the mod doesn't configure
	for (const auto& [name, file] : Util::EntityFiles(base)) {
		const auto path = file.string();
		try {
			Load::Scope scope{ path };
			const auto& config = YAML::LoadFile(path);
			auto actor = config.as<Actor>();
			actor.SetFile(file);

			actor.Init(a_context, traits);
			WarnUnmatched(a_context, actor.GetOpinions(), events);

			_actors[a_context].insert({ actor.GetId(), actor });

			logger::info("added actor data for {:08X} from {}", actor.GetId(), file.filename().string());
		} catch (const std::exception& e) {
			logger::error("failed to load actor data from file {}: {}", path, e.what());
		} catch (...) {
			logger::error("failed to load actor data from file {}", path);
		}
	}

	// once: after that the persisted layer in memory is the newer, and is written back when the game saves
	if (!_user.contains(a_context)) {
		LoadCustom(a_context);
	}
}

std::string Actors::GetConfigFile(const std::string& a_context, RE::Actor* a_actor)
{
	const auto actor = GetActor(a_context, a_actor);
	return actor && !actor->GetFile().empty() ? actor->GetFile().filename().string() : "";
}

std::string Actors::SaveConfig(const std::string& a_context, RE::Actor* a_actor)
{
	if (!a_actor || !_actors.contains(a_context)) {
		return "";
	}
	if (a_actor->IsDynamicForm() || !a_actor->GetFile(0)) {
		logger::warn("{}: {:08X} was made in game, so it can't have a config file", a_context, a_actor->GetFormID());
		return "";
	}

	const fs::path dir{ std::format("Data/SKSE/AdversityFramework/Contexts/{}/Actors", a_context) };
	const auto existing = GetActor(a_context, a_actor);

	// the file to start from, and the one to write: the player's copy of the mod's file, or a new one named for the actor
	fs::path source;
	fs::path target;
	if (existing && !existing->GetFile().empty()) {
		source = existing->GetFile();
		const auto stem = source.stem().string();
		target = Util::Lower(stem).ends_with(".custom") ? source : source.parent_path() / (stem + ".custom.yaml");
	} else {
		std::string name;
		for (const unsigned char c : std::string{ a_actor->GetDisplayFullName() }) {
			if (std::isalnum(c)) {
				name.push_back(static_cast<char>(c));
			}
		}
		if (name.empty()) {
			name = std::format("{:08X}", a_actor->GetFormID());
		}
		target = dir / (name + ".custom.yaml");
		if (fs::exists(target)) {
			// another actor's (one whose form isn't loaded, or two NPCs of one name)
			target = dir / std::format("{}-{:08X}.custom.yaml", name, a_actor->GetFormID());
		}
	}

	try {
		YAML::Node node{ YAML::NodeType::Map };
		if (!source.empty() && fs::exists(source)) {
			if (const auto read = YAML::LoadFile(source.string()); read.IsMap()) {
				node = read;
			}
		}
		if (!node["id"]) {
			node["id"] = Util::GetFormIDString(a_actor);
		}

		// traits: what it holds now
		std::vector<std::string> held;
		std::unordered_map<std::string, int> ranks;
		for (const auto trait : HeldTraits(a_context, a_actor)) {
			held.push_back(trait->GetID());
			const auto faction = trait->GetFaction();
			ranks[trait->GetID()] = faction ? (std::max)(0, static_cast<int>(a_actor->GetFactionRank(faction, a_actor->IsPlayerRef()))) : 0;
		}

		YAML::Node traits{ YAML::NodeType::Sequence };
		std::unordered_set<std::string> listed;
		if (const auto old = node["traits"]; old && old.IsSequence()) {
			for (const auto& entry : old) {
				const auto id = Util::Lower(entry.IsScalar() ? entry.as<std::string>("") : Load::Value<std::string>(entry, "id", ""));
				if (id.empty()) {
					continue;
				}
				const auto chance = entry.IsMap() ? Load::Value<float>(entry, "chance", 100.0f) : 100.0f;
				if (std::ranges::find(held, id) == held.end() && chance >= 100.0f) {
					continue;  // the player took it away
				}
				listed.insert(id);
				traits.push_back(entry);
			}
		}
		for (const auto& id : held) {
			if (listed.contains(id)) {
				continue;
			}
			if (ranks[id] == 0) {
				traits.push_back(id);
			} else {
				YAML::Node entry{ YAML::NodeType::Map };
				entry["id"] = id;
				entry["rank"] = ranks[id];
				traits.push_back(entry);
			}
		}
		node["traits"] = traits;

		// data: the persisted layer moves in
		std::unique_lock lock{ _locks[a_context] };
		auto& user = _user[a_context];
		if (const auto iter = user.find(a_actor->GetFormID()); iter != user.end()) {
			YAML::Node data = node["data"] && node["data"].IsMap() ? node["data"] : YAML::Node{ YAML::NodeType::Map };
			const auto values = iter->second.Write();
			for (const auto& entry : values) {
				data[entry.first.as<std::string>()] = entry.second;
			}
			node["data"] = data;
			user.erase(iter);
			_dirty[a_context] = true;
		}
		lock.unlock();

		std::error_code ec;
		fs::create_directories(target.parent_path(), ec);
		std::ofstream out{ target };
		if (!out) {
			logger::error("{}: couldn't write {}", a_context, target.string());
			return "";
		}
		if (!source.empty() && source != target) {
			out << "# the player's copy of " << source.filename().string() << ", which it replaces\n";
		} else if (source.empty()) {
			out << "# an actor the player added\n";
		}
		out << node << "\n";
		out.close();

		// read it again, as the game would at the next start
		Load::Scope scope{ target.string() };
		Actor actor;
		if (!YAML::convert<Actor>::decode(node, actor)) {
			return "";
		}
		actor.SetFile(target);
		std::vector<Trait> all;
		for (const auto& [id, trait] : _traits[a_context]) {
			all.push_back(trait);
		}
		actor.Init(a_context, all);
		if (existing && existing->GetId() != actor.GetId()) {
			_actors[a_context].erase(existing->GetId());
		}
		_actors[a_context].insert_or_assign(actor.GetId(), std::move(actor));

		logger::info("{}: saved {:08X}'s config to {}", a_context, a_actor->GetFormID(), target.string());
		return target.filename().string();
	} catch (const std::exception& e) {
		logger::error("{}: couldn't save {:08X}'s config to {}: {}", a_context, a_actor->GetFormID(), target.string(), e.what());
		return "";
	}
}

void Actors::LoadCustom(const std::string& a_context)
{
	auto& user = _user[a_context];
	const auto file = CustomFile(a_context);
	if (!fs::exists(file)) {
		return;
	}

	try {
		const auto node = YAML::LoadFile(file);
		for (auto it = node.begin(); it != node.end(); ++it) {
			const auto key = it->first.as<std::string>();
			if (const auto actor = Util::GetFormFromString<RE::Actor>(key)) {
				Load::Scope scope{ file };
				Meta meta;
				meta.Read(it->second);
				user[actor->GetFormID()] = meta;
			} else {
				logger::warn("{}: no actor {} for its persisted data (its plugin may be gone)", a_context, key);
			}
		}
		logger::info("{}: loaded persisted data for {} actors", a_context, user.size());
	} catch (std::exception& e) {
		logger::error("{}: failed to load {}: {}", a_context, file, e.what());
	}
}

void Actors::Save(SKSE::SerializationInterface* a_intfc)
{
	Serialization::Write(a_intfc, _runtime.size());
	for (const auto& [context, runtime] : _runtime) {
		std::unique_lock lock{ _locks[context] };
		Serialization::Write(a_intfc, context);
		Serialization::Write(a_intfc, runtime.size());
		for (const auto& [id, meta] : runtime) {
			Serialization::Write(a_intfc, id);
			meta.Serialize(a_intfc);
		}
	}
}

void Actors::Load(SKSE::SerializationInterface* a_intfc)
{
	auto contexts = Serialization::Read<std::size_t>(a_intfc);
	for (; contexts > 0; contexts--) {
		const auto context = Serialization::Read<std::string>(a_intfc);
		auto actors = Serialization::Read<std::size_t>(a_intfc);
		std::unique_lock lock{ _locks[context] };
		auto& runtime = _runtime[context];
		for (; actors > 0; actors--) {
			const auto oldId = Serialization::Read<RE::FormID>(a_intfc);
			Meta meta{ a_intfc };
			RE::FormID newId = 0;
			if (a_intfc->ResolveFormID(oldId, newId)) {
				runtime[newId] = std::move(meta);
			}
		}
	}
}