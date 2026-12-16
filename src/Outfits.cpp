#include "Outfits.h"
#include "Util.h"
#include "Events.h"
#include "Devices.h"
#include "Packs.h"
#include "Serialization.h"

using namespace Adversity;

void Outfits::Load(std::string a_context, std::string a_pack)
{
	Util::ProcessEntities<Outfit>(a_context, a_pack, "outfits", [&](std::string a_id, Outfit a_outfit) {
		const auto file = a_id.substr(a_id.rfind('/') + 1);
		Load(Util::Lower(std::format("{}/{}/{}", a_context, a_pack, file)), a_outfit);
	});
}

void Outfits::Load(std::string a_id, Outfit a_outfit)
{
	a_outfit.id = a_id;

	if (!a_outfit.Validate()) {
		throw std::runtime_error{ "none of its variants can be worn (see the lines above for what's missing)" };
	}

	// files are read again each time a save's loaded
	if (const auto old = GetOutfit(a_id)) {
		for (const auto& variant : old->variants) {
			_variants.erase(variant.id);
		}
	}

	std::unordered_set<std::string> keys;
	for (auto& variant : a_outfit.variants) {
		const auto base = variant.key;
		for (int i = 2; !keys.insert(variant.key).second; i++) {
			variant.key = std::format("{}-{}", base, i);
		}
		if (variant.key != base) {
			logger::warn("{}: more than one variant is {}, so one is {} instead. Give it an id of its own", a_id, base, variant.key);
		}

		variant.id = std::format("{}/{}", a_id, variant.key);
		_variants.insert_or_assign(variant.id, variant);
	}

	_outfits.insert_or_assign(a_id, std::move(a_outfit));
}

std::string Outfits::MakeKey(std::string a_id, const std::vector<Piece>& a_pieces)
{
	if (!a_id.empty()) {
		// the last / in a variant's id is what separates its key from its file
		std::replace(a_id.begin(), a_id.end(), '/', '-');
		return Util::Lower(a_id);
	}

	std::vector<std::string> pieces;
	for (const auto& piece : a_pieces) {
		const auto form = Util::ParseFormId(piece.id);  // so 0x00086C and 0x86C are the same
		pieces.push_back(Util::Lower(form ? std::format("{:x}|{}", form->first, form->second) : piece.id));
	}
	std::sort(pieces.begin(), pieces.end());

	// FNV-1a. It ends up in saves, so it can't be std::hash, which may differ from one build to the next
	std::uint32_t hash = 2166136261u;
	for (const auto& piece : pieces) {
		for (const unsigned char c : piece + '\n') {
			hash = (hash ^ c) * 16777619u;
		}
	}
	return std::format("{:08x}", hash);
}

void Outfits::Keep(const std::string& a_key, const std::vector<std::string>& a_ids)
{
	const auto key = Util::Lower(a_key);

	// set aside first, so that keeping an outfit again takes it as it is now. The old copy only stands in if it's gone
	std::vector<Variant> old;
	if (const auto it = _kept.find(key); it != _kept.end()) {
		old = std::move(it->second);
		_kept.erase(it);
	}

	std::vector<Variant> variants;
	for (const auto& id : a_ids) {
		if (const auto variant = GetVariant(id)) {
			variants.push_back(*variant);
		} else if (const auto it = std::ranges::find(old, Util::Lower(id), &Variant::id); it != old.end()) {
			variants.push_back(*it);
		} else {
			logger::warn("Keep - {} - there's no outfit {}", key, id);
		}
	}

	if (!variants.empty()) {
		_kept[key] = std::move(variants);
	}
}

void Outfits::Release(const std::string& a_key)
{
	_kept.erase(Util::Lower(a_key));
}

void Outfits::Save(SKSE::SerializationInterface* a_intfc)
{
	Serialization::Write(a_intfc, _kept.size());
	for (const auto& [key, variants] : _kept) {
		Serialization::Write(a_intfc, key);
		Serialization::Write(a_intfc, variants.size());

		for (const auto& variant : variants) {
			std::vector<std::string> sequence;
			for (const auto& seq : variant.sequence) {
				sequence.push_back(seq.key);
			}

			Serialization::Write(a_intfc, variant.id);
			Serialization::Write(a_intfc, variant.severity);
			Serialization::Write(a_intfc, sequence);
			Serialization::Write(a_intfc, std::vector<std::string>{ variant.tags.begin(), variant.tags.end() });

			Serialization::Write(a_intfc, variant.pieces.size());
			for (const auto& piece : variant.pieces) {
				Serialization::Write(a_intfc, piece.id);  // as in the YAML, so it survives a change of load order
				Serialization::Write(a_intfc, piece.name);
				Serialization::Write(a_intfc, piece.optional);
				Serialization::Write(a_intfc, piece.nothing);
				Serialization::Write(a_intfc, piece.kwds);
			}
		}
	}
}

