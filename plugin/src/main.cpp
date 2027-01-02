// BOTWMP v0.4 - retrouve la vie tout seul grace aux valeurs fixes qui l'entourent (lecture seule).
// Structures reperees par des essais sur Wii U (v208).
#include <wups.h>
#include <coreinit/memorymap.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <coreinit/title.h>
#include <cstdio>
#include <cstdint>
#include <sys/stat.h>

WUPS_PLUGIN_NAME("BOTWMP test vie");
WUPS_PLUGIN_DESCRIPTION("Cherche la vie de Link et l'ecrit sur la carte SD");
WUPS_PLUGIN_VERSION("0.4");
WUPS_PLUGIN_AUTHOR("BOTWMP");
WUPS_PLUGIN_LICENSE("Test prive");
WUPS_USE_WUT_DEVOPTAB();

//MATCH-BEGIN
// w pointe sur la valeur de vie ; les mots voisins identifient la structure
static bool life(int32_t v) { return v >= 0 && v <= 120; }
static bool isType(const uint32_t* w, int t) {
  if (!life((int32_t)w[0])) return false;
  if (t == 0) return w[-2] == 0x1071AA10 && w[-1] == 0 && w[1] >= 12 && w[1] <= 120;
  if (t == 1) return w[-2] == 0x1075CCE8 && w[-1] == 0x01000000 && w[1] >= 12 && w[1] <= 120;
  return w[3] == 0x1079A6C8 && w[-1] == 0x0000FFFF && w[-3] == 0x0001869F;
}
//MATCH-END

#define DIR_ "fs:/vol/external01/wiiu/botwmp"
static OSThread thread;
static unsigned char stack[0x8000] __attribute__((aligned(16)));
static volatile bool stop = false;
static bool running = false;
struct Hit { const uint32_t* w; int type; int32_t last; };
static Hit hits[24];

static void note(const char* text) {
  FILE* f = fopen(DIR_ "/vie.txt", "a"); if (!f) return;
  fputs(text, f); fputc('\n', f); fclose(f);
}
static void pause(int ms) { while (ms > 0 && !stop) { OSSleepTicks(OSMillisecondsToTicks(100)); ms -= 100; } }
static int scan() {
  const uint32_t PAGE = 0x20000; int n = 0, per[3] = {0, 0, 0};
  for (uint32_t page = 0x10000000; page < 0x50000000 && !stop; page += PAGE) {
    if (!OSIsAddressValid(page) || !OSIsAddressValid(page + PAGE - 4)) continue;
    const uint32_t* w = (const uint32_t*)(uintptr_t)page;
    for (uint32_t i = 4; i < PAGE / 4 - 4; ++i)
      for (int t = 0; t < 3; ++t)
        if (per[t] < 8 && isType(w + i, t)) { hits[n++] = {w + i, t, -1}; ++per[t]; }
    if ((page & 0xFFFFF) == 0) OSSleepTicks(OSMillisecondsToTicks(1));
  }
  return n;
}
static int worker(int, const char**) {
  mkdir(DIR_, 0777);
  note("--- jeu lance (v0.4) ---");
  pause(60000);
  char line[128]; int n = 0, age = 0;
  while (!stop) {
    if (n == 0 || age >= 60) {   // nouvelle recherche si rien trouve, ou toutes les 2 minutes
      int found = scan();
      if (found != n || n == 0) { snprintf(line, sizeof line, "recherche : %d structure(s)", found); note(line); }
      n = found; age = 0;
      if (n == 0) { pause(20000); continue; }
    }
    for (int i = 0; i < n; ++i) {
      if (!isType(hits[i].w, hits[i].type)) continue;
      int32_t v = (int32_t)hits[i].w[0]; if (v == hits[i].last) continue;
      hits[i].last = v;
      snprintf(line, sizeof line, "type %c  %08X : vie = %d", 'A' + hits[i].type, (unsigned)(uintptr_t)hits[i].w, (int)v); note(line);
    }
    pause(2000); ++age;
  }
  return 0;
}
ON_APPLICATION_START() {
  uint64_t t = OSGetTitleID();   // BOTW JPN / USA / EUR
  if (t != 0x00050000101C9300ULL && t != 0x00050000101C9400ULL && t != 0x00050000101C9500ULL) return;
  stop = false;
  running = OSCreateThread(&thread, (OSThreadEntryPointFn)worker, 0, nullptr, stack + sizeof stack, sizeof stack, 30, OS_THREAD_ATTRIB_AFFINITY_ANY);
  if (running) OSResumeThread(&thread);
}
ON_APPLICATION_REQUESTS_EXIT() {
  if (running) { stop = true; OSJoinThread(&thread, nullptr); running = false; }
}
