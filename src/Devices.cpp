#include "Devices.h"
#include "Actors.h"
#include "Util.h"

using namespace Adversity;

namespace
{
	constexpr std::string_view FactsDir = "Data/SKSE/AdversityFramework/Devices";
	constexpr std::string_view SettingsFile = "Data/SKSE/AdversityFramework/Config/devices.yaml";
	constexpr std::string_view UserFile = "Data/SKSE/AdversityFramework/Config/devices.custom.yaml";

	// receives Devious Devices' GetRenderDevice for one inventory device
	class DiscoverCallback : public RE::BSScript::IStackCallbackFunctor
	{
	public:
		DiscoverCallback(RE::TESObjectARMO* a_inventory, int a_round) :
			_inventory(a_inventory), _round(a_round) {}

		void operator()(RE::BSScript::Variable a_result) override
		{
			const auto rendered = a_result.IsObject() && !a_result.IsNoneObject() ? a_result.Unpack<RE::TESObjectARMO*>() : nullptr;
			Devices::Found(_inventory, rendered, _round);
		}

		void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&) override {}

	private:
		RE::TESObjectARMO* _inventory;
		int _round;
	};

	std::string EditorID(const RE::TESForm* a_form)
	{
		const auto id = a_form ? a_form->GetFormEditorID() : nullptr;
		return id ? id : "";
	}

	std::size_t PickWeighted(const std::vector<float>& a_weights)
	{
		static std::mt19937 rng{ std::random_device{}() };
		std::discrete_distribution<std::size_t> pick{ a_weights.begin(), a_weights.end() };
		return pick(rng);
	}

	std::size_t PickUniform(std::size_t a_count)
	{
		return static_cast<std::size_t>(Util::Random(0, a_count - 1));
	}

	std::string Join(const auto& a_items, std::string_view a_sep = ", ")
	{
		std::string out;
		for (const auto& item : a_items) {
			if (!out.empty())
				out += a_sep;
			out += item;
		}
		return out;
	}
}

void Devices::Init()
{
	_lockableKwd = RE::TESForm::LookupByEditorID<RE::BGSKeyword>("zad_Lockable");
	_deviceKwd = RE::TESForm::LookupByEditorID<RE::BGSKeyword>("zad_InventoryDevice");

	_excludeKwds.clear();
	if (_lockableKwd) {
		_excludeKwds.push_back(_lockableKwd);
	}
	if (const auto plugKwd = RE::TESForm::LookupByEditorID<RE::BGSKeyword>("zad_DeviousPlug")) {
		_excludeKwds.push_back(plugKwd);
	}

	// Devious Devices' marks for devices only their own quests may use
	for (const auto id : { "zad_BlockGeneric", "zad_QuestItem" }) {
		if (const auto kwd = RE::TESForm::LookupByEditorID<RE::BGSKeyword>(id)) {
			_blockKwds.push_back(kwd);
		}
	}

	{
		std::unique_lock lock{ _lock };
		LoadUser();  // first: LoadFacts reads the player's facts from it
		LoadFacts();
	}
	// not Discover: the VM doesn't run scripts at the main menu, so its calls would wait there and be thrown away by the load
}

void Devices::Reload()
{
	std::unique_lock lock{ _lock };
	LoadUser();
	LoadFacts();
}

void Devices::Discover()
{
	if (_ready || !_deviceKwd) {
		return;
	}

	const auto vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
	const auto data = RE::TESDataHandler::GetSingleton();
	if (!vm || !data) {
		return;
	}

	std::vector<RE::TESObjectARMO*> inventory;
	for (const auto armor : data->GetFormArray<RE::TESObjectARMO>()) {
		if (armor && armor->HasKeyword(_deviceKwd)) {
			inventory.push_back(armor);
		}
	}

	if (inventory.empty()) {
		logger::warn("Devices: no inventory devices (is Devious Devices installed?)");
		_ready = true;
		return;
	}

	if (_round > 0) {
		logger::info("Devices: the last round of discovery didn't finish ({} unanswered), asking again", _pending.load());
	}
	const int round = ++_round;
	_pending = static_cast<int>(inventory.size());
	std::size_t refused = 0;
	for (const auto armor : inventory) {
		RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback{ new DiscoverCallback(armor, round) };
		const auto args = RE::MakeFunctionArguments(static_cast<RE::TESObjectARMO*>(armor));
		if (!vm->DispatchStaticCall("zadNativeFunctions", "GetRenderDevice", args, callback)) {
			refused++;
			_pending--;
		}
	}

	if (refused == inventory.size()) {
		logger::warn("Devices: the VM refused every GetRenderDevice call; trying again when a game loads");
		_pending = 0;
		return;
	}

	logger::info("Devices: asked Devious Devices about {} inventory devices ({} refused)", inventory.size(), refused);
	if (_pending == 0) {
		_ready = true;
	}
}

