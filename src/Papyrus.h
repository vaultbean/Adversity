#pragma once
#include "Contexts.h"
#include "Packs.h"
#include "Util.h"
#include "Willpower.h"
#include "Devices.h"
#include "Outfits.h"
#include "Tattoos.h"
#include "Events.h"
#include "Statuses.h"
#include "Actors.h"
#include "Combat.h"
#include "Geography.h"

namespace
{
	using namespace Adversity;

	std::vector<std::string> Filter(std::vector<Event*> a_items, std::function<bool(Event* a_event)> a_check)
	{
		std::vector<std::string> ids;

		for (const auto item : a_items)
		{
			if (a_check(item))
			{
				ids.push_back(item->GetId());
			}
		}

		return ids;
	}
}

namespace Adversity::Papyrus
{
	std::vector<std::string> GetContextEvents(RE::StaticFunctionTag*, std::string a_context)
	{
		return Events::GetIds(Events::GetInContext(a_context));
	}

	std::vector<std::string> GetContextTags(RE::StaticFunctionTag*, std::string a_context)
	{
		const auto& events = Events::GetInContext(a_context);
		std::set<std::string> tags;

		for (auto ev : events) {
			for (const auto& tag : ev->GetTags()) {
				tags.insert(tag);
			}
		}

		return std::vector<std::string>{ tags.begin(), tags.end() };
	}

	std::string GetPackName(RE::StaticFunctionTag*, std::string a_pack) {
		if (const auto pack = Packs::GetById(a_pack)) {
			return pack->GetName();
		}

		return "";
	}
	std::vector<std::string> GetPackEvents(RE::StaticFunctionTag*, std::string a_pack)
	{
		return Events::GetIds(Events::GetInPack(a_pack));
	}

	std::vector<std::string> GetPacks(RE::StaticFunctionTag*, std::string a_context)
	{
		return Packs::GetIds(Packs::GetByContext(a_context));
	}

	RE::TESQuest* GetPackQuest(RE::StaticFunctionTag*, std::string a_pack)
	{
		if (auto pack = Packs::GetById(a_pack))
			return pack->GetQuest();
		return nullptr;
	}

	std::vector<int> SumArrays(RE::StaticFunctionTag*, std::vector<int> a_1, std::vector<int> a_2)
	{
		std::vector<int> ans;
		if (a_1.size() != a_2.size()) {
			logger::error("mismatched number of weights {} {}", a_1.size(), a_2.size());
			return ans;
		}
		
		ans.resize(a_1.size());
		for (auto i = 0; i < a_1.size(); i++) {
			ans[i] = a_1[i] + a_2[i];
		}

		return ans;
	}

	float GetWillpower(RE::StaticFunctionTag*)
	{
		return Willpower::GetWillpower();
	}

	bool IsWillpowerLow(RE::StaticFunctionTag*)
	{
		return Willpower::IsWillpowerLow();
	}

	bool IsWillpowerHigh(RE::StaticFunctionTag*)
	{
		return Willpower::IsWillpowerHigh();
	}

	float GetResistance(RE::StaticFunctionTag*)
	{
		return Willpower::GetResistance();
	}

	void ModResistance(RE::StaticFunctionTag*, float a_delta)
	{
		Willpower::ModResistance(a_delta);
	}

	int GetWeightedIndex(RE::StaticFunctionTag*, std::vector<int> a_weights)
	{
		return Util::GetWeightedIndex(a_weights);
	}

	std::vector<std::string> FilterByPrefix(RE::StaticFunctionTag*, std::vector<std::string> a_strs, std::string a_prefix)
	{
		return Util::FilterByPrefix(a_strs, a_prefix);
	}

	std::vector<std::string> RemovePrefix(RE::StaticFunctionTag*, std::vector<std::string> a_strs, std::string a_prefix)
	{
		std::vector<std::string> transform;
		std::size_t len{ a_prefix.size() };

		std::transform(a_strs.begin(), a_strs.end(), std::back_inserter(transform), [&a_prefix, len](std::string a_str) {			
			return Util::RemovePrefix(a_str, a_prefix);
		});

		return transform;
	}

	// devices: see Devices.h
	inline Devices::Request DeviceRequest(std::string a_context, RE::Actor* a_target, RE::BGSKeyword* a_kwd, RE::Actor* a_equipper, std::string a_pack)
	{
		return Devices::Request{ a_context, a_target, a_kwd, a_equipper, a_pack };
	}

	inline RE::TESObjectARMO* GetDeviceForActor(RE::StaticFunctionTag*, std::string a_context, RE::Actor* a_target, RE::BGSKeyword* a_kwd, RE::Actor* a_equipper, std::string a_pack)
	{
		return Devices::Pick(DeviceRequest(a_context, a_target, a_kwd, a_equipper, a_pack));
	}

