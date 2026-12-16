#pragma once

#include "Util.h"

namespace Adversity
{
	struct Sequence
	{
		std::string key;
	};

	struct Piece
	{
		inline bool IsValid() const { return armo != nullptr; }
		std::string id;
		std::string name;
		RE::TESObjectARMO* armo = nullptr;
		bool optional = false;
		bool nothing = true;
		std::vector<std::string> kwds;  // every keyword its outfit has given it
	};

	struct Variant
	{
		inline bool IsValid() const 
		{
			for (const auto& piece : pieces) {
				if (!piece.IsValid()) {
					logger::info("piece: {} {} is invalid", piece.name, piece.id);
					return false;
				}
			}

			return true;
		}
		inline bool HasTags(std::vector<std::string> a_tags, bool a_all) const
		{
			if (a_all) {
				for (const auto& tag : a_tags) {
					if (!tags.contains(tag))
						return false;
				}

				return true;
			} else {
				for (const auto& tag : a_tags) {
					if (tags.contains(tag))
						return true;
				}

				return false;
			}
		}
		std::string id;   // context/pack/file/key
		std::string key;  // what tells it apart within its file, see Outfits::MakeKey
		std::vector<Piece> pieces;
		std::vector<Sequence> sequence;
		int severity = 0;
		std::unordered_set<std::string> tags;

	};

	struct Outfit
	{
		inline bool Validate()
		{
			const auto outfitId{ id };
			int index = 0;
			std::erase_if(variants, [outfitId, &index](Variant a_var) {
				if (a_var.IsValid())
					return false;

				logger::info("{} variant at index {} is invalid", outfitId, index++);
				return true;
			});


			if (name.empty())
				name = id;
			return !id.empty() && !variants.empty();
		}
		std::string id;
		std::string name;
		std::vector<Variant> variants;
	};

	class Outfits
	{
	public:
		static void Load(std::string a_context, std::string a_pack);
		static void Load(std::string a_id, Outfit a_outfit);

		// A variant's key is its id in the YAML, or else is made from its pieces as the file lists them, whether or not they're
		// loaded. So it stays the same when variants are added, removed or reordered, when their severity or tags change, and
		// whatever armor mods are installed
		static std::string MakeKey(std::string a_id, const std::vector<Piece>& a_pieces);

		// Outfits the player's been given and is held to are copied into the save under a_key, so they stay as they were given
		// however the files change. While one's kept, its id refers to the copy. Keeping replaces what a_key had before
		static void Keep(const std::string& a_key, const std::vector<std::string>& a_ids);
		static void Release(const std::string& a_key);

		static void Save(SKSE::SerializationInterface* a_intfc);
		static void Load(SKSE::SerializationInterface* a_intfc);
		static void Revert();

		static Outfit* GetOutfit(std::string a_context, std::string a_pack, std::string a_name);
		static Outfit* GetOutfit(std::string a_id);
		static Variant* GetVariant(std::string a_id);
		static Variant* GetNextOutfit(std::string a_variant, int a_targetSeverity);
		static bool Validate(std::vector<std::string> a_ids);
		static bool AddVariant(std::string a_context, std::string a_pack, std::string a_name);
	private:
		static inline std::unordered_map<std::string, Outfit> _outfits;
		static inline std::unordered_map<std::string, Variant> _variants;
		static inline std::map<std::string, std::vector<Variant>> _kept;
	};
}

namespace YAML
{
	using namespace Adversity;

	template <>
	struct convert<Sequence>
	{
		static bool decode(const Node& node, Sequence& rhs)
		{
			rhs.key = node.IsScalar() ? node.as<std::string>("") : Load::Value<std::string>(node, "key", "");
			return !rhs.key.empty();
		}
	};

	template <>
	struct convert<Piece>
	{
		static bool decode(const Node& node, Piece& rhs)
		{
			// a piece whose armor isn't loaded is kept here, unresolved: the variant decides whether it can do without it
			rhs.id = Load::Value<std::string>(node, "id", "");
			if (rhs.id.empty()) {
				logger::warn("{}: skipped a piece with no id", Load::Where());
				return false;
			}
			rhs.name = Load::Value<std::string>(node, "name", "");
			rhs.armo = Util::GetFormFromString<RE::TESObjectARMO>(rhs.id);

			if (rhs.armo) {
				for (const auto& kwd : Load::Strings(node, "addKeywords")) {
					Util::AddKwd(rhs.armo, kwd);
					rhs.kwds.push_back(kwd);
				}
			}

			rhs.optional = Load::Value<std::string>(node, "optional", "false") == "true";
			rhs.nothing = Load::Value<std::string>(node, "nothing", "true") == "true";

			return true;
		}
	};

	template <>
	struct convert<Variant>
	{
		static bool decode(const Node& node, Variant& rhs)
		{
			// a missing optional piece is left out; a missing required one makes the variant unwearable, so it's skipped
			rhs.pieces = Load::List<Piece>(node, "pieces", "piece");
			rhs.key = Outfits::MakeKey(Load::Value<std::string>(node, "id", ""), rhs.pieces);

			std::vector<std::string> missing;
			std::erase_if(rhs.pieces, [&](const Piece& a_piece) {
				if (a_piece.IsValid())
					return false;
				const auto label = a_piece.name.empty() ? a_piece.id : std::format("{} ({})", a_piece.name, a_piece.id);
				if (a_piece.optional) {
					logger::info("{}: left out optional piece {}, which isn't loaded", Load::Where(), label);
				} else {
					missing.push_back(label);
				}
				return true;
			});
			if (!missing.empty()) {
				logger::warn("{}: skipped a variant, its pieces {} aren't loaded", Load::Where(), Util::Join(missing, ", "));
				return false;
			}
			if (rhs.pieces.empty()) {
				logger::warn("{}: skipped a variant with no pieces", Load::Where());
				return false;
			}

			const auto kwds = Load::Strings(node, "addKeywords");
			for (auto& piece : rhs.pieces) {
				if (const auto& armo = piece.armo) {
					for (const auto& kwd : kwds) {
						Util::AddKwd(armo, kwd);
						piece.kwds.push_back(kwd);
					}
				}
			}

			rhs.severity = Load::Value<int>(node, "severity", 0);
			rhs.sequence = Load::List<Sequence>(node, "sequence", "sequence entry");

			auto tags = Load::Strings(node, "tags");
			rhs.tags = std::unordered_set<std::string>{ tags.begin(), tags.end() };

			return true;
		}
	};

	template <>
	struct convert<Outfit>
	{
		static bool decode(const Node& node, Outfit& rhs)
		{
			// the name falls back to the id (Outfit::Validate); the outfit fails only if none of its variants can be worn
			rhs.name = Load::Value<std::string>(node, "name", "");
			rhs.variants = Load::List<Variant>(node, "variants", "variant");

			const auto kwds = Load::Strings(node, "addKeywords");
			for (auto& variant : rhs.variants) {

				const auto price = 500 / (int)variant.pieces.size();

				for (auto& piece : variant.pieces) {
					if (const auto armo = piece.armo) {
						armo->value = price > armo->value ? armo->value : price;
						for (const auto& kwd : kwds) {
							Util::AddKwd(armo, kwd);
							piece.kwds.push_back(kwd);
						}
					}
				}
			}

			return true;
		}
	};
}