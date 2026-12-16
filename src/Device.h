#pragma once

#include "Opinion.h"
#include "Util.h"

namespace Adversity
{
	// an inventory device Adversity can pick, found as the game loads (see Devices::Discover)
	struct Device
	{
		RE::TESObjectARMO* inventory{ nullptr };
		RE::TESObjectARMO* rendered{ nullptr };
		std::string name;                      // lower case
		std::vector<std::string> words;        // what theming compares: its theme's words if a facts file gives one, else its name's theme words
		std::unordered_set<std::string> tags;  // lower case
		std::vector<RE::BGSKeyword*> slots;    // the zad_Devious* keywords of the rendered device, what a pick asks for
		std::size_t category{ NoCategory };    // what it is: the first of the facts files' "slots:" it has (see Devices::Apply)

		static constexpr std::size_t NoCategory = static_cast<std::size_t>(-1);

		inline bool HasSlot(RE::BGSKeyword* a_kwd) const { return std::ranges::find(slots, a_kwd) != slots.end(); }
	};

	namespace DeviceWords
	{
		// a name's words, lower case: "Red Leather Cuffs (Arms)" is red, leather, cuffs, arms
		inline std::vector<std::string> Split(const std::string& a_text)
		{
			std::vector<std::string> words;
			std::string word;
			for (const unsigned char c : a_text) {
				if (std::isalnum(c)) {
					word.push_back(static_cast<char>(std::tolower(c)));
				} else if (!word.empty()) {
					words.push_back(word);
					word.clear();
				}
			}
			if (!word.empty()) {
				words.push_back(word);
			}
			return words;
		}

		// whether a_phrase's words appear together in a_words
		inline bool Contains(const std::vector<std::string>& a_words, const std::vector<std::string>& a_phrase)
		{
			if (a_phrase.empty() || a_phrase.size() > a_words.size())
				return false;
			for (std::size_t i = 0; i + a_phrase.size() <= a_words.size(); i++) {
				if (std::equal(a_phrase.begin(), a_phrase.end(), a_words.begin() + i))
					return true;
			}
			return false;
		}

		// the words two devices' themes share, in any order: Heavy Leather Gag (Black) and Black Leather Blindfold share black, leather
		inline std::vector<std::string> Shared(const std::vector<std::string>& a_lhs, const std::vector<std::string>& a_rhs)
		{
			std::vector<std::string> shared;
			for (const auto& word : a_lhs) {
				if (std::ranges::find(a_rhs, word) != a_rhs.end() && std::ranges::find(shared, word) == shared.end()) {
					shared.push_back(word);
				}
			}
			return shared;
		}
	}

	// which devices a list names. Each entry is a tag (tag:rope), words in a device's name (words:black leather), a device's name
	// (any case, every device with that name), or a device by "0xID|Plugin.esp" (its inventory item)
	class DeviceMatcher
	{
	public:
		inline void Add(const std::string& a_entry)
		{
			if (a_entry.starts_with("tag:")) {
				_tags.insert(Util::Lower(a_entry.substr(4)));
			} else if (a_entry.starts_with("words:")) {
				_phrases.push_back(DeviceWords::Split(a_entry.substr(6)));
			} else if (const auto form = Util::ParseFormId(a_entry) ? Util::GetFormFromString(a_entry) : nullptr) {
				_forms.insert(form->GetFormID());
			} else {
				_names.insert(Util::Lower(a_entry));
			}
		}

		inline bool Empty() const { return _tags.empty() && _forms.empty() && _names.empty() && _phrases.empty(); }

		inline bool Matches(const Device& a_device) const
		{
			if (_forms.contains(a_device.inventory->GetFormID()) || _names.contains(a_device.name))
				return true;
			if (std::ranges::any_of(_tags, [&](const std::string& a_tag) { return a_device.tags.contains(a_tag); }))
				return true;
			if (_phrases.empty())
				return false;
			const auto words = DeviceWords::Split(a_device.name);
			return std::ranges::any_of(_phrases, [&](const auto& a_phrase) { return DeviceWords::Contains(words, a_phrase); });
		}