	inline std::vector<RE::TESObjectARMO*> GetDevicesForActor(RE::StaticFunctionTag*, std::string a_context, RE::Actor* a_target, RE::BGSKeyword* a_kwd, RE::Actor* a_equipper, std::string a_pack)
	{
		return Devices::GetPool(DeviceRequest(a_context, a_target, a_kwd, a_equipper, a_pack));
	}

	// older: GetDevicesForActor without an equipper or pack
	inline std::vector<RE::TESObjectARMO*> GetDevicesByKeyword(RE::StaticFunctionTag*, std::string a_context, RE::Actor* a_actor, RE::BGSKeyword* a_kwd)
	{
		return Devices::GetPool(DeviceRequest(a_context, a_actor, a_kwd, nullptr, ""));
	}

	inline std::string GetDevicePreference(RE::StaticFunctionTag*, std::string a_entry)
	{
		return Devices::GetPreference(a_entry);
	}

	inline bool SetDevicePreference(RE::StaticFunctionTag*, std::string a_entry, std::string a_level)
	{
		return Devices::SetPreference(a_entry, a_level);
	}

	inline std::vector<std::string> GetDevicePreferenceEntries(RE::StaticFunctionTag*)
	{
		return Devices::GetPreferenceEntries();
	}

	inline std::vector<std::string> GetDeviceTags(RE::StaticFunctionTag*)
	{
		return Devices::GetTags();
	}

	inline bool TagDevice(RE::StaticFunctionTag*, RE::TESObjectARMO* a_device, std::string a_tag)
	{
		return Devices::TagDevice(a_device, a_tag);
	}

	inline std::vector<RE::TESObjectARMO*> GetWornDevices(RE::StaticFunctionTag*, RE::Actor* a_actor)
	{
		return Devices::GetWornDevices(a_actor);
	}

	inline std::string DescribeDevice(RE::StaticFunctionTag*, RE::TESObjectARMO* a_device, std::string a_context, RE::Actor* a_target, RE::Actor* a_equipper, std::string a_pack)
	{
		return Devices::Describe(a_device, DeviceRequest(a_context, a_target, nullptr, a_equipper, a_pack));
	}

	std::vector<std::string> GetOutfits(RE::StaticFunctionTag*, std::string a_context, std::string a_pack, std::string a_name)
	{
		std::vector<std::string> variants;
		if (const auto outfit = Outfits::GetOutfit(a_context, a_pack, a_name)) {
			
			variants.reserve(outfit->variants.size());

			for (const auto& variant : outfit->variants) {
				logger::info("adding variant {} for {}", variant.id, a_name);
				variants.push_back(variant.id);
			}

		} else {
			logger::error("failed to find outfit: {}/{}/{}", a_context, a_pack, a_name);
		}

		return variants;
	}

	std::vector<std::string> GetOutfitTags(RE::StaticFunctionTag*, std::string a_variant)
	{
		if (const auto& variant = Outfits::GetVariant(a_variant)) {
			return std::vector<std::string>{ variant->tags.begin(), variant->tags.end() };
		}

		return std::vector<std::string>{};
	}

	bool AddVariant(RE::StaticFunctionTag*, std::string a_context, std::string a_pack, std::string a_name) {
		return Outfits::AddVariant(a_context, a_pack, a_name);
	}

	std::vector<std::string> FilterOutfitsBySeverity(RE::StaticFunctionTag*, std::vector<std::string> a_variants, int a_severity, bool a_greater, bool a_equal)
	{
		std::vector<std::string> filtered;
		for (const auto& variantId : a_variants) {
			if (const auto variant = Outfits::GetVariant(variantId)) {
				const auto severity = variant->severity;

				if (a_equal && severity == a_severity)
					filtered.push_back(variantId);
				else if (a_greater && severity > a_severity)
					filtered.push_back(variantId);
				else if (!a_greater && severity < a_severity)
					filtered.push_back(variantId);
			}
		}

		return filtered;
	}

	std::vector<std::string> FilterOutfitsByTags(RE::StaticFunctionTag*, std::vector<std::string> a_variants, std::vector<std::string> a_tags, bool a_all, bool a_invert)
	{
		std::vector<std::string> filtered;
		for (const auto& variantId : a_variants) {
			if (const auto variant = Outfits::GetVariant(variantId)) {
				if (variant->HasTags(a_tags, a_all) != a_invert) {
					filtered.push_back(variantId);
				}
			}
		}

		return filtered;
	}

	int GetOutfitSeverity(RE::StaticFunctionTag*, std::string a_id)
	{
		if (const auto variant = Outfits::GetVariant(a_id)) {
			const auto severity = variant->severity;
			return severity;
		}
		return 0;
	}

	std::string GetNextOutfit(RE::StaticFunctionTag*, std::string a_variant, int a_targetSeverity)
	{
		if (const auto& variant = Outfits::GetNextOutfit(a_variant, a_targetSeverity)) {
			return variant->id;
		}

		return "";
	}

