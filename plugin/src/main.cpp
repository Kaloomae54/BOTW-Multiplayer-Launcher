// BOTWMP v0.3 - trouve l'adresse de la vie en suivant ses changements (lecture seule).
// Appui simultané sur les DEUX STICKS : 1) vie pleine 2) blessé 3) vie pleine 4) blessé...
#include <wups.h>
#include <coreinit/memorymap.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <coreinit/title.h>
#include <vpad/input.h>
#include <cstdio>
#include <cstdint>
#include <sys/stat.h>

WUPS_PLUGIN_NAME("BOTWMP test vie");
WUPS_PLUGIN_DESCRIPTION("Cherche la vie de Link et l'ecrit sur la carte SD");
WUPS_PLUGIN_VERSION("0.3");
WUPS_PLUGIN_AUTHOR("BOTWMP");
WUPS_PLUGIN_LICENSE("Test prive");
WUPS_USE_WUT_DEVOPTAB();

//FILTER-BEGIN
// step impair = vie pleine attendue, step pair = blessé
static bool fits(int32_t v, int step, int32_t full) { return (step & 1) ? v == full : (v > 0 && v < full); }
//FILTER-END

#define DIR_ "fs:/vol/external01/wiiu/botwmp"
static OSThread thread;
static unsigned char stack[0x8000] __attribute__((aligned(16)));
static volatile bool stop = false, request = false;
static bool running = false, wasHeld = false;
static uint32_t buf[4096], out[4096];

static void note(const char* text) {
  FILE* f = fopen(DIR_ "/vie.txt", "a"); if (!f) return;
  fputs(text, f); fputc('\n', f); fclose(f);
}
static void buzz() {   // vibration du GamePad : étape terminée
  static uint8_t pattern[15]; for (auto& b : pattern) b = 0xFF;
  VPADControlMotor(VPAD_CHAN_0, pattern, 120);
}
static int32_t readInt(uint32_t a) { return *(const volatile int32_t*)(uintptr_t)a; }

// Étape 1 : toutes les adresses contenant la vie pleine, écrites sur la carte SD (pas en RAM)
static int firstPass(int32_t full) {
  FILE* f = fopen(DIR_ "/cand.bin", "wb"); if (!f) return -1;
  const uint32_t PAGE = 0x20000; int total = 0, n = 0; bool ok = true;
  for (uint32_t page = 0x10000000; page < 0x50000000 && !stop && ok; page += PAGE) {
    if (!OSIsAddressValid(page) || !OSIsAddressValid(page + PAGE - 4)) continue;
    for (uint32_t a = page; a < page + PAGE; a += 4) {
      if (readInt(a) != full) continue;
      out[n++] = a; ++total;
      if (n == 4096) { ok = fwrite(out, 4, n, f) == (size_t)n; n = 0; }
    }
    if ((page & 0xFFFFF) == 0) OSSleepTicks(OSMillisecondsToTicks(1));
  }
  if (n) ok = ok && fwrite(out, 4, n, f) == (size_t)n;
  ok = fclose(f) == 0 && ok;
  return ok ? total : -1;
}
// Étapes suivantes : ne garder que les adresses au comportement attendu
static int nextPass(int step, int32_t full) {
  FILE* in = fopen(DIR_ "/cand.bin", "rb"); if (!in) return -1;
  FILE* f = fopen(DIR_ "/cand.tmp", "wb"); if (!f) { fclose(in); return -1; }
  int total = 0; size_t got; bool ok = true;
  while (ok && !stop && (got = fread(buf, 4, 4096, in)) > 0) {
    size_t n = 0;
    for (size_t i = 0; i < got; ++i) if (OSIsAddressValid(buf[i]) && fits(readInt(buf[i]), step, full)) out[n++] = buf[i];
    ok = fwrite(out, 4, n, f) == n; total += n;
  }
  fclose(in); ok = fclose(f) == 0 && ok;
  remove(DIR_ "/cand.bin"); if (rename(DIR_ "/cand.tmp", DIR_ "/cand.bin")) ok = false;
  return ok ? total : -1;
}
static void listSurvivors() {
  FILE* f = fopen(DIR_ "/cand.bin", "rb"); if (!f) return;
  uint32_t a; char line[200];
  for (int k = 0; k < 40 && fread(&a, 4, 1, f) == 1; ++k) {
    int len = snprintf(line, sizeof line, "  %08X vie=%d autour:", (unsigned)a, (int)readInt(a));
    if (OSIsAddressValid(a - 16) && OSIsAddressValid(a + 16))
      for (int o = -16; o <= 16; o += 4) len += snprintf(line + len, sizeof line - len, " %08X", (unsigned)readInt(a + o));
    note(line);
  }
  fclose(f);
}
static int worker(int, const char**) {
  mkdir(DIR_, 0777);
  note("--- jeu lance (v0.3) ---");
  int step = 1; int32_t full = 0; char line[96];
  while (!stop) {
    if (request) {
      if (step == 1) {
        int hearts = 0; FILE* f = fopen(DIR_ "/coeurs.txt", "r"); if (f) { if (fscanf(f, "%d", &hearts) != 1) hearts = 0; fclose(f); }
        if (hearts < 1 || hearts > 30) { note("coeurs.txt absent ou invalide"); request = false; continue; }
        full = hearts * 4;
      }
      int n = step == 1 ? firstPass(full) : nextPass(step, full);
      snprintf(line, sizeof line, "etape %d (%s) : %d adresse(s)", step, (step & 1) ? "vie pleine" : "blesse", n); note(line);
      if (n <= 0) { step = 1; note("on recommence a l'etape 1"); }
      else { if (step >= 2 && n <= 40) listSurvivors(); ++step; }
      buzz(); request = false;
    }
    OSSleepTicks(OSMillisecondsToTicks(100));
  }
  return 0;
}
DECL_FUNCTION(int32_t, VPADRead, VPADChan chan, VPADStatus* buffers, uint32_t count, VPADReadError* error) {
  int32_t r = real_VPADRead(chan, buffers, count, error);
  if (r > 0 && buffers) {
    const uint32_t both = VPAD_BUTTON_STICK_L | VPAD_BUTTON_STICK_R;
    bool held = (buffers[0].hold & both) == both;
    if (held && !wasHeld && running) request = true;
    wasHeld = held;
  }
  return r;
}
WUPS_MUST_REPLACE(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead);

ON_APPLICATION_START() {
  uint64_t t = OSGetTitleID();   // BOTW JPN / USA / EUR
  if (t != 0x00050000101C9300ULL && t != 0x00050000101C9400ULL && t != 0x00050000101C9500ULL) return;
  stop = false; request = false;
  running = OSCreateThread(&thread, (OSThreadEntryPointFn)worker, 0, nullptr, stack + sizeof stack, sizeof stack, 30, OS_THREAD_ATTRIB_AFFINITY_ANY);
  if (running) OSResumeThread(&thread);
}
ON_APPLICATION_REQUESTS_EXIT() {
  if (running) { stop = true; OSJoinThread(&thread, nullptr); running = false; }
}
