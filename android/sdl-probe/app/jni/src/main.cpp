/* This file is part of the Spring engine (GPL v2 or later), see LICENSE.html */

#include <SDL.h>

#include <algorithm>
#include <cstring>
#include <string>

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

GLuint CompileShader(GLenum type, const char* source, const char* label)
{
	const GLuint shader = glCreateShader(type);
	if (shader == 0) {
		SDL_Log("SDL_PROBE SHADER_CREATE=%s failed GL_ERROR=0x%x", label, glGetError());
		return 0;
	}
	glShaderSource(shader, 1, &source, nullptr);
	glCompileShader(shader);

	GLint compiled = GL_FALSE;
	glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
	if (compiled == GL_TRUE) {
		SDL_Log("SDL_PROBE SHADER_COMPILE=%s success", label);
		return shader;
	}

	GLint logLength = 0;
	glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLength);
	std::string infoLog(std::max(logLength, 1), '\0');
	glGetShaderInfoLog(shader, logLength, nullptr, infoLog.data());
	SDL_Log("SDL_PROBE SHADER_COMPILE=%s failed: %s", label, infoLog.c_str());
	glDeleteShader(shader);
	return 0;
}

bool LinkShaderProbe(const char* vertexSource, const char* fragmentSource, const char* label)
{
	const GLuint vertexShader = CompileShader(GL_VERTEX_SHADER, vertexSource, label);
	const GLuint fragmentShader = CompileShader(GL_FRAGMENT_SHADER, fragmentSource, label);
	if (vertexShader == 0 || fragmentShader == 0) {
		if (vertexShader != 0)
			glDeleteShader(vertexShader);
		if (fragmentShader != 0)
			glDeleteShader(fragmentShader);
		return false;
	}

	const GLuint program = glCreateProgram();
	if (program == 0) {
		SDL_Log("SDL_PROBE PROGRAM_CREATE=%s failed GL_ERROR=0x%x", label, glGetError());
		glDeleteShader(vertexShader);
		glDeleteShader(fragmentShader);
		return false;
	}
	glAttachShader(program, vertexShader);
	glAttachShader(program, fragmentShader);
	glLinkProgram(program);

	GLint linked = GL_FALSE;
	glGetProgramiv(program, GL_LINK_STATUS, &linked);
	if (linked == GL_TRUE) {
		SDL_Log("SDL_PROBE SHADER_LINK=%s success", label);
	} else {
		GLint logLength = 0;
		glGetProgramiv(program, GL_INFO_LOG_LENGTH, &logLength);
		std::string infoLog(std::max(logLength, 1), '\0');
		glGetProgramInfoLog(program, logLength, nullptr, infoLog.data());
		SDL_Log("SDL_PROBE SHADER_LINK=%s failed: %s", label, infoLog.c_str());
	}

	glDeleteProgram(program);
	glDeleteShader(vertexShader);
	glDeleteShader(fragmentShader);
	return linked == GL_TRUE;
}

void ProbeEngineShaderFeatures()
{
	constexpr const char* desktopVertex = R"(
#version 430 core
layout (location = 0) in vec3 pos;
layout (location = 6) in uvec4 instData;
layout(std140, binding = 0) readonly buffer MatrixBuffer { mat4 mat[]; };
out Data { float vFloat; };
void main() { vFloat = float(instData.y); gl_Position = mat[instData.x] * vec4(pos, 1.0); }
)";
	constexpr const char* desktopFragment = R"(
#version 430 core
in Data { float vFloat; };
out vec4 fragColor;
void main() { fragColor = vec4(1.0, 1.0, 1.0, vFloat); }
)";
	constexpr const char* esVertex = R"(
#version 320 es
precision highp float;
precision highp int;
layout (location = 0) in vec3 pos;
layout (location = 6) in uvec4 instData;
layout(std140, binding = 0) readonly buffer MatrixBuffer { mat4 mat[]; };
out Data { float vFloat; };
void main() { vFloat = float(instData.y); gl_Position = mat[instData.x] * vec4(pos, 1.0); }
)";
	constexpr const char* esFragment = R"(
#version 320 es
precision highp float;
in Data { float vFloat; };
out vec4 fragColor;
void main() { fragColor = vec4(1.0, 1.0, 1.0, vFloat); }
)";

	const bool desktopShader = LinkShaderProbe(desktopVertex, desktopFragment, "desktop_430");
	const bool esShader = LinkShaderProbe(esVertex, esFragment, "gles_320_storage_buffer");
	SDL_Log("SDL_PROBE ENGINE_SHADER_FEATURES desktop_430=%d gles_320_storage_buffer=%d",
		desktopShader, esShader);

	GLint extensionCount = 0;
	glGetIntegerv(GL_NUM_EXTENSIONS, &extensionCount);
	bool multiDrawIndirect = false;
	for (GLint i = 0; i < extensionCount; ++i) {
		const auto* extension = reinterpret_cast<const char*>(glGetStringi(GL_EXTENSIONS, static_cast<GLuint>(i)));
		if (extension != nullptr && (std::strcmp(extension, "GL_EXT_multi_draw_indirect") == 0 || std::strcmp(extension, "GL_ARB_multi_draw_indirect") == 0))
			multiDrawIndirect = true;
	}
	SDL_Log("SDL_PROBE MULTI_DRAW_INDIRECT_EXTENSION=%d", multiDrawIndirect);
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
	ProbeEngineShaderFeatures();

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