	std::vector<RE::TESObjectARMO*> GetOutfitPieces(RE::StaticFunctionTag*, std::string a_id)
	{
		std::vector<RE::TESObjectARMO*> pieces;
		
		if (const auto variant = Outfits::GetVariant(a_id)) {
			pieces.reserve(variant->pieces.size());

			for (const auto& piece : variant->pieces) {
				pieces.push_back(piece.armo);
			}
		} else {
			logger::error("failed to find variant: {}", a_id);
		}

		return pieces;
	}

	int GetNumGroups(RE::StaticFunctionTag*, std::string a_context, std::string a_name)
	{
		return (int)Tattoos::GetGroups(a_context, a_name).size();
	}

	std::vector<std::string> GetTattooGroup(RE::StaticFunctionTag*, std::string a_context, std::string a_name, int a_index)
	{
		const auto& groups = Tattoos::GetGroups(a_context, a_name);
		std::vector<std::string> tattoos;

		if (a_index < groups.size()) {
			const auto& tats = groups[a_index]->tattoos;
			for (const auto& tat : tats) {
				tattoos.push_back(std::format("{}<>{}", tat.section, tat.name));
			}
		}

		return tattoos;
	}

	bool OutfitExists(RE::StaticFunctionTag*, std::string a_id)
	{
		return Outfits::GetVariant(a_id) != nullptr;
	}

	void KeepOutfits(RE::StaticFunctionTag*, std::string a_key, std::vector<std::string> a_ids)
	{
		Outfits::Keep(a_key, a_ids);
	}

	void ReleaseOutfits(RE::StaticFunctionTag*, std::string a_key)
	{
		Outfits::Release(a_key);
	}

	bool ValidateOutfits(RE::StaticFunctionTag*, std::vector<std::string> a_ids)
	{
		return Outfits::Validate(a_ids);
	}

	std::string GetEventName(RE::StaticFunctionTag*, std::string a_event)
	{
		if (const auto ev = Events::GetById(a_event)) {
			return ev->GetName();
		} else {
			logger::info("failed to find event {}", a_event);
		}

		return "";
	}

	std::string GetEventPack(RE::StaticFunctionTag*, std::string a_event)
	{
		if (const auto ev = Events::GetById(a_event)) {
			return ev->GetPackId();
		} else {
			logger::info("failed to find event {}", a_event);
		}

		return "";
	}

	std::string GetEventDesc(RE::StaticFunctionTag*, std::string a_event)
	{
		if (const auto ev = Events::GetById(a_event)) {
			return ev->GetDesc().empty() ? ev->GetName() : ev->GetDesc();
		} else {
			logger::info("failed to find event {}", a_event);
		}

		return "";
	}

	std::vector<int> GetEventWeights(RE::StaticFunctionTag*, std::vector<std::string> a_ids, int a_default)
	{
		const auto& evs = Events::GetByIds(a_ids);

		std::vector<int> weights;
		for (const auto& id : a_ids) {
			bool found = false;
			for (const auto& ev : evs) {
				if (ev->GetId() == id) {
					weights.push_back(ev->GetValue("weight", a_default));
					found = true;
					break;
				}
			}

			if (!found) {
				logger::info("no config found for {}", id);
				weights.push_back(a_default);
			}
		}

		return weights;
	}

	auto GetEventTags(RE::StaticFunctionTag*, std::string a_event)
	{
		if (auto ev = Events::GetById(a_event))
			return ev->GetTags();
		return std::vector<std::string>{};
	}

	auto GetEventSeverity(RE::StaticFunctionTag*, std::string a_event)
	{
		if (auto ev = Events::GetById(a_event))
			return ev->GetSeverity();
		return -1;
	}

	constexpr auto OFFER_SEVERITY = "offer-severity";

	int SetOfferSeverity(RE::StaticFunctionTag*, std::string a_event, int a_severity)
	{
		if (const auto ev = Events::GetById(a_event)) {
			const auto offer = a_severity > 0 ? ev->ClampOffer(a_severity) : 0;
			Events::SetValue(ev->GetId(), OFFER_SEVERITY, offer, false);
			return offer;
		}
		return -1;
	}

	int GetOfferSeverity(RE::StaticFunctionTag*, std::string a_event)
	{
		if (const auto ev = Events::GetById(a_event)) {
			const auto offer = Events::GetValue(ev->GetId(), OFFER_SEVERITY, 0, false);
			return offer > 0 ? offer : ev->GetSeverity();
		}
		return -1;
	}

	std::vector<std::string> FilterEventsByOffer(RE::StaticFunctionTag*, std::vector<std::string> a_events, int a_severity)
	{
		return Filter(Events::GetByIds(a_events), [a_severity](Event* a_event) {
			return a_event->CanOffer(a_severity);
		});
	}

