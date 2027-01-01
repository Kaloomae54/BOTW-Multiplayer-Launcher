#include "platform.hpp"
#include <switch.h>
namespace plat {
const char* name() { return "Nintendo Switch"; } const char* modPlatform() { return "switch"; }
std::string dataDir() { return "sdmc:/switch/botwmp"; }
std::string modTarget(int) { return "sdmc:/atmosphere/contents/01007EF00011E000/romfs"; }
void init() { socketInitializeDefault(); nifmInitialize(NifmServiceType_User); }
void quit() { nifmExit(); socketExit(); }
bool networkUp() { NifmInternetConnectionStatus s; return R_SUCCEEDED(nifmGetInternetConnectionStatus(nullptr, nullptr, &s)) && s == NifmInternetConnectionStatus_Connected; }
bool launchGame(int) { return false; }
Key key(const SDL_Event& e) { return e.type == SDL_JOYBUTTONDOWN ? joyKey(e.jbutton.button, 10, 11, 12) : NONE; }
}