void Devices::Found(RE::TESObjectARMO* a_inventory, RE::TESObjectARMO* a_rendered, int a_round)
{
	if (a_round != _round) {
		return;  // from a round a load cut short
	}

	{
		std::unique_lock lock{ _lock };
		_devices[a_inventory->GetFormID()] = Make(a_inventory, a_rendered);
	}

	if (--_pending == 0) {
		std::shared_lock lock{ _lock };
		const auto pickable = std::ranges::count_if(_devices, [](const auto& a_entry) { return IsPickable(a_entry.second); });
		logger::info("Devices: found {} devices, {} of them pickable", _devices.size(), pickable);
		_ready = true;
	}
}

Device Devices::Make(RE::TESObjectARMO* a_inventory, RE::TESObjectARMO* a_rendered)
{
	Device device;
	device.inventory = a_inventory;
	device.rendered = a_rendered;
	device.name = Util::Lower(a_inventory->GetName());

	if (a_rendered) {
		for (const auto kwd : a_rendered->GetKeywords()) {
			if (kwd && Util::Lower(EditorID(kwd)).starts_with("zad_devious")) {
				device.slots.push_back(kwd);
			}
		}
	}

	Apply(device);
	return device;
}

// a device's theme words, tags and category: from its name and slots, then the facts files' overrides
void Devices::Apply(Device& a_device)
{
	const auto words = DeviceWords::Split(a_device.name);
	a_device.words = ThemeWords(a_device.name);
	a_device.tags.clear();

	for (const auto& [tag, phrases] : _tagWords) {
		if (std::ranges::any_of(phrases, [&](const auto& a_phrase) { return DeviceWords::Contains(words, a_phrase); })) {
			a_device.tags.insert(tag);
		}
	}

	a_device.category = Device::NoCategory;
	for (const auto slot : a_device.slots) {
		a_device.category = (std::min)(a_device.category, RankOf(slot));
	}

	for (const auto& override : _overrides) {
		if (override.match.MatchesExactly(a_device)) {
			if (!override.theme.empty()) {
				a_device.words = DeviceWords::Split(override.theme);
			}
			a_device.tags.insert(override.tags.begin(), override.tags.end());
		}
	}
}

// the words of a name that make a theme, in order: "Heavy Leather Penis Gag (Black)" is heavy, leather, black
std::vector<std::string> Devices::ThemeWords(const std::string& a_name)
{
	auto words = DeviceWords::Split(a_name);
	std::erase_if(words, [](const std::string& a_word) { return !_themeWords.contains(a_word) && !_colors.contains(a_word); });
	return words;
}

// where a slot is in the facts files' "slots:", NoCategory if it isn't
std::size_t Devices::RankOf(RE::BGSKeyword* a_slot)
{
	const auto id = Util::Lower(EditorID(a_slot));
	const auto iter = std::ranges::find(_slotRanks, id);
	return iter == _slotRanks.end() ? Device::NoCategory : static_cast<std::size_t>(std::distance(_slotRanks.begin(), iter));
}

bool Devices::IsPickable(const Device& a_device)
{
	if (!a_device.rendered || a_device.slots.empty()) {
		return false;
	}

	const auto file = a_device.inventory->GetFile(0);
	if (!file || !_plugins.contains(Util::Lower(std::string{ file->GetFilename() }))) {
		return false;
	}

	for (const auto kwd : _blockKwds) {
		if (a_device.inventory->HasKeyword(kwd) || a_device.rendered->HasKeyword(kwd)) {
			return false;
		}
	}

	return !_exclude.Matches(a_device);
}