	bool IsExclusive(RE::StaticFunctionTag*, std::string a_event)
	{
		if (const auto ev = Events::GetById(a_event)) {
			return ev->IsExclusive();
		} else {
			logger::info("failed to find event {}", a_event);
		}

		return false;
	}

	int GetEventStatus(RE::StaticFunctionTag*, std::string a_event)
	{
		if (const auto ev = Events::GetById(a_event)) {
			return ev->GetStatus();
		} else {
			logger::info("failed to find event {}", a_event);
		}

		return -1;
	}

	// the core status the event's status behaves as (see Statuses): a context's own statuses map to one
	int GetEventBaseStatus(RE::StaticFunctionTag*, std::string a_event)
	{
		if (const auto ev = Events::GetById(a_event)) {
			return ev->GetBaseStatus();
		} else {
			logger::info("failed to find event {}", a_event);
		}

		return -1;
	}

	bool SetEventStatus(RE::StaticFunctionTag*, std::string a_event, int a_status)
	{
		if (auto ev = Events::GetById(a_event)) {

			const auto status = (Event::Status)a_status;

			// prevent any state except disabled when reqs are not met
			if (!ev->ReqsMet() && a_status != Event::Status::Disabled) {
				return false;
			}

			if (!Events::GetValue(ev->GetId(), "enabled", true, true) && a_status != Event::Status::Disabled) {
				return false;
			}

			if (!Statuses::IsKnown(ev->GetContext(), a_status)) {
				logger::error("{}: status {} is neither a core status nor one {} declares", ev->GetId(), a_status, ev->GetContext());
				return false;
			}

			// an event that's over loses its offer. Only then: accepting one unselects it before it starts
			const auto previous = ev->GetBaseStatus();
			ev->SetStatus(status);
			if (a_status <= Event::Status::Enabled && (previous == Event::Status::Active || previous == Event::Status::Paused || previous == Event::Status::Held))
				SetOfferSeverity(nullptr, a_event, 0);
			return true;
		} else {
			logger::info("failed to find event {}", a_event);
		}
		return false;
	}

	void SetLock(RE::StaticFunctionTag*, bool a_enable)
	{
		Util::GetFormById<RE::TESGlobal>(0x81B)->value = (float)a_enable;
	}

	std::vector<std::string> FilterEventsByStatus(RE::StaticFunctionTag*, std::vector<std::string> a_events, int a_status)
	{
		const auto events { Events::GetByIds(a_events) };
		return Filter(events, [a_status](Event* a_event) {
			return a_event->GetRawStatus() == a_status;
		});
	}

	// by the core status each event's status behaves as, so asking for active also finds a context's active sub-states
	std::vector<std::string> FilterEventsByBaseStatus(RE::StaticFunctionTag*, std::vector<std::string> a_events, int a_status)
	{
		const auto events{ Events::GetByIds(a_events) };
		return Filter(events, [a_status](Event* a_event) {
			return a_event->GetBaseStatus() == a_status;
		});
	}

	std::vector<std::string> FilterEventsBySeverity(RE::StaticFunctionTag*, std::vector<std::string> a_events, int a_severity, bool a_greater, bool a_equal)
	{
		const auto events{ Events::GetByIds(a_events) };
		return Filter(events, [a_severity, a_greater, a_equal](Event* a_event) {
			const auto severity = a_event->GetSeverity();

			if (a_equal && severity == a_severity)
				return true;
			if (a_greater && severity > a_severity)
				return true;
			if (!a_greater && severity < a_severity)
				return true;

			return false;
		});
	}
	
	std::vector<std::string> FilterEventsByTags(RE::StaticFunctionTag*, std::vector<std::string> a_events, std::vector<std::string> a_tags, bool a_all, bool a_invert)
	{
		const auto events{ Events::GetByIds(a_events) };
		return Filter(events, [&a_tags, a_all, a_invert](Event* a_event) {
			return a_event->HasTags(a_tags, a_all) != a_invert;
		});
	}

	std::vector<std::string> FilterEventsByValid(RE::StaticFunctionTag*, std::vector<std::string> a_events, RE::Actor* a_target)
	{
		const auto& active = Events::Filter([](Event* a_event) {
			const auto status{ a_event->GetBaseStatus() };
			return status == Event::Status::Active || status == Event::Status::Reserved || status == Event::Status::Paused;
		});

		const auto player = RE::PlayerCharacter::GetSingleton();

		const auto events{ Events::GetByIds(a_events) };
		const auto filtered{
			Events::Filter(events, [&active, &player, &a_target](Event* a_event) {
				if (a_event->GetBaseStatus() == Event::Status::Disabled) {
					logger::info("{} invalid due to disabled", a_event->GetId());
					return false;
				}

				if (!a_event->ReqsMet()) {
					logger::info("{} invalid due to reqs not met", a_event->GetId());
					return false;
				}

				if (!a_event->ConditionsMet(player, a_target)) {
					logger::info("{} invalid due to conditions not met", a_event->GetId());
					return false;
				}

				if (!Events::GetValue(a_event->GetId(), "enabled", true, true)) {
					logger::info("{} invalid due to not enabled in persistent storage", a_event->GetId());
					return false;
				}

				bool compatible = true;

				for (auto rule : active) {
					if (rule->Conflicts(a_event) || rule->GetId() == a_event->GetId()) {
						logger::info("{} invalid due to conflict with {}", a_event->GetId(), rule->GetId());
						compatible = false;
						break;
					}
				}

				return compatible;
			})
		};

		return Events::GetIds(filtered);
	}

