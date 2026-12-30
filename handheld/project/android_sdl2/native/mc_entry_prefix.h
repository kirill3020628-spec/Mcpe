#ifndef MC_ENTRY_PREFIX_H__
#define MC_ENTRY_PREFIX_H__

// Force-included into src/main.cpp only (see CMakeLists.txt).

#include <SDL.h>
#include "NinecraftApp.h"
#include "AppPlatform_sdl.h"

// The headers above are already in with ANDROID defined, so class layouts match
// the rest of the library. From here on main.cpp must see an SDL2 build, not the
// 2013 NativeActivity one.
#undef ANDROID

// SDL.h renamed main to SDL_main; android_entry.cpp owns that symbol.
#undef main
#define main mc_game_main

#endif
