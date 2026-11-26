#include "Video.h"

namespace Sdlx
{

int Video::getNumDrivers() noexcept { return SDL_GetNumVideoDrivers(); }

char const *Video::getDriverName(int index) noexcept { return SDL_GetVideoDriver(index); }

char const *Video::getCurrentDriver() noexcept { return SDL_GetCurrentVideoDriver(); }

SDL_SystemTheme Video::getSystemTheme() noexcept { return SDL_GetSystemTheme(); }

bool Video::isScreenSaverEnabled() noexcept { return SDL_ScreenSaverEnabled(); }

bool Video::enableScreenSaver() noexcept { return SDL_EnableScreenSaver(); }

bool Video::disableScreenSaver() noexcept { return SDL_DisableScreenSaver(); }

} // namespace Sdlx