	std::vector<std::string> FilterEventsByCooldown(RE::StaticFunctionTag*, std::vector<std::string> a_events)
	{
		const auto events{ Events::GetByIds(a_events) };
		const auto filtered{
			Events::Filter(events, [](Event* a_event) {
				// in days, like the game time it compares with
				if (const auto cooldown = Events::GetValue(a_event->GetId(), "cooldown", 0.0f, true); cooldown > 0.0f) {
					const auto lastStopped = Events::GetValue(a_event->GetId(), "last-stopped", -100.f, false);

					logger::info("FilterEventsByCooldown - {} - cooldown = {} - lastStopped = {}", a_event->GetId(), cooldown, lastStopped);

					if (Util::GetGameTime() - lastStopped < cooldown) {
						return false;
					}
				}

				return true;
			})
		};

		return Events::GetIds(filtered);
	}

	// distance to the event's closest target, or -1 if it can't be reached or has none
	float GetEventDistance(RE::StaticFunctionTag*, std::string a_event, RE::TESObjectREFR* a_ref)
	{
		float closest = -1.f;

		if (!a_ref) {
			return closest;
		}

		for (const auto form : Events::GetValue(a_event, "targets", std::vector<RE::TESForm*>{}, false)) {
			if (const auto target = form ? form->As<RE::TESObjectREFR>() : nullptr) {
				const auto dist = Geography::GetDistance(a_ref, target);
				if (dist >= 0.f && (closest < 0.f || dist < closest)) {
					closest = dist;
				}
			}
		}

		return closest;
	}

	std::vector<std::string> FilterEventsByDistance(RE::StaticFunctionTag*, std::vector<std::string> a_events, RE::TESObjectREFR* a_ref, float a_maxDist)
	{
		return Filter(Events::GetByIds(a_events), [a_ref, a_maxDist](Event* a_event) {
			if (a_maxDist < 0.f) {
				return true;
			}

			const auto dist = GetEventDistance(nullptr, a_event->GetId(), a_ref);
			return dist >= 0.f && dist <= a_maxDist;
		});
	}

	inline std::vector<int> WeighEventsByActor(RE::StaticFunctionTag*, std::string a_context, RE::Actor* a_actor, std::vector<std::string> a_events, int a_weight, bool a_considerDislikes, bool a_stack)
	{
		const auto traits = Actors::GetTraits(a_context, a_actor);
		std::vector<int> weights;
		for (const auto& id : a_events) {
			int weight = 0;
			if (const auto ev = Events::GetById(id)) {
				for (const auto& trait : traits) {
					if (const auto pref = trait->Prefers(ev)) {
						if (pref > 0 || a_considerDislikes) {
							weight += a_weight * pref;
							if (!a_stack) {
								break;
							}
						}
					}
				}
			}

			weights.push_back(weight);
		}

		return weights;
	}
	// each event's own weight (its "weight", else a_default) times the actor's opinions of it (see Actors::GetEventMultiplier),
	// rounded. Only an event the actor would never pick comes out 0: anything else is at least 1
	inline std::vector<int> GetEventWeightsForActor(RE::StaticFunctionTag* a_tag, std::string a_context, RE::Actor* a_actor, std::vector<std::string> a_events, int a_default)
	{
		auto weights = GetEventWeights(a_tag, a_events, a_default);
		for (std::size_t i = 0; i < a_events.size(); i++) {
			const auto multiplier = Actors::GetEventMultiplier(a_context, a_actor, Events::GetById(a_events[i]));
			if (weights[i] <= 0 || multiplier <= 0.0f) {
				weights[i] = 0;
			} else {
				weights[i] = (std::max)(1, static_cast<int>(std::lround(weights[i] * multiplier)));
			}
		}

		return weights;
	}
	inline std::vector<std::string> GetTraits(RE::StaticFunctionTag*, std::string a_context, RE::Actor* a_actor)
	{
		return Actors::GetTraitIds(a_context, a_actor);
	}
	inline std::vector<RE::Actor*> GetActors(RE::StaticFunctionTag*, std::string a_context, std::string a_trait)
	{
		return Actors::GetActors(a_context, a_trait);
	}
	inline std::vector<RE::Actor*> GetActorsByBool(RE::StaticFunctionTag*, std::string a_context, std::string a_key, bool a_value)
	{
		return Actors::GetActorsByValue<bool>(a_context, a_key, a_value);
	}
	inline std::vector<RE::Actor*> GetActorsByString(RE::StaticFunctionTag*, std::string a_context, std::string a_key, std::string a_value)
	{
		return Actors::GetActorsByValue<std::string>(a_context, a_key, a_value);
	}
	inline std::string SaveActorConfig(RE::StaticFunctionTag*, std::string a_context, RE::Actor* a_actor)
	{
		return Actors::SaveConfig(a_context, a_actor);
	}
	inline std::string GetActorConfigFile(RE::StaticFunctionTag*, std::string a_context, RE::Actor* a_actor)
	{
		return Actors::GetConfigFile(a_context, a_actor);
	}
	inline std::vector<std::string> GetContextTraits(RE::StaticFunctionTag*, std::string a_context)
	{
		return Actors::GetContextTraitIds(a_context);
	}
	inline std::string GetTraitName(RE::StaticFunctionTag*, std::string a_context, std::string a_trait)
	{
		const auto trait = Actors::FindTrait(a_context, a_trait);
		return trait ? trait->GetName() : "";
	}
	inline std::string GetTraitDesc(RE::StaticFunctionTag*, std::string a_context, std::string a_trait)
	{
		const auto trait = Actors::FindTrait(a_context, a_trait);
		return trait ? trait->GetDesc() : "";
	}
	inline RE::TESFaction* GetTraitFaction(RE::StaticFunctionTag*, std::string a_context, std::string a_trait)
	{
		const auto trait = Actors::FindTrait(a_context, a_trait);
		return trait ? trait->GetFaction() : nullptr;
	}

