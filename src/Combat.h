#pragma once

#include <MinHook.h>

namespace Adversity::Combat
{
	inline std::atomic_bool suppressed{ false };

	struct StartCombat
	{
		static bool thunk(RE::Actor* a_this, RE::Actor* a_target, RE::CombatGroup* a_group)
		{
			return !suppressed && func(a_this, a_target, a_group);
		}
		static inline decltype(&thunk) func;
	};

	inline void Install()
	{
		const REL::Relocation<std::uintptr_t> target{ REL::VariantID(37608, 38561, 0x62E020) };
		const auto src = reinterpret_cast<void*>(target.address());

		auto status = MH_Initialize();
		if (status == MH_OK) {
			status = MH_CreateHook(src, &StartCombat::thunk, reinterpret_cast<void**>(&StartCombat::func));
		}
		if (status == MH_OK) {
			status = MH_EnableHook(src);
		}

		if (status == MH_OK) {
			logger::info("Installed StartCombat hook");
		} else {
			logger::error("Unable to hook StartCombat, combat can't be suppressed: {}", MH_StatusToString(status));
		}
	}

	inline void Suppress()
	{
		suppressed = true;

		// thread safety since we aren't guaranteed to be in the main thread
		SKSE::GetTaskInterface()->AddTask([] {
			RE::ProcessLists::GetSingleton()->ForEachHighActor([](RE::Actor* a_actor) {
				if (a_actor->IsInCombat()) {
					a_actor->StopCombat();
				}
				return RE::BSContainer::ForEachResult::kContinue;
			});
		});
	}

	inline void Restore()
	{
		suppressed = false;
	}
}
