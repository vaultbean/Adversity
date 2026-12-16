#pragma once

#include "Util.h"

// Adapted from Scrab's Papyrus Extender (Apache 2.0): https://github.com/Scrabx3/ScrabsPapyrusExtender
namespace Adversity::Geography
{
	struct Exit
	{
		const RE::TESObjectREFR* door;  // on the far side
		float dist;                     // travelled to get there
	};
	using Exits = std::unordered_map<RE::TESObjectCELL*, Exit>;

	inline RE::TESObjectCELL* GetCell(const RE::TESObjectREFR* a_ref)
	{
		const auto cell = a_ref->GetParentCell();
		return cell ? cell : a_ref->GetSaveParentCell();  // unloaded refs only have the latter
	}

	inline RE::TESObjectREFRPtr GetLinkedDoor(const RE::TESObjectREFR* a_ref)
	{
		const auto teleport = a_ref->extraList.GetByType<RE::ExtraTeleport>();
		const auto data = teleport ? teleport->teleportData : nullptr;
		return data ? data->linkedDoor.get() : nullptr;
	}

	// every cell reachable without crossing the outdoors, including the exteriors the doors lead to
	inline Exits GetExits(const RE::TESObjectREFR* a_ref)
	{
		const auto start = GetCell(a_ref);
		Exits found{ { start, { a_ref, 0.f } } };
		std::queue<RE::TESObjectCELL*> queue;
		queue.push(start);

		while (!queue.empty()) {
			const auto cell = queue.front();
			queue.pop();

			if (!cell->IsInteriorCell()) {
				continue;
			}

			const Exit entry = found.at(cell);
			Exits adjacent;

			cell->ForEachReference([&](RE::TESObjectREFR* a_door) {
				const auto linked = GetLinkedDoor(a_door);
				const auto next = linked ? GetCell(linked.get()) : nullptr;

				if (next && !found.contains(next)) {
					const auto dist = entry.dist + entry.door->GetPosition().GetDistance(a_door->GetPosition());
					const auto it = adjacent.find(next);
					if (it == adjacent.end() || dist < it->second.dist) {
						adjacent[next] = { linked.get(), dist };
					}
				}

				return RE::BSContainer::ForEachResult::kContinue;
			});

			for (const auto& [next, exit] : adjacent) {
				found.emplace(next, exit);
				queue.push(next);
			}
		}

		return found;
	}

	inline const RE::TESWorldSpace* GetRootWorldspace(const RE::TESObjectREFR* a_ref)
	{
		const RE::TESWorldSpace* world = a_ref->GetWorldspace();
		while (world && world->parentWorld) {
			world = world->parentWorld;
		}
		return world;
	}

	// -1 if there's no way to compare them, like Skyrim and Solstheim
	inline float GetDistance(const RE::TESObjectREFR* a_ref1, const RE::TESObjectREFR* a_ref2)
	{
		const auto cell1 = GetCell(a_ref1);
		const auto cell2 = GetCell(a_ref2);

		if (!cell1 || !cell2) {
			return -1.f;
		}

		if (cell1 == cell2) {
			return a_ref1->GetPosition().GetDistance(a_ref2->GetPosition());
		}

		const auto exits1 = GetExits(a_ref1);

		// connected interiors
		if (cell2->IsInteriorCell()) {
			if (const auto it = exits1.find(cell2); it != exits1.end()) {
				return it->second.dist + it->second.door->GetPosition().GetDistance(a_ref2->GetPosition());
			}
		}

		const auto exits2 = GetExits(a_ref2);
		float closest = -1.f;

		for (const auto& [from, exit1] : exits1) {
			if (from->IsInteriorCell()) {
				continue;
			}

			for (const auto& [to, exit2] : exits2) {
				if (to->IsInteriorCell()) {
					continue;
				}

				const auto world = GetRootWorldspace(exit1.door);
				if (!world || world != GetRootWorldspace(exit2.door)) {
					continue;
				}

				const auto outside = Util::GetRealPosition(exit1.door).GetDistance(Util::GetRealPosition(exit2.door));
				const auto dist = exit1.dist + outside + exit2.dist;
				if (closest < 0.f || dist < closest) {
					closest = dist;
				}
			}
		}

		return closest;
	}
}