	inline void SuppressCombat(RE::StaticFunctionTag*)
	{
		Combat::Suppress();
	}
	inline void RestoreCombat(RE::StaticFunctionTag*)
	{
		Combat::Restore();
	}

	RE::TESObjectREFR* GetClosestToPathBetween(RE::StaticFunctionTag*, 
		RE::TESObjectREFR* a_ref1, RE::TESObjectREFR* a_ref2, std::vector<RE::TESObjectREFR*> a_refs)
	{
		if (!a_ref1) {
			return nullptr;
		}
		if (!a_ref2) {
			return nullptr;
		}

		RE::NiPoint3 A = Util::GetRealPosition(a_ref1);
		RE::NiPoint3 B = Util::GetRealPosition(a_ref2);

		RE::NiPoint3 AB = B - A;
		float abLenSq = AB.SqrLength();

		if (abLenSq <= std::numeric_limits<float>::epsilon()) {
			return nullptr;
		}

		RE::TESObjectREFR* closestRef = nullptr;
		float bestDistSq = std::numeric_limits<float>::infinity();

		for (auto* ref : a_refs) {
			if (!ref) {
				continue;
			}

			RE::NiPoint3 P = Util::GetRealPosition(ref);
			RE::NiPoint3 AP = P - A;

			float t = AP.Dot(AB) / abLenSq;

			t = std::clamp(t, 0.0f, 1.0f);

			RE::NiPoint3 closestPoint = A + AB * t;

			float distSq = (P - closestPoint).SqrLength();

			if (distSq < bestDistSq) {
				bestDistSq = distSq;
				closestRef = ref;
			}
		}

		return closestRef;
	}


	namespace Steal
	{
		enum Mode : int
		{
			kRandom = 0,
			kWeighted = 1,
			kMostValuable = 2,
		};

		struct Candidate
		{
			RE::TESBoundObject* object;
			RE::ExtraDataList*  extra;
			std::int32_t        count;
			std::int32_t        value;
		};

		inline std::mt19937& Rng()
		{
			static std::mt19937 rng{ std::random_device{}() };
			return rng;
		}

		inline int RandomBetween(int a_min, int a_max)
		{
			if (a_max < a_min) {
				std::swap(a_min, a_max);
			}
			return std::uniform_int_distribution<int>{ a_min, a_max }(Rng());
		}

		inline std::int32_t ValueOf(RE::TESBoundObject* a_object, RE::ExtraDataList* a_extra)
		{
			RE::InventoryEntryData single{ a_object, 1 };
			single.AddExtraList(a_extra);
			return single.GetValue();
		}

		inline bool InRange(std::int32_t a_value, int a_minValue, int a_maxValue)
		{
			return a_value >= a_minValue && (a_maxValue < 0 || a_value <= a_maxValue);
		}

		struct Exclusions
		{
			std::unordered_set<const RE::TESForm*> forms;
			std::vector<const RE::BGSKeyword*>     keywords;

			void Collect(const RE::BGSListForm* a_list)
			{
				if (!a_list || !_seen.insert(a_list).second) {
					return;
				}
				a_list->ForEachForm([this](RE::TESForm* a_form) {
					if (const auto list = a_form->As<RE::BGSListForm>()) {
						Collect(list);
					} else if (const auto keyword = a_form->As<RE::BGSKeyword>()) {
						keywords.push_back(keyword);
					} else {
						forms.insert(a_form);
					}
					return RE::BSContainer::ForEachResult::kContinue;
				});
			}

