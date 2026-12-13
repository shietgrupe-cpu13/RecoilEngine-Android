/* This file is part of the Spring engine (GPL v2 or later), see LICENSE.html */

#include "System/Platform/WindowManagerHelper.h"

#include <SDL_video.h>

namespace WindowManagerHelper {

void BlockCompositing(SDL_Window*)
{
}

int GetWindowState(SDL_Window* window)
{
	return (window == nullptr) ? 0 : SDL_GetWindowFlags(window);
}

void SetWindowResizable(SDL_Window*, bool)
{
}

void LowerWindow(SDL_Window*)
{
}

void SetNoInitialFocus(SDL_Window*)
{
}

void DisableWindowGhosting()
{
}

} // namespace WindowManagerHelper
