/* This file is part of the Spring engine (GPL v2 or later), see LICENSE.html */

#include <SDL.h>

#include <GLES3/gl3.h>

namespace {

void LogString(const char* name, GLenum value)
{
	const auto* text = glGetString(value);
	SDL_Log("SDL_PROBE %s=%s", name, text != nullptr ? reinterpret_cast<const char*>(text) : "<null>");
}

void LogExtensions()
{
	GLint count = 0;
	glGetIntegerv(GL_NUM_EXTENSIONS, &count);
	SDL_Log("SDL_PROBE GL_EXTENSION_COUNT=%d", count);

	for (GLint i = 0; i < count; ++i) {
		const auto* extension = glGetStringi(GL_EXTENSIONS, static_cast<GLuint>(i));
		if (extension != nullptr)
			SDL_Log("SDL_PROBE GL_EXTENSION=%s", reinterpret_cast<const char*>(extension));
	}
}

} // namespace

int main(int, char**)
{
	SDL_Log("SDL_PROBE SDL_VERSION=%u.%u.%u", SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_PATCHLEVEL);

	if (SDL_Init(SDL_INIT_VIDEO) != 0) {
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_PROBE SDL_INIT_FAILED=%s", SDL_GetError());
		return 1;
	}

	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
	SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
	SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

	SDL_Window* window = SDL_CreateWindow(
		"Recoil SDL/EGL Probe",
		SDL_WINDOWPOS_CENTERED,
		SDL_WINDOWPOS_CENTERED,
		960,
		540,
		SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN | SDL_WINDOW_ALLOW_HIGHDPI
	);
	if (window == nullptr) {
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_PROBE WINDOW_FAILED=%s", SDL_GetError());
		SDL_Quit();
		return 2;
	}

	SDL_GLContext context = SDL_GL_CreateContext(window);
	if (context == nullptr) {
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_PROBE CONTEXT_FAILED=%s", SDL_GetError());
		SDL_DestroyWindow(window);
		SDL_Quit();
		return 3;
	}

	if (SDL_GL_MakeCurrent(window, context) != 0) {
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_PROBE MAKE_CURRENT_FAILED=%s", SDL_GetError());
		SDL_GL_DeleteContext(context);
		SDL_DestroyWindow(window);
		SDL_Quit();
		return 4;
	}

	int drawableWidth = 0;
	int drawableHeight = 0;
	SDL_GL_GetDrawableSize(window, &drawableWidth, &drawableHeight);
	SDL_Log("SDL_PROBE CONTEXT_CREATED drawable=%dx%d", drawableWidth, drawableHeight);
	LogString("GL_VENDOR", GL_VENDOR);
	LogString("GL_RENDERER", GL_RENDERER);
	LogString("GL_VERSION", GL_VERSION);
	LogString("GL_SHADING_LANGUAGE_VERSION", GL_SHADING_LANGUAGE_VERSION);
	LogExtensions();

	bool running = true;
	bool isBackgrounded = false;
	bool contextUsable = true;
	SDL_Event event;
	while (running) {
		while (SDL_PollEvent(&event)) {
			switch (event.type) {
				case SDL_QUIT:
					running = false;
					break;
				case SDL_APP_TERMINATING:
					SDL_Log("SDL_PROBE LIFECYCLE=terminating");
					running = false;
					break;
				case SDL_APP_WILLENTERBACKGROUND:
					isBackgrounded = true;
					SDL_Log("SDL_PROBE LIFECYCLE=will_background");
					break;
				case SDL_APP_DIDENTERBACKGROUND:
					SDL_Log("SDL_PROBE LIFECYCLE=did_background");
					break;
				case SDL_APP_WILLENTERFOREGROUND:
					SDL_Log("SDL_PROBE LIFECYCLE=will_foreground");
					break;
				case SDL_APP_DIDENTERFOREGROUND:
					isBackgrounded = false;
					if (SDL_GL_MakeCurrent(window, context) == 0) {
						const auto* resumedVersion = glGetString(GL_VERSION);
						contextUsable = resumedVersion != nullptr;
						SDL_Log("SDL_PROBE LIFECYCLE=did_foreground context_usable=%d GL_VERSION=%s",
							contextUsable, resumedVersion != nullptr ? reinterpret_cast<const char*>(resumedVersion) : "<null>");
					} else {
						contextUsable = false;
						SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_PROBE LIFECYCLE=did_foreground MAKE_CURRENT_FAILED=%s", SDL_GetError());
					}
					break;
				case SDL_WINDOWEVENT:
					if (event.window.event == SDL_WINDOWEVENT_FOCUS_GAINED)
						SDL_Log("SDL_PROBE LIFECYCLE=focus_gained");
					else if (event.window.event == SDL_WINDOWEVENT_FOCUS_LOST)
						SDL_Log("SDL_PROBE LIFECYCLE=focus_lost");
					else if (event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED || event.window.event == SDL_WINDOWEVENT_RESIZED)
						SDL_Log("SDL_PROBE LIFECYCLE=window_resized size=%dx%d", event.window.data1, event.window.data2);
					else if (event.window.event == SDL_WINDOWEVENT_EXPOSED)
						SDL_Log("SDL_PROBE LIFECYCLE=window_exposed");
					break;
				default:
					break;
			}
		}

		if (isBackgrounded || !contextUsable) {
			SDL_Delay(100);
			continue;
		}

		SDL_GL_GetDrawableSize(window, &drawableWidth, &drawableHeight);
		glViewport(0, 0, drawableWidth, drawableHeight);
		glClearColor(0.06f, 0.10f, 0.18f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);
		SDL_GL_SwapWindow(window);
		SDL_Delay(16);
	}

	SDL_Log("SDL_PROBE EXIT=clean");
	SDL_GL_DeleteContext(context);
	SDL_DestroyWindow(window);
	SDL_Quit();
	return 0;
}
