#pragma once

namespace Adversity
{
	// the levels of an opinion, shared by events (Opinions) and devices (DeviceOpinions). A level multiplies a weight
	struct OpinionLevel
	{
		const char* key;
		float multiplier;
	};

	// checked in this order, so where something is in two levels the first wins
	inline constexpr std::array<OpinionLevel, 5> OpinionLevels{ { { "never", 0.0f }, { "hate", 0.1f }, { "love", 4.0f }, { "dislike", 0.5f }, { "like", 2.0f } } };
}
