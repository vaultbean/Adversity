#include "Packs.h"
#include "Events.h"
#include "Outfits.h"
#include "Tattoos.h"

using namespace Adversity;


void Packs::Load(std::string a_context)
{
	_contexts[a_context].clear();

	const std::string dir{ std::format("Data/SKSE/AdversityFramework/Contexts/{}/Packs", a_context) };
	for (const auto& a : fs::directory_iterator(dir)) {
		if (!fs::is_directory(a)) {
			continue;
		}

		const auto packName { Util::Lower(a.path().filename().replace_extension().string()) };
		const auto id{ a_context + '/' + packName };
		
		// the manifest (name, quest) is what a pack can't do without; its events, outfits and tattoos each load on their own, so a
		// problem in one doesn't cost the others
		const auto path{ a.path().string() + "/manifest.yaml" };
		Pack* pack = nullptr;
		YAML::Node config;
		try {
			Load::Scope scope{ path };
			config = YAML::LoadFile(path);

			Pack loaded;
			if (!YAML::convert<Pack>::decode(config, loaded)) {
				continue;
			}
			logger::info("inserting {}", id);
			_packs.try_emplace(id, std::move(loaded));
			pack = &_packs[id];
			pack->Init(a_context, id);

			_contexts[a_context].push_back(pack);
		} catch (std::exception& e) {
			logger::error("failed to load pack {}: {}", id, e.what());
			continue;
		}

		try {
			Load::Scope scope{ path };
			std::unordered_map<std::string, std::string> refs;
			if (const auto refMap = Load::Child(config, "refMap"); refMap && refMap.IsMap()) {
				for (const auto& entry : refMap) {
					try {
						refs[entry.first.as<std::string>()] = entry.second.as<std::string>();
					} catch (const std::exception& e) {
						logger::warn("{}: skipped a refMap entry: {}", path, e.what());
					}
				}
			}
			auto refMap = ConditionParser::GenerateRefMap(refs);

			logger::info("loading events in pack {}", id);
			Events::Load(a_context, id, pack->events, refMap);
		} catch (std::exception& e) {
			logger::error("failed to load events in pack {}: {}", id, e.what());
		}

		try {
			logger::info("loading outfits in pack {}", id);
			Outfits::Load(a_context, packName);
		} catch (std::exception& e) {
			logger::error("failed to load outfits in pack {}: {}", id, e.what());
		}

		try {
			logger::info("loading tattoos in pack {}", id);
			Tattoos::Load(a_context, packName);
		} catch (std::exception& e) {
			logger::error("failed to load tattoos in pack {}: {}", id, e.what());
		}

		logger::info("loaded pack {}", packName);
	}
	
}

void Packs::Reload(std::string a_context)
{
	for (const auto& pack : _contexts[a_context]) {
		// the folder's name, which is what the pack's id ends in (its manifest name can differ)
		const auto packName = pack->GetId().substr(a_context.size() + 1);
		Outfits::Load(a_context, packName);
		Tattoos::Load(a_context, packName);
	}
}


Pack* Packs::GetById(std::string a_pack) {
	const std::string id{ Util::Lower(a_pack) };
	logger::info("Packs::GetById: {} - {}", a_pack, _packs.count(id));
	return _packs.count(id) ? &_packs[id] : nullptr;
}

std::vector<Pack*> Packs::GetByContext(std::string a_context)
{
	return _contexts[Util::Lower(a_context)];
}

std::vector<std::string> Packs::GetIds(std::vector<Pack*> a_packs)
{
	std::vector<std::string> ids;
	for (auto pack : a_packs)
		ids.push_back(pack->GetId());
	return ids;
}