void Devices::LoadFacts()
{
	_plugins.clear();
	_colors.clear();
	_themeWords.clear();
	_slotRanks.clear();
	_themeBonus = 0.5f;
	_tagWords.clear();
	_exclude = {};
	_overrides.clear();

	if (fs::exists(SettingsFile)) {
		ReadFacts(SettingsFile, FactsFile::Settings);
	} else {
		logger::warn("Devices: no {}, so devices have no categories or themes", SettingsFile);
	}

	std::vector<fs::path> files;
	if (fs::is_directory(FactsDir)) {
		for (const auto& entry : fs::directory_iterator(FactsDir)) {
			if (entry.is_regular_file() && Util::IsYAML(entry.path())) {
				files.push_back(entry.path());
			}
		}
	}
	std::ranges::sort(files);
	if (files.empty()) {
		logger::warn("Devices: no facts files in {}, so no device can be picked", FactsDir);
	}
	for (const auto& file : files) {
		ReadFacts(file, FactsFile::Mod);
	}

	// the player's file, read last; its opinions are LoadUser's
	if (_userFile && _userFile.IsMap()) {
		ReadFacts(UserFile, FactsFile::Player, &_userFile);
	}

	for (auto& [id, device] : _devices) {
		Apply(device);
	}
}

void Devices::ReadFacts(const fs::path& a_file, FactsFile a_kind, const YAML::Node* a_node)
{
	// every section, and every entry in one, stands alone: a bad one is logged and the rest still count
	Load::Scope scope{ a_file.string() };
	YAML::Node node;
	if (a_node) {
		node = *a_node;
	} else {
		try {
			node = YAML::LoadFile(a_file.string());
		} catch (const std::exception& e) {
			logger::error("Devices: couldn't read {}: {}", a_file.string(), e.what());
			return;
		}
	}
	if (node && !node.IsNull() && !node.IsMap()) {
		logger::error("Devices: {} isn't a map of sections, so it was ignored", a_file.string());
		return;
	}

	for (const auto& plugin : Load::Strings(node, "plugins")) {
		_plugins.insert(Util::Lower(plugin));
	}
	for (const auto& color : Load::Strings(node, "colors")) {
		_colors.insert(Util::Lower(color));
	}
	for (const auto& word : Load::Strings(node, "theme-words")) {
		_themeWords.insert(Util::Lower(word));
	}
	// files read later add theirs after: a slot already listed keeps its place
	for (const auto& slot : Load::Strings(node, "slots")) {
		if (const auto id = Util::Lower(slot); std::ranges::find(_slotRanks, id) == _slotRanks.end()) {
			_slotRanks.push_back(id);
		}
	}
	if (a_kind != FactsFile::Mod) {
		_themeBonus = Load::Value<float>(node, "theme-bonus", _themeBonus);
	} else if (node && node["theme-bonus"]) {
		logger::warn("{}: theme-bonus is a setting for every device, in {}; ignored here", Load::Where(), SettingsFile);
	}

	if (const auto tags = Load::Child(node, "tags"); tags && tags.IsMap()) {
		for (const auto& entry : tags) {
			try {
				const auto tag = Util::Lower(entry.first.as<std::string>());
				auto& phrases = _tagWords[tag];
				for (const auto& phrase : Load::List<std::string>(entry.second, "tag:" + tag + " phrase")) {
					phrases.push_back(DeviceWords::Split(phrase));
				}
			} catch (const std::exception& e) {
				logger::warn("{}: skipped a tag: {}", Load::Where(), e.what());
			}
		}
	}

	for (const auto& entry : Load::Strings(node, "exclude")) {
		_exclude.Add(entry);
	}

	if (const auto devices = Load::Child(node, "devices"); devices && devices.IsMap()) {
		for (const auto& entry : devices) {
			try {
				Override override;
				override.match.Add(entry.first.as<std::string>());
				override.theme = Util::Lower(Load::Value<std::string>(entry.second, "theme", ""));
				for (const auto& tag : Load::Strings(entry.second, "tags")) {
					override.tags.push_back(Util::Lower(tag));
				}
				_overrides.push_back(std::move(override));
			} catch (const std::exception& e) {
				logger::warn("{}: skipped a device entry: {}", Load::Where(), e.what());
			}
		}
	}

	logger::info("Devices: read facts from {}", a_file.string());
}

