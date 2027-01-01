#include "platform.hpp"
#include <cstdlib>
namespace plat {
const char* name() { return "PC (test)"; } const char* modPlatform() { return "wiiu"; }
std::string dataDir() { const char* d = getenv("BM_DATA"); return d ? d : "./pcdata"; }
std::string modTarget(int) { return dataDir() + "/game"; }
void init() {} void quit() {} bool networkUp() { return true; } bool launchGame(int) { return false; }
Key key(const SDL_Event& e) {
  if (e.type != SDL_KEYDOWN) return NONE;
  switch (e.key.keysym.sym) { case SDLK_UP: return UP; case SDLK_DOWN: return DOWN; case SDLK_LEFT: return LEFT; case SDLK_RIGHT: return RIGHT;
    case SDLK_RETURN: return A; case SDLK_BACKSPACE: return B; case SDLK_x: return X; case SDLK_y: return Y; case SDLK_p: return PLUS; case SDLK_m: return MINUS; }
  return NONE;
}
}