		// a name or form beats a tag, as with events
		inline bool MatchesExactly(const Device& a_device) const
		{
			return _forms.contains(a_device.inventory->GetFormID()) || _names.contains(a_device.name);
		}

	private:
		std::unordered_set<std::string> _tags;
		std::unordered_set<RE::FormID> _forms;
		std::unordered_set<std::string> _names;
		std::vector<std::vector<std::string>> _phrases;
	};

	// how someone feels about devices: "devices:" in a trait's or an actor's config, or a preferences file (see Devices). The
	// levels are the event ones (Opinion.h), each a list of DeviceMatcher entries
	class DeviceOpinions
	{
	public:
		inline void Read(const YAML::Node& a_node)
		{
			if (!a_node || !a_node.IsMap())
				return;
			for (std::size_t i = 0; i < OpinionLevels.size(); i++) {
				_raw[i] = Load::Strings(a_node, OpinionLevels[i].key);
			}
			Resolve();
		}

		// forms named by "0xID|Plugin" resolve once plugins are loaded, so this runs after Read
		inline void Resolve()
		{
			for (std::size_t i = 0; i < OpinionLevels.size(); i++) {
				_levels[i] = {};
				for (const auto& entry : _raw[i]) {
					_levels[i].Add(entry);
				}
			}
		}

		inline bool Empty() const
		{
			return std::ranges::all_of(_raw, [](const auto& a_entries) { return a_entries.empty(); });
		}

		// the multiplier for a device, or none without an opinion on it. A name or form beats a tag in any level
		inline std::optional<float> Of(const Device& a_device) const
		{
			if (Empty())
				return std::nullopt;
			for (std::size_t i = 0; i < OpinionLevels.size(); i++) {
				if (_levels[i].MatchesExactly(a_device))
					return OpinionLevels[i].multiplier;
			}
			for (std::size_t i = 0; i < OpinionLevels.size(); i++) {
				if (_levels[i].Matches(a_device))
					return OpinionLevels[i].multiplier;
			}
			return std::nullopt;
		}

		// the level an entry is written in, "" if none
		inline std::string LevelOf(const std::string& a_entry) const
		{
			const auto entry = Util::Lower(a_entry);
			for (std::size_t i = 0; i < OpinionLevels.size(); i++) {
				if (std::ranges::any_of(_raw[i], [&](const std::string& a_raw) { return Util::Lower(a_raw) == entry; }))
					return OpinionLevels[i].key;
			}
			return "";
		}

		// moves an entry to a level, or out of all of them with ""; false for a level that doesn't exist
		inline bool Set(const std::string& a_entry, const std::string& a_level)
		{
			const auto level = Util::Lower(a_level);
			const auto index = std::ranges::find_if(OpinionLevels, [&](const OpinionLevel& a_known) { return level == a_known.key; });
			if (!level.empty() && index == OpinionLevels.end())
				return false;

			const auto entry = Util::Lower(a_entry);
			for (auto& entries : _raw) {
				std::erase_if(entries, [&](const std::string& a_raw) { return Util::Lower(a_raw) == entry; });
			}
			if (!level.empty()) {
				_raw[std::distance(OpinionLevels.begin(), index)].push_back(a_entry);
			}
			Resolve();
			return true;
		}

		// every entry, as written
		inline std::vector<std::string> Entries() const
		{
			std::vector<std::string> entries;
			for (const auto& level : _raw) {
				entries.insert(entries.end(), level.begin(), level.end());
			}
			return entries;
		}

		inline YAML::Node Write() const
		{
			YAML::Node node{ YAML::NodeType::Map };
			for (std::size_t i = 0; i < OpinionLevels.size(); i++) {
				if (!_raw[i].empty()) {
					node[OpinionLevels[i].key] = _raw[i];
				}
			}
			return node;
		}

	private:
		std::array<std::vector<std::string>, OpinionLevels.size()> _raw;
		std::array<DeviceMatcher, OpinionLevels.size()> _levels;
	};
}
