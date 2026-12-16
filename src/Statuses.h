#pragma once

#include "Event.h"

namespace Adversity
{
	// A context's own event statuses, declared in Contexts/<context>/Config/statuses.yaml:
	//
	//   - global: DFR_Status_Allow   # a global in the context's plugin; its value is the status
	//     as: active                 # the core status it behaves as
	//
	// Values 0-15 are reserved for Adversity's core statuses (Event::Status). Everything that asks whether an
	// event is active, paused, selectable... goes by the base status, so a context can have sub-states of its own
	// without the framework mistaking them for something else.
	class Statuses
	{
	public:
		static constexpr int kMaxCore = 15;

		static void Load(const std::string& a_context);

		// the core status a_value behaves as in a_context. False if it's neither core nor declared there
		static bool GetBase(const std::string& a_context, int a_value, Event::Status& a_base);

		// a core status, or one a_context declares
		static bool IsKnown(const std::string& a_context, int a_value);

	private:
		struct Custom
		{
			RE::TESGlobal* global;
			Event::Status base;
		};

		static inline std::shared_mutex _mutex;
		static inline std::unordered_map<std::string, std::vector<Custom>> _custom;
	};
}