// the player's file: opinions, and facts (tags and themes it adds) that LoadFacts reads after the device mods'
void Devices::LoadUser()
{
	_user = {};
	_userFile = YAML::Node{ YAML::NodeType::Map };
	if (!fs::exists(UserFile)) {
		return;
	}

	try {
		Load::Scope scope{ std::string{ UserFile } };
		const auto node = YAML::LoadFile(std::string{ UserFile });
		if (node && node.IsMap()) {
			_userFile = node;
		}
		_user.Read(_userFile);
		logger::info("Devices: read the player's preferences");
	} catch (const std::exception& e) {
		logger::error("Devices: couldn't read {}: {}", UserFile, e.what());
	}
}

bool Devices::WriteUser()
{
	// the opinions are rewritten from _user; the rest of the file stays as it was
	for (const auto& level : OpinionLevels) {
		_userFile.remove(level.key);
	}
	for (const auto& entry : _user.Write()) {
		_userFile[entry.first.as<std::string>()] = entry.second;
	}

	std::error_code ec;
	fs::create_directories(fs::path{ UserFile }.parent_path(), ec);
	std::ofstream out{ std::string{ UserFile } };
	if (!out) {
		logger::error("Devices: couldn't write {}", UserFile);
		return false;
	}
	out << "# the player's device preferences and facts, for every mod using Adversity (see Devices.h in the framework).\n";
	out << "# Opinions (never, hate, dislike, like, love) list tag:x, words:x, a device's name or 0xID|Plugin.esp;\n";
	out << "# devices: gives a device tags or a theme, as in Devices/*.yaml\n";
	out << _userFile;
	return true;
}

void Devices::Load(std::string a_context)
{
	const auto context = Util::Lower(a_context);
	// a file that can't be parsed loses only its own context's or pack's preferences
	const auto readPrefs = [](const fs::path& a_file) -> std::optional<Prefs> {
		Load::Scope scope{ a_file.string() };
		try {
			Prefs prefs;
			const auto node = YAML::LoadFile(a_file.string());
			prefs.opinions.Read(node);
			for (const auto& entry : Load::Strings(node, "require")) {
				prefs.require.Add(entry);
			}
			return prefs;
		} catch (const std::exception& e) {
			logger::error("Devices: couldn't read {}: {}", a_file.string(), e.what());
			return std::nullopt;
		}
	};

	std::unique_lock lock{ _lock };
	std::erase_if(_prefs, [&](const auto& a_entry) { return a_entry.first == context || a_entry.first.starts_with(context + "/"); });

	const fs::path base{ std::format("Data/SKSE/AdversityFramework/Contexts/{}", a_context) };
	try {
		if (const auto file = base / "Config" / "devices.yaml"; fs::exists(file)) {
			if (auto prefs = readPrefs(file)) {
				_prefs[context] = std::move(*prefs);
				logger::info("Devices: read {}'s preferences", context);
			}
		}

		if (const auto packs = base / "Packs"; fs::is_directory(packs)) {
			for (const auto& pack : fs::directory_iterator(packs)) {
				if (const auto file = pack.path() / "devices.yaml"; pack.is_directory() && fs::exists(file)) {
					const auto id = context + "/" + Util::Lower(pack.path().filename().string());
					if (auto prefs = readPrefs(file)) {
						_prefs[id] = std::move(*prefs);
						logger::info("Devices: read {}'s preferences", id);
					}
				}
			}
		}
	} catch (const std::exception& e) {
		logger::error("Devices: couldn't read {}'s device preferences: {}", context, e.what());
	}
}

float Devices::GetMultiplier(const Request& a_request, const Device& a_device)
{
	float multiplier = _user.Of(a_device).value_or(1.0f);

	const auto context = Util::Lower(a_request.context);
	if (const auto iter = _prefs.find(context); iter != _prefs.end()) {
		multiplier *= iter->second.opinions.Of(a_device).value_or(1.0f);
	}
	if (!a_request.pack.empty()) {
		if (const auto iter = _prefs.find(context + "/" + Util::Lower(a_request.pack)); iter != _prefs.end()) {
			multiplier *= iter->second.opinions.Of(a_device).value_or(1.0f);
		}
	}

	if (a_request.equipper && !a_request.equipper->IsPlayerRef()) {
		multiplier *= Actors::GetDeviceMultiplier(context, a_request.equipper, a_device);
	}

	return multiplier;
}

