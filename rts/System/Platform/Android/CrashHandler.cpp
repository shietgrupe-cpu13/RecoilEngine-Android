/* This file is part of the Spring engine (GPL v2 or later), see LICENSE.html */

#include "System/Platform/CrashHandler.h"

#include "System/Log/ILog.h"

namespace CrashHandler {
	void Install() {}
	void Remove() {}
	void Stacktrace(Threading::NativeThreadHandle, const std::string& threadName, const int logLevel)
	{
		LOG_L(logLevel, "Stack trace collection is not implemented on Android (thread: %s)", threadName.c_str());
	}
	void PrepareStacktrace(const int) {}
	void CleanupStacktrace(const int) {}
	void SuspendedStacktrace(Threading::ThreadControls*, const char* threadName)
	{
		LOG_L(LOG_LEVEL_WARNING, "Stack trace collection is not implemented on Android (thread: %s)", threadName);
	}
	void OutputStacktrace() {}
}
