#include <SDL.h>
#include <android/log.h>
#include <cstdlib>
#include <unistd.h>

// main() from src/main.cpp (main_sdl.h), renamed by mc_entry_prefix.h. Weak, so
// that either signature links.
int mc_game_main(int, char**) __attribute__((weak));
int mc_game_main() __attribute__((weak));

// The web build fills this from the page. Ignored if main_sdl.h has no such global.
extern bool g_touchscreen __attribute__((weak));

// Android's Back button -> the Escape key the game already understands.
static int SDLCALL backAsEscape(void*, SDL_Event* e)
{
	if ((e->type == SDL_KEYDOWN || e->type == SDL_KEYUP)
			&& e->key.keysym.sym == SDLK_AC_BACK) {
		e->key.keysym.sym = SDLK_ESCAPE;
		e->key.keysym.scancode = SDL_SCANCODE_ESCAPE;
	}
	return 1;
}

static int fail(const char* what)
{
	__android_log_print(ANDROID_LOG_ERROR, "MCPE", "%s: %s", what, SDL_GetError());
	return 1;
}

// SDL.h turns this into SDL_main, which SDLActivity calls.
int main(int argc, char* argv[])
{
	// Assets ("data/...") and saves are resolved relative to this directory.
	const char* dir = SDL_AndroidGetExternalStoragePath();
	if (!dir)
		dir = SDL_AndroidGetInternalStoragePath();
	if (!dir || chdir(dir) != 0)
		return fail("Cannot enter the storage directory");
	setenv("HOME", dir, 1);

	SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
	SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");

	// Video has to be up before the attributes are set: the game's own
	// SDL_Init(SDL_INIT_VIDEO) then only bumps a refcount and keeps them.
	if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0)
		return fail("SDL video init failed");
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 1);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
	// SDL's default asks for 3-3-2, which can land on a banded 16-bit surface.
	SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
	SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
	SDL_SetEventFilter(backAsEscape, NULL);

	if (&g_touchscreen)
		g_touchscreen = true;

	int (*withArgs)(int, char**) = &mc_game_main;
	int (*noArgs)() = &mc_game_main;
	if (withArgs)
		return withArgs(argc, argv);
	if (noArgs)
		return noArgs();
	return fail("Game entry point is missing");
}