void Outfits::Load(SKSE::SerializationInterface* a_intfc)
{
	for (auto keys = Serialization::Read<std::size_t>(a_intfc); keys > 0; keys--) {
		const auto key = Serialization::Read<std::string>(a_intfc);
		auto& variants = _kept[key];

		for (auto count = Serialization::Read<std::size_t>(a_intfc); count > 0; count--) {
			Variant variant;
			variant.id = Serialization::Read<std::string>(a_intfc);
			variant.key = variant.id.substr(variant.id.rfind('/') + 1);
			variant.severity = Serialization::Read<int>(a_intfc);
			for (const auto& seq : Serialization::Read<std::vector<std::string>>(a_intfc)) {
				variant.sequence.push_back({ seq });
			}
			const auto tags = Serialization::Read<std::vector<std::string>>(a_intfc);
			variant.tags.insert(tags.begin(), tags.end());

			for (auto pieces = Serialization::Read<std::size_t>(a_intfc); pieces > 0; pieces--) {
				Piece piece;
				piece.id = Serialization::Read<std::string>(a_intfc);
				piece.name = Serialization::Read<std::string>(a_intfc);
				piece.optional = Serialization::Read<bool>(a_intfc);
				piece.nothing = Serialization::Read<bool>(a_intfc);
				piece.kwds = Serialization::Read<std::vector<std::string>>(a_intfc);

				piece.armo = Util::GetFormFromString<RE::TESObjectARMO>(piece.id);
				if (!piece.armo) {
					// its mod's been removed, and the player's lost it along with it: the rest of the outfit still counts
					logger::warn("{}: left out {} ({}), which isn't loaded any more", variant.id, piece.name, piece.id);
					continue;
				}

				// the file may not list it any more, in which case nothing else will have added these
				for (const auto& kwd : piece.kwds) {
					Util::AddKwd(piece.armo, kwd);
				}
				variant.pieces.push_back(std::move(piece));
			}
			variants.push_back(std::move(variant));
		}
	}
	logger::info("loaded kept outfits for {} keys", _kept.size());
}

void Outfits::Revert()
{
	_kept.clear();
}

Outfit* Outfits::GetOutfit(std::string a_context, std::string a_pack, std::string a_name)
{
	return GetOutfit(std::format("{}/{}/{}", a_context, a_pack, a_name));
}

Outfit* Outfits::GetOutfit(std::string a_id)
{
	a_id = Util::Lower(a_id);
	return _outfits.count(a_id) ? &_outfits[a_id] : nullptr;
}

Variant* Outfits::GetVariant(std::string a_id)
{
	a_id = Util::Lower(a_id);

	for (auto& [_, variants] : _kept) {
		if (const auto it = std::ranges::find(variants, a_id, &Variant::id); it != variants.end()) {
			return &*it;
		}
	}
	return _variants.count(a_id) ? &_variants[a_id] : nullptr;
}

Variant* Outfits::GetNextOutfit(std::string a_variant, int a_targetSeverity)
{
	a_variant = Util::Lower(a_variant);

	logger::info("GetNextOutfit - {}", a_variant);

	if (const auto variant = GetVariant(a_variant)) {

		if (variant->sequence.empty())
			return nullptr;

		std::unordered_set<std::string> sequences;

		for (const auto& seq : variant->sequence) {
			sequences.insert(seq.key);
		}

		logger::info("GetNextOutfit - {} - {}", a_targetSeverity, sequences.size());

		std::vector<Variant*> candidates;

		auto splits = Util::Split(a_variant, "/");
		splits.pop_back();
		if (const auto outfit = GetOutfit(Util::Join(splits, "/"))) {
			for (auto& var : outfit->variants) {
				if (var.severity == a_targetSeverity) {
					for (const auto& seq : var.sequence) {
						if (sequences.contains(seq.key)) {
							candidates.push_back(&var);
						}
					}
				}
			}
		}

		logger::info("GetNextOutfit - {}", candidates.size());

		if (candidates.empty())
			return nullptr;

		return candidates[Util::Random(0, candidates.size() - 1)];
	}

	return nullptr;
}

