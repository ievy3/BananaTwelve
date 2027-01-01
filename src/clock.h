#pragma once
#include <cstdint>
#include <ctime>

namespace app
{
	// Milliseconds since the handheld was switched on, with the time it slept counted (CLOCK_MONOTONIC stops then): what was on
	// its way before a sleep is over after it.
	inline int64_t bootMs()
	{
		timespec t;
		clock_gettime(CLOCK_BOOTTIME, &t);
		return t.tv_sec * 1000LL + t.tv_nsec / 1000000;
	}
}
