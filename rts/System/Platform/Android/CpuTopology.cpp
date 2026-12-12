/* This file is part of the Spring engine (GPL v2 or later), see LICENSE.html */

#include "System/Platform/CpuTopology.h"

namespace cpu_topology {

ThreadPinPolicy GetThreadPinPolicy()
{
	// Android's scheduler manages heterogeneous-core placement (EAS). Do not
	// infer performance cores from desktop Linux sysfs and override that policy.
	return THREAD_PIN_POLICY_NONE;
}

ProcessorMasks GetProcessorMasks()
{
	// No synthetic mask: Android's app cpuset and online CPU set can differ
	// from the system-wide configured CPU count.
	return {};
}

ProcessorCaches GetProcessorCache()
{
	// Core/cache topology is intentionally unspecified on Android. The engine
	// can use its general scheduling path without hard affinity assumptions.
	return {};
}

} // namespace cpu_topology