bool Outfits::Validate(std::vector<std::string> a_ids)
{
	if (a_ids.empty()) return true;

	std::unordered_set<RE::TESObjectARMO*> worn;
	std::vector<RE::TESObjectARMO*> wornList;
	const auto inv = RE::PlayerCharacter::GetSingleton()->GetInventory([](RE::TESBoundObject& a_object) {
		return a_object.IsArmor();
	}, false);

	for (const auto& [item, invData] : inv) {
		const auto& [count, entry] = invData;
		if (count > 0 && entry->IsWorn()) {
			if (const auto armor = item->As<RE::TESObjectARMO>()) {
				worn.insert(armor);
				wornList.push_back(armor);
			}
		}
	}

	const auto& active = Events::Filter([](Event* a_rule) { return a_rule->IsActive(); });

	const auto& deviceKwds = Devices::GetExclKwds();
	std::vector<RE::BGSKeyword*> allowedKwds{ deviceKwds.begin(), deviceKwds.end() };
	allowedKwds.reserve(active.size() + 1);
	
	for (auto rule : active) {
		const auto kwds = rule->GetKwds();
		for (const auto kwd : kwds) {
			allowedKwds.push_back(kwd);
		}
	}

	logger::info("validating - START");
	for (const auto id : a_ids) {
		logger::info("validating - {}", id);
	}

	bool valid = true;
	std::vector<Variant*> variants;
	for (const auto& id : a_ids) {
		const auto variant = GetVariant(id);
		if (!variant) {
			logger::warn("validating - there's no outfit {}, so it's left out", id);
			continue;
		}

		for (const auto& piece : variant->pieces) {
			if (!piece.armo)
				continue;

			if (piece.optional)
				continue;

			if (!worn.contains(piece.armo)) {
				RE::TESObjectARMO* wornPiece = nullptr;
				for (const auto armo : wornList) {
					if ((armo->GetSlotMask() & piece.armo->GetSlotMask()).underlying() != 0) {
						wornPiece = armo;
						break;
					}
				}

				if ((wornPiece && !wornPiece->HasKeywordInArray(allowedKwds, false)) || (!wornPiece && !piece.nothing)) {
					logger::info("{} is not valid due to {} instead of {}", id, wornPiece ? wornPiece->GetName() : "none", piece.armo->GetName());
					valid = false;
					break;
				}
			}
		}
	}
	logger::info("Variant Valid = {}", valid);
	return valid;
}

bool Outfits::AddVariant(std::string a_context, std::string a_pack, std::string a_name)
{
	logger::info("AddVariant - {}/{}/{}", a_context, a_pack, a_name);

	if (GetOutfit(a_context, a_pack, a_name)) {
		const std::string actual{ std::format("data/skse/adversityframework/contexts/{}/packs/{}/Outfits/{}.yaml", a_context, a_pack, a_name) };

		if (!fs::exists(actual)) {
			logger::error("failed to find outfit file: {}", actual);
			return false;
		}

		const auto& inventory = RE::PlayerCharacter::GetSingleton()->GetInventory();

		std::vector<RE::TESObjectARMO*> worn;
		for (const auto& [item, meta] : inventory) {
			const auto& [count, data] = meta;

			if (data->IsWorn()) {
				if (const auto& armo = item->As<RE::TESObjectARMO>()) {
					//logger::info("found armo: {} {} {}", armo->GetFormEditorID(), armo->GetName(), Util::GetFormIDString(armo));

					if (armo->HasKeywordString("SOS_Genitals") || armo->HasKeywordString("SOS_PubicHair")) {
						continue;
					}

					worn.emplace_back(armo);
				}
			}
		}
	
		logger::info("Worn: {}", worn.size());
		
		if (worn.empty()) {
			return false;
		}

		YAML::Node variantNode;

		variantNode["severity"] = 1;
		for (const auto& armo : worn) {
			YAML::Node piece;
			piece["name"] = armo->GetName();
			piece["id"] = Util::GetFormIDString(armo);
			variantNode["pieces"].push_back(piece);
		}

		const std::string custom{ std::format("data/skse/adversityframework/contexts/{}/packs/{}/Outfits/{}.custom.yaml", a_context, a_pack, a_name) };
		
		if (!fs::exists(custom)) {
			fs::copy_file(actual, custom);
		}
		
		auto config = YAML::LoadFile(custom);

		config["variants"].push_back(variantNode);

		std::ofstream fout(custom);
		fout << config;

		return true;
	} else {
		logger::error("AddVariant - failed to find outfit");
	}

	return false;
}