			bool Excludes(const RE::TESBoundObject* a_object) const
			{
				if (forms.contains(a_object)) {
					return true;
				}
				if (const auto keywordForm = a_object->As<RE::BGSKeywordForm>()) {
					return std::ranges::any_of(keywords, [keywordForm](const RE::BGSKeyword* a_keyword) {
						return keywordForm->HasKeyword(a_keyword);
					});
				}
				return false;
			}

		private:
			std::unordered_set<const RE::BGSListForm*> _seen;
		};

		inline std::vector<Candidate> GetCandidates(RE::TESObjectREFR* a_victim, int a_minValue, int a_maxValue, RE::BGSListForm* a_exclude)
		{
			std::vector<Candidate> candidates;

			Exclusions exclusions;
			exclusions.Collect(a_exclude);

			for (const auto& [object, data] : a_victim->GetInventory()) {
				const auto& [count, entry] = data;
				if (!object || count <= 0 || object->IsGold() || object->IsKey() || !object->GetPlayable() ||
					exclusions.Excludes(object)) {
					continue;
				}

				std::int32_t copiesWithExtra = 0;

				if (entry && entry->extraLists) {
					for (auto* xList : *entry->extraLists) {
						if (!xList) {
							continue;
						}

						const auto copies = xList->GetCount();
						copiesWithExtra += copies;

						if (copies <= 0 || xList->HasQuestObjectAlias() ||
							xList->HasType<RE::ExtraWorn>() || xList->HasType<RE::ExtraWornLeft>() ||
							xList->HasType<RE::ExtraHotkey>()) {
							continue;
						}

						if (const auto value = ValueOf(object, xList); InRange(value, a_minValue, a_maxValue)) {
							candidates.push_back({ object, xList, copies, value });
						}
					}
				}

				if (const auto plain = count - copiesWithExtra; plain > 0) {
					if (const auto value = ValueOf(object, nullptr); InRange(value, a_minValue, a_maxValue)) {
						candidates.push_back({ object, nullptr, plain, value });
					}
				}
			}

			return candidates;
		}

		inline std::vector<Candidate> Pick(std::vector<Candidate> a_candidates, std::size_t a_num, int a_mode)
		{
			a_num = (std::min)(a_num, a_candidates.size());

			switch (a_mode) {
			case kMostValuable:
				std::ranges::stable_sort(a_candidates, std::ranges::greater{}, &Candidate::value);
				a_candidates.resize(a_num);
				return a_candidates;
			case kWeighted:
				{
					std::vector<Candidate> picked;
					std::vector<double>    weights;
					for (const auto& candidate : a_candidates) {
						weights.push_back(candidate.value + 1.0);
					}
					while (picked.size() < a_num) {
						const auto i = std::discrete_distribution<std::size_t>{ weights.begin(), weights.end() }(Rng());
						picked.push_back(a_candidates[i]);
						weights[i] = 0.0;
					}
					return picked;
				}
			default:
				std::ranges::shuffle(a_candidates, Rng());
				a_candidates.resize(a_num);
				return a_candidates;
			}
		}
	}

	inline std::vector<RE::TESForm*> StealItems(RE::StaticFunctionTag*, RE::Actor* a_thief, RE::TESObjectREFR* a_victim,
		int a_minValue, int a_maxValue, int a_minItems, int a_maxItems, int a_maxStack, int a_mode, RE::BGSListForm* a_exclude)
	{
		std::vector<RE::TESForm*> stolen;
		if (!a_thief || !a_victim || a_thief == a_victim) {
			return stolen;
		}

		const auto candidates = Steal::GetCandidates(a_victim, a_minValue, a_maxValue, a_exclude);
		const auto num = Steal::RandomBetween((std::max)(0, a_minItems), (std::max)(0, a_maxItems));

		for (const auto& [object, extra, count, value] : Steal::Pick(candidates, static_cast<std::size_t>(num), a_mode)) {
			const auto take = Steal::RandomBetween(1, (std::min)(count, (std::max)(1, a_maxStack)));
			// Grab the display name before removal, since the extra data list moves with the item.
			const std::string displayName = extra ? extra->GetDisplayName(object) : object->GetName();
			a_victim->RemoveItem(object, take, RE::ITEM_REMOVE_REASON::kRemove, extra, a_thief);
			stolen.push_back(object);

			// Mirror Papyrus RemoveItem(abSilent = false): "<item> removed" HUD message + sound.
			if (a_victim->IsPlayerRef()) {
				RE::SendHUDMessage::ShowInventoryChangeMessage(object, take, false, true, displayName.c_str());
			}

			logger::info("StealItems: {} took {}x {} ({} each) from {}", a_thief->GetName(), take, object->GetName(), value, a_victim->GetName());
		}

		return stolen;
	}


