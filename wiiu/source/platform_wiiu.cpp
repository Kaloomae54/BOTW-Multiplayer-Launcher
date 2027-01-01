#include "platform.hpp"
#include <cstdio>
#include <nn/ac.h>
#include <sysapp/launch.h>
namespace plat {
static const uint64_t titles[] = {0x00050000101C9300ULL, 0x00050000101C9400ULL, 0x00050000101C9500ULL};
const char* name() { return "Nintendo Wii U"; } const char* modPlatform() { return "wiiu"; }
std::string dataDir() { return "fs:/vol/external01/wiiu/botwmp"; }
std::string modTarget(int r) { char b[96]; snprintf(b, sizeof b, "fs:/vol/external01/wiiu/sdcafiine/00050000101C9%d00/BOTWMP/content", 3 + r); return b; }
void init() { ACInitialize(); ACConnect(); }
void quit() { ACFinalize(); }
bool networkUp() { uint32_t ip = 0; return ACGetAssignedAddress(&ip).value == 0 && ip != 0; }
bool launchGame(int r) { SYSLaunchTitle(titles[r]); return true; }
Key key(const SDL_Event& e) { return e.type == SDL_JOYBUTTONDOWN ? joyKey(e.jbutton.button, 10, 11, 12) : NONE; }
}
