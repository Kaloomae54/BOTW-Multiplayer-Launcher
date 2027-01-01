#pragma once
#include <SDL.h>
#include <string>
namespace plat {
enum Key { NONE, UP, DOWN, LEFT, RIGHT, A, B, X, Y, PLUS, MINUS };
const char* name(); const char* modPlatform();
std::string dataDir(); std::string modTarget(int region);
void init(); void quit(); bool networkUp(); bool launchGame(int region);
Key key(const SDL_Event&);
}
// Disposition des boutons commune aux ports SDL2 Switch et Wii U
inline plat::Key joyKey(int b, int plus, int minus, int left) {
  using namespace plat;
  if (b == 0) return A; if (b == 1) return B; if (b == 2) return X; if (b == 3) return Y;
  if (b == plus) return PLUS; if (b == minus) return MINUS;
  if (b == left || b == left + 4) return LEFT; if (b == left + 1 || b == left + 5) return UP;
  if (b == left + 2 || b == left + 6) return RIGHT; if (b == left + 3 || b == left + 7) return DOWN;
  return NONE;
}