	CONFIGFUNCS(CONTEXTCONFIG)
	CONFIGFUNCS(EVENTCONFIG)
	CONFIGFUNCS(ACTORCONFIG)

	inline bool RegisterFuncs(VM* a_vm)
	{	
		// contexts
		REGISTERFUNC(GetContextEvents)
		REGISTERFUNC(GetContextTags)
		REGISTERFUNC(GetPacks)

		// packs
		REGISTERFUNC(GetPackQuest)
		REGISTERFUNC(GetPackEvents)
		REGISTERFUNC(GetPackName)

		// events
		REGISTERFUNC(GetEventName)
		REGISTERFUNC(GetEventPack)
		REGISTERFUNC(GetEventDesc)
		REGISTERFUNC(GetEventTags)
		REGISTERFUNC(GetEventSeverity)
		REGISTERFUNC(SetOfferSeverity)
		REGISTERFUNC(GetOfferSeverity)
		REGISTERFUNC(FilterEventsByOffer)
		REGISTERFUNC(GetEventStatus)
		REGISTERFUNC(GetEventBaseStatus)
		REGISTERFUNC(SetEventStatus)
		REGISTERFUNC(IsExclusive)
		REGISTERFUNC(SetLock)
		REGISTERFUNC(FilterEventsByStatus)
		REGISTERFUNC(FilterEventsByBaseStatus)
		REGISTERFUNC(FilterEventsBySeverity)
		REGISTERFUNC(FilterEventsByTags)
		REGISTERFUNC(FilterEventsByValid)
		REGISTERFUNC(FilterEventsByCooldown)
		REGISTERFUNC(GetEventDistance)
		REGISTERFUNC(FilterEventsByDistance)
		REGISTERFUNC(WeighEventsByActor)
		REGISTERFUNC(GetEventWeights)
		REGISTERFUNC(GetEventWeightsForActor)

		// willpower 
		REGISTERFUNC(GetWillpower)
		REGISTERFUNC(GetResistance)
		REGISTERFUNC(ModResistance)
		REGISTERFUNC(IsWillpowerLow)
		REGISTERFUNC(IsWillpowerHigh)

		// util
		REGISTERFUNC(GetWeightedIndex)
		REGISTERFUNC(SumArrays)
		REGISTERFUNC(FilterByPrefix)
		REGISTERFUNC(RemovePrefix)
		REGISTERFUNC(GetClosestToPathBetween)
		REGISTERFUNC(StealItems)

		// devices
		REGISTERFUNC(GetDevicesByKeyword)
		REGISTERFUNC(GetDeviceForActor)
		REGISTERFUNC(GetDevicesForActor)
		REGISTERFUNC(GetDevicePreference)
		REGISTERFUNC(SetDevicePreference)
		REGISTERFUNC(GetDevicePreferenceEntries)
		REGISTERFUNC(GetDeviceTags)
		REGISTERFUNC(TagDevice)
		REGISTERFUNC(GetWornDevices)
		REGISTERFUNC(DescribeDevice)

		// outfits
		REGISTERFUNC(GetOutfits)
		REGISTERFUNC(AddVariant)
		REGISTERFUNC(GetOutfitPieces)
		REGISTERFUNC(GetOutfitSeverity)
		REGISTERFUNC(GetOutfitTags)
		REGISTERFUNC(GetNextOutfit)
		REGISTERFUNC(ValidateOutfits)
		REGISTERFUNC(OutfitExists)
		REGISTERFUNC(KeepOutfits)
		REGISTERFUNC(ReleaseOutfits)
		REGISTERFUNC(FilterOutfitsBySeverity)
		REGISTERFUNC(FilterOutfitsByTags)

		// tattoos
		REGISTERFUNC(GetNumGroups)
		REGISTERFUNC(GetTattooGroup)

		// actors
		// the reads a menu makes for every actor it lists don't wait for a frame each; what they look at is only read here (see
		// Actors::GetValue)
		REGISTERFUNCND(GetTraits)
		REGISTERFUNC(GetActors)
		REGISTERFUNC(GetActorsByBool)
		REGISTERFUNC(GetActorsByString)
		REGISTERFUNC(GetContextTraits)
		REGISTERFUNCND(GetTraitName)
		REGISTERFUNCND(GetTraitDesc)
		REGISTERFUNC(SaveActorConfig)
		REGISTERFUNC(GetActorConfigFile)
REGISTERFUNC(GetTraitFaction)

		// combat
		REGISTERFUNC(SuppressCombat)
		REGISTERFUNC(RestoreCombat)

		// configs
		REGISTERCONFIG(REGISTERCONTEXT)
		REGISTERCONFIG(REGISTEREVENT)
		REGISTERCONFIG(REGISTERACTOR)

		return true;
	}
}