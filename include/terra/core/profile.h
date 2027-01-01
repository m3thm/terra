#pragma once
#if defined(TERRA_ENABLE_PROFILING) && TERRA_ENABLE_PROFILING
#include <tracy/Tracy.hpp>
#define TERRA_ZONE(name) ZoneScopedN(name)
#define TERRA_ZONE_N(id, name) ZoneNamedN(id, name, true)
#else
#define TERRA_ZONE(name) ((void)0)
#define TERRA_ZONE_N(id, name) ((void)0)
#endif
