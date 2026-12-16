#pragma once

#include "Device.h"

namespace Adversity
{
	// Picks devices for an actor. Devices are found as the game loads: every inventory device (zad_InventoryDevice) from a plugin
	// a facts file allows, with the slots (zad_Devious* keywords) of the rendered device Devious Devices gives for it. What
	// isn't in a device's name comes from three layers of files in Data/SKSE/AdversityFramework, read in this order:
	//
	// Config/devices.yaml, Adversity's settings for every device:
	//   slots: [zad_DeviousHarness, zad_DeviousCollar] # what a device is when it has several: the first it has. A request for
	//                                                 # a listed slot only gets devices that are that; for an unlisted one
	//                                                 # (zad_DeviousGagRing), devices that are what most plainly has it (gags)
	//   theme-words: [leather, iron]                  # words in a name that make its theme (see GetCandidates)
	//   colors: [black, red, dark]                    # theme words too weak to make a theme alone, like colors
	//   theme-bonus: 0.5                              # see Pick
	//
	// Devices/*.yaml, one per device mod, about its devices (a mod or patch can ship its own):
	//   plugins: [Devious Devices - Integration.esm]  # whose devices can be picked
	//   tags:
	//     rope: [rope]                                # a device has the tag if its name has any of these words
	//     male: [cockcage]                            # male and female devices only go to actors of that sex
	//   exclude: [tag:x, Some Device, 0x12|Mod.esp]   # never picked
	//   devices:
	//     Some Device:                                # or 0x12|Mod.esp
	//       theme: red leather                        # what theming compares in place of its name's theme words
	//       tags: [leather]
	//   It can add slots (after the listed ones), theme-words and colors, but not theme-bonus.
	//
	// Config/devices.custom.yaml, the player's, for every mod: their opinions (below), and anything a facts file can have,
	// added last. Adversity writes it (SetPreference, TagDevice).
	//
	// Preferences are opinions (Opinion.h) on devices: lists of tag:x, words:x, names and 0xID|Plugin.esp (see DeviceMatcher) under
	// never, hate, love, dislike and like. Besides the player's, a context's are in its Config/devices.yaml and a pack's in its
	// folder's devices.yaml; those two can also have "require:", a list only devices it matches can be picked from. Traits and
	// actors have "devices:" (see Actors::GetDeviceMultiplier)
	class Devices
	{
	public:
		// what to pick a device for
		struct Request
		{
			std::string context;
			RE::Actor* target{ nullptr };
			RE::BGSKeyword* kwd{ nullptr };
			RE::Actor* equipper{ nullptr };  // whose opinions count, besides the player's
			std::string pack;                // the pack's name in the context, for its preferences
		};

		static void Init();
		// rereads the facts files and the player's preferences
		static void Reload();
		// asks Devious Devices for each device's rendered device, on every load until one round has finished: the VM doesn't run
		// scripts at the main menu, and loading a save throws away calls still queued, so a round can be lost
		static void Discover();
		static inline bool IsReady() { return _ready; }
		static void Load(std::string a_context);

		// a device for the request: see the comment in Devices.cpp. None if nothing fits
		static RE::TESObjectARMO* Pick(const Request& a_request);
		// the devices Pick draws from
		static std::vector<RE::TESObjectARMO*> GetPool(const Request& a_request);

		static inline std::vector<RE::BGSKeyword*> GetExclKwds() { return _excludeKwds; }

		// the player's preferences: entry is tag:x, a device's name or 0xID|Plugin.esp; level is an opinion level, "" to clear
		static std::string GetPreference(std::string a_entry);
		static bool SetPreference(std::string a_entry, std::string a_level);
		static std::vector<std::string> GetPreferenceEntries();
		// every tag a device has, sorted
		static std::vector<std::string> GetTags();
		// tags a device in the player's file (Config/devices.custom.yaml)
		static bool TagDevice(RE::TESObjectARMO* a_device, std::string a_tag);
		// the inventory devices an actor wears
		static std::vector<RE::TESObjectARMO*> GetWornDevices(RE::Actor* a_actor);
		// a device's tags, theme and how the request's actors feel about it, for the console
		static std::string Describe(RE::TESObjectARMO* a_device, const Request& a_request);

		// for DiscoverCallback
		static void Found(RE::TESObjectARMO* a_inventory, RE::TESObjectARMO* a_rendered, int a_round);

	private:
		struct Override
		{
			DeviceMatcher match;
			std::string theme;
			std::vector<std::string> tags;
		};

		struct Prefs
		{
			DeviceOpinions opinions;
			DeviceMatcher require;
		};

		struct Candidate
		{
			const Device* device;
			float multiplier;
			std::size_t score;  // theme words shared with what the target wears, or carries: 2 for each, 1 for a color
			bool strong;        // some shared word isn't a color
		};

		static void LoadFacts();
		enum class FactsFile
		{
			Settings,  // Config/devices.yaml
			Mod,       // Devices/*.yaml
			Player     // Config/devices.custom.yaml
		};
		static void ReadFacts(const fs::path& a_file, FactsFile a_kind, const YAML::Node* a_node = nullptr);
		static void LoadUser();
		static bool WriteUser();
		static Device Make(RE::TESObjectARMO* a_inventory, RE::TESObjectARMO* a_rendered);
		static void Apply(Device& a_device);
		static std::vector<std::string> ThemeWords(const std::string& a_name);
		static std::size_t RankOf(RE::BGSKeyword* a_slot);
		static bool IsPickable(const Device& a_device);
		static std::vector<Candidate> GetCandidates(const Request& a_request, bool& a_themeWins);
		static float GetMultiplier(const Request& a_request, const Device& a_device);

		static inline std::shared_mutex _lock;
		static inline std::atomic<bool> _ready{ false };
		static inline std::atomic<int> _pending{ 0 };
		static inline std::atomic<int> _round{ 0 };  // a lost round's late answers don't count towards the current one

		// all inventory devices found, pickable or not: theming compares names with any of them
		static inline std::unordered_map<RE::FormID, Device> _devices;

		// facts
		static inline std::unordered_set<std::string> _plugins;
		static inline std::unordered_set<std::string> _colors;
		static inline std::unordered_set<std::string> _themeWords;
		static inline std::vector<std::string> _slotRanks;  // editor IDs, lower case, first wins
		static inline float _themeBonus{ 0.5f };
		static inline std::map<std::string, std::vector<std::vector<std::string>>> _tagWords;
		static inline DeviceMatcher _exclude;
		static inline std::vector<Override> _overrides;

		// preferences
		static inline DeviceOpinions _user;
		static inline YAML::Node _userFile{ YAML::NodeType::Map };  // the whole player's file, opinions and facts
		static inline std::unordered_map<std::string, Prefs> _prefs;  // by context, and context/pack

		static inline std::vector<RE::BGSKeyword*> _excludeKwds;
		static inline RE::BGSKeyword* _lockableKwd{ nullptr };
		static inline RE::BGSKeyword* _deviceKwd{ nullptr };
		static inline std::vector<RE::BGSKeyword*> _blockKwds;
	};
}