// The devices a request can get, and whether theming decides among them. In order:
//  1. only devices that are what the request asks for (see "slots:" in Devices.h) and can be picked (IsPickable), that don't
//     share a slot with a device the target already has, that suit the target's sex (tag:male, tag:female), and that the
//     context's and pack's "require:" match
//  2. their multiplier: the player's opinion, the context's and the pack's, and the equipper's (Actors::GetDeviceMultiplier),
//     multiplied together. A device at 0 (never) is out
//  3. their theme score: the theme words (ThemeWords, or a facts file's theme) a device shares with one the target wears, in any
//     order, 2 for each and 1 for a color; failing any match with what it wears, with one it carries
// Theming wins when the best score is a real match, sharing a word that isn't a color, and some device with it isn't disliked or
// hated. Then only those devices are left (a_themeWins). Otherwise all of them are, and Pick weighs theme in
std::vector<Devices::Candidate> Devices::GetCandidates(const Request& a_request, bool& a_themeWins)
{
	a_themeWins = false;
	std::vector<Candidate> candidates;
	if (!a_request.target || !a_request.kwd) {
		return candidates;
	}

	std::set<RE::BGSKeyword*> filled;
	std::vector<std::vector<std::string>> worn;
	std::vector<std::vector<std::string>> carried;

	const auto inventory = a_request.target->GetInventory([](RE::TESBoundObject& a_object) { return a_object.IsArmor(); }, false);
	for (const auto& [item, data] : inventory) {
		const auto& [count, entry] = data;
		const auto armor = item->As<RE::TESObjectARMO>();
		if (count <= 0 || !armor) {
			continue;
		}

		if (_deviceKwd && armor->HasKeyword(_deviceKwd)) {
			const auto iter = _devices.find(armor->GetFormID());
			auto words = iter != _devices.end() ? iter->second.words : ThemeWords(Util::Lower(armor->GetName()));
			(entry && entry->IsWorn() ? worn : carried).push_back(std::move(words));
		} else if (_lockableKwd && armor->HasKeyword(_lockableKwd)) {
			for (const auto kwd : armor->GetKeywords()) {
				if (kwd && Util::Lower(EditorID(kwd)).starts_with("zad_devious")) {
					filled.insert(kwd);
				}
			}
		}
	}

	// what the request asks for: a listed slot is itself; an unlisted one, like zad_DeviousGagRing, is the last listed of what
	// has it (gag before hood, as a ring gag hood is a hood), so a request for it gets ring gags and not hoods
	auto category = RankOf(a_request.kwd);
	if (category == Device::NoCategory) {
		for (const auto& [id, device] : _devices) {
			if (device.HasSlot(a_request.kwd) && device.category != Device::NoCategory && IsPickable(device)) {
				category = category == Device::NoCategory ? device.category : (std::max)(category, device.category);
			}
		}
	}

	const auto base = a_request.target->GetActorBase();
	const bool male = base && base->GetSex() == RE::SEX::kMale;

	const auto context = Util::Lower(a_request.context);
	const DeviceMatcher* required[2]{ nullptr, nullptr };
	if (const auto iter = _prefs.find(context); iter != _prefs.end() && !iter->second.require.Empty()) {
		required[0] = &iter->second.require;
	}
	if (const auto iter = _prefs.find(context + "/" + Util::Lower(a_request.pack)); !a_request.pack.empty() && iter != _prefs.end() && !iter->second.require.Empty()) {
		required[1] = &iter->second.require;
	}

	struct Score
	{
		std::size_t score{ 0 };
		bool strong{ false };
	};
	const auto score = [](const Device& a_device, const std::vector<std::vector<std::string>>& a_refs) {
		Score best;
		for (const auto& ref : a_refs) {
			Score current;
			for (const auto& word : DeviceWords::Shared(a_device.words, ref)) {
				const bool color = _colors.contains(word);
				current.score += color ? 1 : 2;
				current.strong = current.strong || !color;
			}
			if (current.score > best.score || (current.score == best.score && current.strong)) {
				best = current;
			}
		}
		return best;
	};

	std::vector<Score> carriedScores;
	std::size_t bestWorn = 0;
	for (const auto& [id, device] : _devices) {
		if (!device.HasSlot(a_request.kwd) || !IsPickable(device)) {
			continue;
		}
		// a device no slot in "slots:" names isn't anything else, so it stays
		if (device.category != category && device.category != Device::NoCategory) {
			continue;
		}
		if (std::ranges::any_of(device.slots, [&](RE::BGSKeyword* a_slot) { return filled.contains(a_slot); })) {
			continue;
		}
		if ((device.tags.contains("male") && !male) || (device.tags.contains("female") && male)) {
			continue;
		}
		if (std::ranges::any_of(required, [&](const DeviceMatcher* a_require) { return a_require && !a_require->Matches(device); })) {
			continue;
		}

		const auto multiplier = GetMultiplier(a_request, device);
		if (multiplier <= 0.0f) {
			continue;
		}

		const auto wornScore = score(device, worn);
		bestWorn = (std::max)(bestWorn, wornScore.score);
		candidates.push_back({ &device, multiplier, wornScore.score, wornScore.strong });
		carriedScores.push_back(score(device, carried));
	}

	// nothing matches what the target wears: what it carries decides
	if (bestWorn == 0) {
		for (std::size_t i = 0; i < candidates.size(); i++) {
			candidates[i].score = carriedScores[i].score;
			candidates[i].strong = carriedScores[i].strong;
		}
	}

	std::size_t best = 0;
	for (const auto& candidate : candidates) {
		best = (std::max)(best, candidate.score);
	}
	if (best == 0) {
		return candidates;
	}

	// a match is strong unless every shared word is a color: "dark blue" isn't a theme, "red leather" is
	std::vector<Candidate> matching;
	bool strong = false;
	for (const auto& candidate : candidates) {
		if (candidate.score == best) {
			strong = strong || candidate.strong;
			if (candidate.multiplier >= 1.0f) {
				matching.push_back(candidate);
			}
		}
	}

	if (strong && !matching.empty()) {
		a_themeWins = true;
		return matching;
	}

	return candidates;
}

