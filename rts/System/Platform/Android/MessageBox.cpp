/* This file is part of the Spring engine (GPL v2 or later), see LICENSE.html */

#include "System/Platform/MessageBox.h"

#include "System/Log/ILog.h"

namespace Platform {

void MsgBox(const char* message, const char* caption, unsigned int)
{
	LOG_L(L_WARNING, "%s: %s", caption, message);
}

} // namespace Platform
