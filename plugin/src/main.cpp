// BOTWMP v0.5 - retrouve la vie et la position tout seul grace aux valeurs fixes qui l'entourent (lecture seule).
// Structures reperees par des essais sur Wii U (v208).
#include <wups.h>
#include <coreinit/memorymap.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <coreinit/title.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <sys/stat.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

WUPS_PLUGIN_NAME("BOTWMP test vie");
WUPS_PLUGIN_DESCRIPTION("Cherche la vie de Link et l'ecrit sur la carte SD");
WUPS_PLUGIN_VERSION("0.11");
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
// Signature de position : CharacterClasses.cpp (MilkBarModding/MilkBarLauncher). Position = +0xD4
// Octets 4, 16, 17 et 29 adaptés aux relevés sur Wii U (v208)
static const int PSIG[46] = {0xFF,0xFF,0xFF,0xF1,-1,-1,-1,-1,0x80,0,-1,-1,0x11,-1,-1,-1,0x11,0x6E,-1,-1,0,0,0,1,0,0,0,1,1,-1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0x3F,0x80};
static int posScore(const unsigned char* p) { int n = 0; for (int i = 0; i < 46; ++i) if (PSIG[i] >= 0 && p[i] == PSIG[i]) ++n; return n; }
static int posMax() { int n = 0; for (int v : PSIG) if (v >= 0) ++n; return n; }
static bool posAnchor(const uint32_t* w) { return w[5] == 1 && w[6] == 1; }   // octets 20 à 27
// Animation : deux signatures des sources MilkBar (CharacterClasses.cpp). Renvoie le type (1, 2) ou 0.
static int animType(const uint32_t* w) {
  if (w[0] == 0x103C71E4 && (w[1] & 0xFFFF) == 0x3684) return 1;   // animation = w[2]
  if (w[0] == 0x8AB9466F) return 2;    // animation = w[0] (valeur a l'arret)
  return 0;
}
static int shifted(const uint32_t* w) {
  for (int k = 1; k < 4; ++k) if (((w[0] << (8 * k)) | (w[1] >> (32 - 8 * k))) == 0x8AB9466F) return k;
  return 0;
}
// Equipement (EquippedItems.h des sources MilkBar) : e = type d'arme, epee, bouclier, arc, tete, torse, jambes
static int digits3(const char* s) { int v = 0; for (int i = 0; i < 3; ++i) { if (s[i] < '0' || s[i] > '9') return -1; v = v * 10 + s[i] - '0'; } return v; }
static void addItem(const char* name, int* e) {
  size_t len = strlen(name);
  if (!strncmp(name, "Weapon_", 7) && len >= 3) {
    int n = digits3(name + len - 3); if (n < 0) return;
    if (strstr(name, "Shield")) e[2] = n;
    else if (strstr(name, "Bow")) e[3] = n;
    else { e[0] = strstr(name, "Lsword") ? 2 : strstr(name, "Sword") ? 1 : strstr(name, "Spear") ? 3 : 0; e[1] = n; }
  } else if (!strncmp(name, "Armor_", 6) && len >= 9) {
    int n = digits3(name + 6); if (n < 0) n = 0;
    if (strstr(name, "Head")) e[4] = n; else if (strstr(name, "Upper")) e[5] = n; else if (strstr(name, "Lower")) e[6] = n;
  }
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
static void nap(int ms) { while (ms > 0 && !stop) { OSSleepTicks(OSMillisecondsToTicks(100)); ms -= 100; } }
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
struct Pos { const unsigned char* p; float last[3]; };
static Pos pos[8];
struct Near { const unsigned char* p; int score; };
static void dump(const unsigned char* p, int sc) {
  char line[220]; float f[3]; memcpy(f, p + 0xD4, 12);
  int len = snprintf(line, sizeof line, "proche %08X %d/%d :", (unsigned)(uintptr_t)p, sc, posMax());
  for (int i = 0; i < 46; ++i) len += snprintf(line + len, sizeof line - len, "%02X", p[i]);
  snprintf(line + len, sizeof line - len, " xyz=%.1f %.1f %.1f", f[0], f[1], f[2]); note(line);
}
// Renvoie le nombre de correspondances exactes ; sinon note les plus proches
static int scanPosition() {
  const uint32_t PAGE = 0x20000; int n = 0; Near best[6] = {};
  for (uint32_t page = 0x10000000; page < 0x50000000 && !stop && n < 8; page += PAGE) {
    if (!OSIsAddressValid(page) || !OSIsAddressValid(page + PAGE - 4)) continue;
    uint32_t limit = OSIsAddressValid(page + PAGE + 0xFC) ? PAGE : PAGE - 0x100;
    for (uint32_t o = 0; o < limit && n < 8; o += 4) {
      const unsigned char* p = (const unsigned char*)(uintptr_t)(page + o);
      if (!posAnchor((const uint32_t*)p)) continue;
      int sc = posScore(p);
      if (sc == posMax()) pos[n++] = {p, {0, 0, 0}};
      else if (sc >= posMax() * 3 / 4 && sc > best[5].score) {
        int i = 5; while (i > 0 && best[i - 1].score < sc) { best[i] = best[i - 1]; --i; } best[i] = {p, sc};
      }
    }
    if ((page & 0xFFFFF) == 0) OSSleepTicks(OSMillisecondsToTicks(1));
  }
  static bool dumped = false;
  if (n == 0 && !dumped) { for (auto& b : best) if (b.p) { dump(b.p, b.score); dumped = true; } }
  return n;
}
static int logged = 0;
static void followPosition(int n) {
  char line[128];
  for (int i = 0; i < n && logged < 400; ++i) {
    if (posScore(pos[i].p) != posMax()) continue;
    float f[3]; memcpy(f, pos[i].p + 0xD4, 12);
    float d = 0; for (int k = 0; k < 3; ++k) d += (f[k] - pos[i].last[k]) * (f[k] - pos[i].last[k]);
    if (!(d > 0.25f)) continue;
    memcpy(pos[i].last, f, 12); ++logged;
    snprintf(line, sizeof line, "position %d %08X : x=%.1f y=%.1f z=%.1f", i + 1, (unsigned)(uintptr_t)pos[i].p, f[0], f[1], f[2]); note(line);
  }
}
// Envoi UDP vers le PC dont l'adresse est dans pc.txt (port 5052)
static sockaddr_in pc;
static int openLink() {
  char ip[32] = {0}; FILE* f = fopen(DIR_ "/pc.txt", "r");
  if (f) { if (fscanf(f, "%31s", ip) != 1) ip[0] = 0; fclose(f); }
  memset(&pc, 0, sizeof pc); pc.sin_family = AF_INET; pc.sin_port = htons(5052);
  if (!inet_aton(ip, &pc.sin_addr)) { note("pc.txt absent ou adresse invalide : pas d'envoi"); return -1; }
  int s = socket(AF_INET, SOCK_DGRAM, 0);
  note(s < 0 ? "reseau indisponible : pas d'envoi" : "envoi vers le PC active");
  return s;
}
struct Anim { const uint32_t* w; uint32_t last; int changes, returns; };
static Anim anims[48];
static void context(const char* what, const uint32_t* w) {
  char line[200]; int len = snprintf(line, sizeof line, "%s %08X :", what, (unsigned)(uintptr_t)w);
  if (OSIsAddressValid((uintptr_t)w - 16) && OSIsAddressValid((uintptr_t)w + 16))
    for (int o = -4; o <= 4; ++o) len += snprintf(line + len, sizeof line - len, " %08X", (unsigned)w[o]);
  note(line);
}
static int scanAnimation() {   // a lancer quand Link est immobile
  const uint32_t PAGE = 0x20000; int n = 0, per[3] = {0, 0, 0}, odd = 0;
  for (uint32_t page = 0x10000000; page < 0x50000000 && !stop; page += PAGE) {
    if (!OSIsAddressValid(page) || !OSIsAddressValid(page + PAGE - 4)) continue;
    const uint32_t* w = (const uint32_t*)(uintptr_t)page;
    for (uint32_t i = 0; i < PAGE / 4 - 2; ++i) {
      int t = animType(w + i);
      if (t && per[t] < (t == 1 ? 8 : 40) && n < 48) {
        const uint32_t* v = w + i + (t == 1 ? 2 : 0); anims[n++] = {v, *v, 0, 0}; ++per[t];
        if (per[t] <= 8) context(t == 1 ? "sig1" : "arret", w + i);
      }
      int k = shifted(w + i);
      if (k && ++odd <= 6) context("decale", w + i);
    }
    if ((page & 0xFFFFF) == 0) OSSleepTicks(OSMillisecondsToTicks(1));
  }
  char line[96]; snprintf(line, sizeof line, "trouves : sig1=%d arret=%d decales=%d", per[1], per[2], odd); note(line);
  return n;
}
static int changeLogs = 0;
static void logChanges(int n) {   // chaque changement d'un emplacement suivi
  static uint32_t seen[48]; static const uint32_t* owner[48];
  for (int i = 0; i < n && changeLogs < 200; ++i) {
    uint32_t v = *(const volatile uint32_t*)anims[i].w;
    if (owner[i] != anims[i].w) { owner[i] = anims[i].w; seen[i] = anims[i].last; }
    if (v == seen[i]) continue;
    seen[i] = v; ++changeLogs; char line[96];
    snprintf(line, sizeof line, "change %08X -> %08X", (unsigned)(uintptr_t)anims[i].w, (unsigned)v); note(line);
  }
}
// Animation a envoyer : l'emplacement qui change et revient le plus souvent a sa valeur de depart
static uint32_t readAnimation(int n) {
  static uint32_t first[48]; static const uint32_t* owner[48];
  int best = -1;
  for (int i = 0; i < n; ++i) {
    uint32_t v = *(const volatile uint32_t*)anims[i].w;
    if (owner[i] != anims[i].w) { owner[i] = anims[i].w; first[i] = anims[i].last; }
    if (v != anims[i].last) { anims[i].last = v; ++anims[i].changes; if (v == first[i]) ++anims[i].returns; }
    if (anims[i].returns > 0 && (best < 0 || anims[i].returns > anims[best].returns)) best = i;
  }
  return best >= 0 ? anims[best].last : (n > 0 && first[0] == 0x8AB9466F ? anims[0].last : 0);
}
static bool readPosition(int np, float* f, float* rot) {
  const int off[4] = {-0x30, -0x40, -0x50, 0x10};   // orientation (Actor.h des sources MilkBar)
  for (int i = 0; i < np; ++i) {
    if (posScore(pos[i].p) != posMax()) continue;
    memcpy(f, pos[i].p + 0xD4, 12);
    if (f[0] == 0 && f[1] == 0 && f[2] == 0) continue;
    for (int k = 0; k < 4; ++k) memcpy(rot + 4 * k, pos[i].p + 0xD4 + off[k], 16);
    return true;
  }
  return false;
}
static const unsigned char *porch = nullptr, *equipped = nullptr;
static bool readable(const unsigned char* p, uint32_t size) { return OSIsAddressValid((uintptr_t)p) && OSIsAddressValid((uintptr_t)p + size - 1); }
static void scanInventory() {   // premiere correspondance de chaque identifiant, comme la DLL
  const uint32_t PAGE = 0x20000; porch = equipped = nullptr;
  for (uint32_t page = 0x10000000; page < 0x50000000 && !stop && !(porch && equipped); page += PAGE) {
    if (!OSIsAddressValid(page) || !OSIsAddressValid(page + PAGE - 4)) continue;
    const uint32_t* w = (const uint32_t*)(uintptr_t)page;
    for (uint32_t i = 0; i < PAGE / 4 - 2; ++i) {
      if (!porch && w[i] == 0x5F283289 && w[i + 2] == 0x5F283289) porch = (const unsigned char*)(w + i + 1);
      if (!equipped && w[i] == 0x824892BE && w[i + 2] == 0x824892BE) equipped = (const unsigned char*)(w + i + 1);
    }
    if ((page & 0xFFFFF) == 0) OSSleepTicks(OSMillisecondsToTicks(1));
  }
}
static bool readEquipment(int* e) {
  if (!porch || !equipped || !readable(porch, 420 * 128) || !readable(equipped, 420 * 8)) return false;
  static char list[200] = {0}; char found[200]; int len = 0, count = 0; found[0] = 0;
  for (int k = 0; k < 7; ++k) e[k] = 0;
  for (int i = 0; i < 420 && count < 12; ++i) {
    int32_t flag; memcpy(&flag, equipped + i * 8, 4); if (flag != 1) continue;
    char name[65];
    for (int j = 0; j < 16; ++j) memcpy(name + 4 * j, porch + i * 128 + j * 8, 4);
    name[64] = 0; addItem(name, e); ++count;
    if (len < (int)sizeof found - 1) len += snprintf(found + len, sizeof found - len, " %s", name);
  }
  static int logs = 0;
  if (strcmp(found, list) && logs < 40) { ++logs; snprintf(list, sizeof list, "%s", found); note("equipe :"); note(list); }
  return true;
}
static int worker(int, const char**) {
  mkdir(DIR_, 0777);
  note("--- jeu lance (v0.11) ---");
  nap(60000);
  int link = openLink(); bool sendError = false;
  char line[480]; int n = 0, np = 0, na = 0;
  int64_t lastGood = 0, nextPos = 0, nextLife = 0, nextAnim = 0, nextLog = 0;
  uint32_t shown = 0; int logs = 0;
  while (!stop) {
    int64_t now = OSTicksToMilliseconds(OSGetSystemTime());
    // Les recherches bloquent l'envoi : on ne les fait que si une donnee manque
    float f[3], rot[16];
    bool ok = readPosition(np, f, rot);
    if (ok) lastGood = now;
    if (!ok && now - lastGood > 5000 && now >= nextPos) {
      np = scanPosition(); snprintf(line, sizeof line, "position : %d correspondance(s)", np); note(line);
      nextPos = OSTicksToMilliseconds(OSGetSystemTime()) + 20000; continue;
    }
    int hp = -1;
    for (int i = 0; i < n; ++i) if (isType(hits[i].w, hits[i].type) && (hp < 0 || hits[i].type == 2)) hp = (int)hits[i].w[0];
    if (ok && hp < 0 && now >= nextLife) {
      n = scan(); snprintf(line, sizeof line, "vie : %d structure(s)", n); note(line);
      nextLife = OSTicksToMilliseconds(OSGetSystemTime()) + 120000; continue;
    }
    if (ok && na == 0 && now >= nextAnim) {
      na = scanAnimation(); snprintf(line, sizeof line, "animation : %d emplacement(s)", na); note(line);
      nextAnim = OSTicksToMilliseconds(OSGetSystemTime()) + 120000; continue;
    }
    logChanges(na);
    static int equip[7] = {0}; static int64_t nextInv = 0, nextRead = 0;
    if (ok && (!porch || !equipped) && now >= nextInv) {
      scanInventory(); snprintf(line, sizeof line, "inventaire : objets=%d equipes=%d", porch != nullptr, equipped != nullptr); note(line);
      nextInv = OSTicksToMilliseconds(OSGetSystemTime()) + 120000; continue;
    }
    if (ok && now >= nextRead) { readEquipment(equip); nextRead = now + 500; }
    uint32_t anim = readAnimation(na);
    if (anim != shown && now >= nextLog && logs < 100) { shown = anim; ++logs; nextLog = now + 1000; snprintf(line, sizeof line, "animation = %08X", (unsigned)anim); note(line); }
    if (ok && link >= 0) {
      int len = snprintf(line, sizeof line, "BOTWMP4 %d %u %.2f %.2f %.2f", hp, (unsigned)anim, f[0], f[1], f[2]);
      for (int j = 0; j < 16 && len < (int)sizeof line; ++j) len += snprintf(line + len, sizeof line - len, " %.5g", rot[j]);
      for (int k = 0; k < 7 && len < (int)sizeof line; ++k) len += snprintf(line + len, sizeof line - len, " %d", equip[k]);
      if (len < (int)sizeof line && sendto(link, line, len, 0, (const sockaddr*)&pc, sizeof pc) != len && !sendError) { sendError = true; note("echec d'envoi"); }
    }
    OSSleepTicks(OSMillisecondsToTicks(33));   // environ 30 envois par seconde
  }
  if (link >= 0) close(link);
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