// Picks among GetCandidates. Devices are grouped by multiplier, a group is drawn with its multiplier as its weight however many
// devices it has, and then one of its devices with its best theme score. When theming didn't win, a group's weight also grows
// with its best score: multiplier * (1 + theme-bonus * score)
RE::TESObjectARMO* Devices::Pick(const Request& a_request)
{
	if (!_ready) {
		logger::warn("Devices: asked for a device before discovery finished");
	}

	std::shared_lock lock{ _lock };
	bool themeWins = false;
	const auto candidates = GetCandidates(a_request, themeWins);
	if (candidates.empty()) {
		logger::info("Devices::Pick: nothing fits {} for {}", EditorID(a_request.kwd), a_request.context);
		return nullptr;
	}

	std::map<long, std::vector<const Candidate*>> groups;
	for (const auto& candidate : candidates) {
		groups[std::lround(candidate.multiplier * 1000.0f)].push_back(&candidate);
	}

	std::vector<std::vector<const Candidate*>> members;
	std::vector<float> weights;
	for (auto& [key, group] : groups) {
		std::size_t best = 0;
		for (const auto candidate : group) {
			best = (std::max)(best, candidate->score);
		}
		std::erase_if(group, [&](const Candidate* a_candidate) { return a_candidate->score != best; });
		weights.push_back(group.front()->multiplier * (themeWins ? 1.0f : 1.0f + _themeBonus * static_cast<float>(best)));
		members.push_back(group);
	}

	const auto& group = members[PickWeighted(weights)];
	const auto chosen = group[PickUniform(group.size())];
	logger::info("Devices::Pick: {} for {} ({} candidates, theme {}): {} (x{}, score {})", EditorID(a_request.kwd), a_request.context,
		candidates.size(), themeWins ? "won" : "weighed", chosen->device->name, chosen->multiplier, chosen->score);

	return chosen->device->inventory;
}

