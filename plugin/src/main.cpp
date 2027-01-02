// BOTWMP - test de lecture de la vie (lecture seule, aucune écriture dans le jeu).
// Signature issue des sources publiques de MilkBarModding/MilkBarLauncher (CharacterClasses.cpp).
#include <wups.h>
#include <coreinit/memorymap.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <coreinit/title.h>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>

WUPS_PLUGIN_NAME("BOTWMP test vie");
WUPS_PLUGIN_DESCRIPTION("Lit la vie de Link et l'ecrit sur la carte SD");
WUPS_PLUGIN_VERSION("0.1");
WUPS_PLUGIN_AUTHOR("BOTWMP");
WUPS_PLUGIN_LICENSE("Test prive");
WUPS_USE_WUT_DEVOPTAB();

//MATCH-BEGIN
static const int SIG[] = {0x6E,-1,-1,0x38,0,0,0,-1,0x6E,-1,-1,-1,0x6E,-1,-1,0x58,-1,-1,-1,-1,0,0,0,-1,0x6E,-1,-1,-1,0x6E,0xD1};
static const unsigned SIG_LEN = sizeof(SIG) / sizeof(SIG[0]);
static bool matches(const unsigned char* p) {
  for (unsigned i = 0; i < SIG_LEN; ++i) if (SIG[i] >= 0 && p[i] != SIG[i]) return false;
  return true;
}
//MATCH-END

static OSThread thread;
static unsigned char stack[0x8000] __attribute__((aligned(16)));
static volatile bool stop = false;
static bool running = false;

static void pause(int ms) { while (ms > 0 && !stop) { OSSleepTicks(OSMillisecondsToTicks(100)); ms -= 100; } }
static void note(const char* text) {
  FILE* f = fopen("fs:/vol/external01/wiiu/botwmp/vie.txt", "a"); if (!f) return;
  fputs(text, f); fputc('\n', f); fclose(f);
}
// Parcourt la mémoire du jeu (MEM2) et renvoie les adresses des 8 premières correspondances
static int scan(uint32_t* found) {
  const uint32_t PAGE = 0x20000, END = 0x50000000; int n = 0;
  for (uint32_t a = 0x10000000; a < END && !stop; a += PAGE) {
    if (!OSIsAddressValid(a)) continue;
    uint32_t limit = PAGE; if (a + PAGE >= END || !OSIsAddressValid(a + PAGE)) limit = PAGE - SIG_LEN - 4;
    const unsigned char* base = (const unsigned char*)a;
    const unsigned char* p = base;
    while (n < 8 && (p = (const unsigned char*)memchr(p, SIG[0], base + limit - p))) {
      if (matches(p)) found[n++] = (uint32_t)p;
      ++p;
    }
    if ((a & 0xFFFFF) == 0) OSSleepTicks(OSMillisecondsToTicks(2));  // laisse respirer le jeu
  }
  return n;
}
static int worker(int, const char**) {
  mkdir("fs:/vol/external01/wiiu/botwmp", 0777);
  note("--- jeu lance ---");
  pause(30000);
  uint32_t found[8]; int32_t last[8]; int n = 0; char line[128];
  while (!stop) {
    if (n == 0) {
      n = scan(found);
      snprintf(line, sizeof line, "%d correspondance(s)", n); note(line);
      for (int i = 0; i < n; ++i) last[i] = -999999;
      if (n == 0) { pause(20000); continue; }
    }
    for (int i = 0; i < n; ++i) {
      if (!matches((const unsigned char*)found[i])) { note("Signature disparue, nouvelle recherche"); n = 0; break; }
      int32_t hp; memcpy(&hp, (const void*)(found[i] + 4), 4);  // console big-endian : lecture directe
      if (hp != last[i]) { last[i] = hp; snprintf(line, sizeof line, "adresse %08X : vie = %d", (unsigned)found[i] + 4, (int)hp); note(line); }
    }
    pause(2000);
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
