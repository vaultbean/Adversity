#pragma once

#include "Actors.h"
#include "Combat.h"
#include "Contexts.h"
#include "Events.h"
#include "Outfits.h"

namespace Adversity::Saves
{
	inline const auto RecordName = _byteswap_ulong('ADVY');
	// v0 wrote form lists as raw pointers and string lists as raw std::string bytes, and its
	// loader discarded everything it read, so v0 records are skipped rather than parsed. v2 adds actor data (Actors::Save).
	inline constexpr std::uint32_t RecordVersion = 2;

	inline const auto CombatRecordName = _byteswap_ulong('ADVC');
	inline constexpr std::uint32_t CombatRecordVersion = 1;

	inline const auto OutfitRecordName = _byteswap_ulong('ADVO');
	inline constexpr std::uint32_t OutfitRecordVersion = 1;

	inline void Save(SKSE::SerializationInterface* a_intfc) {
		Actors::PersistAll();
		Contexts::PersistAll();
		Events::PersistAll();

		if (!a_intfc->WriteRecord(CombatRecordName, CombatRecordVersion, Combat::suppressed.load())) {
			logger::error("Unable to write combat suppression to the cosave.");
		}

		if (a_intfc->OpenRecord(OutfitRecordName, OutfitRecordVersion)) {
			Outfits::Save(a_intfc);
		} else {
			logger::error("Unable to write the outfits being kept to the cosave.");
		}

		if (!a_intfc->OpenRecord(RecordName, RecordVersion)) {
			logger::error("Unable to open record to write cosave data.");
			return;
		}

		Contexts::Save(a_intfc); 
		Events::Save(a_intfc);
		Actors::Save(a_intfc);
	}

	inline void Load(SKSE::SerializationInterface* a_intfc)
	{
		uint32_t type;
		uint32_t version;
		uint32_t length;
		while (a_intfc->GetNextRecordInfo(type, version, length)) {
			if (type == RecordName) {
				if (version < 1 || version > RecordVersion) {
					logger::info("skipping cosave record version {} (expected {})", version, RecordVersion);
				} else if (length > 0) {
					Contexts::Load(a_intfc);
					Events::Load(a_intfc);
					if (version >= 2) {
						Actors::Load(a_intfc);
					}
				}
			} else if (type == OutfitRecordName && version == OutfitRecordVersion) {
				Outfits::Load(a_intfc);
			} else if (type == CombatRecordName && version == CombatRecordVersion) {
				bool suppressed = false;
				if (a_intfc->ReadRecordData(suppressed) && suppressed) {
					Combat::Suppress();
				}
			}
		}

		Contexts::Reload();
	}

	inline void Revert(SKSE::SerializationInterface*)
	{
		Contexts::Revert();
		Events::Revert();
		Actors::Revert();
		Outfits::Revert();
		Combat::Restore();
	}
}