std::vector<RE::TESObjectARMO*> Devices::GetPool(const Request& a_request)
{
	std::shared_lock lock{ _lock };
	bool themeWins = false;
	std::vector<RE::TESObjectARMO*> pool;
	for (const auto& candidate : GetCandidates(a_request, themeWins)) {
		pool.push_back(candidate.device->inventory);
	}
	return pool;
}

std::string Devices::GetPreference(std::string a_entry)
{
	std::shared_lock lock{ _lock };
	return _user.LevelOf(a_entry);
}

bool Devices::SetPreference(std::string a_entry, std::string a_level)
{
	std::unique_lock lock{ _lock };
	if (a_entry.empty() || !_user.Set(a_entry, a_level)) {
		return false;
	}
	logger::info("Devices: the player's opinion of {} is now {}", a_entry, a_level.empty() ? "none" : a_level);
	return WriteUser();
}

std::vector<std::string> Devices::GetPreferenceEntries()
{
	std::shared_lock lock{ _lock };
	return _user.Entries();
}

std::vector<std::string> Devices::GetTags()
{
	std::shared_lock lock{ _lock };
	std::set<std::string> tags;
	for (const auto& [tag, phrases] : _tagWords) {
		tags.insert(tag);
	}
	for (const auto& [id, device] : _devices) {
		if (IsPickable(device)) {
			tags.insert(device.tags.begin(), device.tags.end());
		}
	}
	return { tags.begin(), tags.end() };
}

bool Devices::TagDevice(RE::TESObjectARMO* a_device, std::string a_tag)
{
	if (!a_device || a_tag.empty()) {
		return false;
	}

	std::unique_lock lock{ _lock };
	const std::string name{ a_device->GetName() };
	const auto tag = Util::Lower(a_tag);

	auto entry = _userFile["devices"][name];
	auto tags = entry["tags"].as<std::vector<std::string>>(std::vector<std::string>{});
	if (std::ranges::find(tags, tag) == tags.end()) {
		tags.push_back(tag);
	}
	entry["tags"] = tags;
	if (!WriteUser()) {
		return false;
	}

	LoadFacts();
	logger::info("Devices: tagged {} {}", name, tag);
	return true;
}

std::vector<RE::TESObjectARMO*> Devices::GetWornDevices(RE::Actor* a_actor)
{
	std::vector<RE::TESObjectARMO*> worn;
	if (!a_actor || !_deviceKwd) {
		return worn;
	}

	const auto inventory = a_actor->GetInventory([](RE::TESBoundObject& a_object) { return a_object.IsArmor(); }, false);
	for (const auto& [item, data] : inventory) {
		const auto& [count, entry] = data;
		const auto armor = item->As<RE::TESObjectARMO>();
		if (count > 0 && armor && entry && entry->IsWorn() && armor->HasKeyword(_deviceKwd)) {
			worn.push_back(armor);
		}
	}
	return worn;
}

std::string Devices::Describe(RE::TESObjectARMO* a_device, const Request& a_request)
{
	if (!a_device) {
		return "none";
	}

	std::shared_lock lock{ _lock };
	const auto iter = _devices.find(a_device->GetFormID());
	if (iter == _devices.end()) {
		return std::format("{}: not a device Adversity knows", a_device->GetName());
	}

	const auto& device = iter->second;
	std::vector<std::string> slots;
	for (const auto slot : device.slots) {
		slots.push_back(EditorID(slot));
	}
	std::vector<std::string> tags{ device.tags.begin(), device.tags.end() };
	std::ranges::sort(tags);

	const auto category = device.category == Device::NoCategory ? std::string{ "none" } : _slotRanks[device.category];
	return std::format("{} ({}): {}\n  slots: {} (is {})\n  tags: {}\n  theme: {}\n  player: {}, multiplier: x{:.2f}",
		a_device->GetName(), Util::GetFormIDString(a_device), IsPickable(device) ? "pickable" : "not pickable",
		Join(slots), category, Join(tags), Join(device.words, " "), _user.LevelOf(a_device->GetName()).empty() ? "no opinion" : _user.LevelOf(a_device->GetName()),
		GetMultiplier(a_request, device));
}
