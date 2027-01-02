#include "core.hpp"
#include "platform.hpp"
#include "font.h"
#include <SDL_ttf.h>
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <ctime>
#include <map>
#include <functional>
#include <thread>
using namespace bm; using plat::Key;
static SDL_Renderer* R; static TTF_Font *F, *H;
static std::map<std::string, std::pair<SDL_Texture*, SDL_Point>> cache;
static void text(const std::string& s, int x, int y, SDL_Color c = {232, 224, 200, 255}, TTF_Font* f = nullptr) {
  if (s.empty()) return; if (!f) f = F;
  std::string k = s + '\n' + std::to_string((c.r << 16) | (c.g << 8) | c.b) + (f == H ? "H" : "F");
  auto it = cache.find(k);
  if (it == cache.end()) {
    if (cache.size() > 400) { for (auto& e : cache) SDL_DestroyTexture(e.second.first); cache.clear(); }
    SDL_Surface* u = TTF_RenderUTF8_Blended(f, s.c_str(), c); if (!u) return;
    it = cache.emplace(k, std::make_pair(SDL_CreateTextureFromSurface(R, u), SDL_Point{u->w, u->h})).first; SDL_FreeSurface(u);
  }
  SDL_Rect r{x, y, std::min(it->second.second.x, 1250 - x), it->second.second.y}, src{0, 0, r.w, r.h};
  SDL_RenderCopy(R, it->second.first, &src, &r);
}
static void box(int x, int y, int w, int h, int r, int g, int b) { SDL_Rect q{x, y, w, h}; SDL_SetRenderDrawColor(R, r, g, b, 255); SDL_RenderFillRect(R, &q); }
struct Row { std::string label; std::function<void()> a, x, y, fav; };
int main(int, char**) {
  plat::init(); SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK); TTF_Init(); SDL_JoystickOpen(0);
  SDL_Window* win = SDL_CreateWindow("BOTW Multiplayer", 0, 0, 1280, 720, 0);
  R = SDL_CreateRenderer(win, -1, SDL_RENDERER_PRESENTVSYNC); if (!R) R = SDL_CreateRenderer(win, -1, 0);
  SDL_RenderSetLogicalSize(R, 1280, 720);
  F = TTF_OpenFontRW(SDL_RWFromConstMem(font_data, font_size), 1, 26); H = TTF_OpenFontRW(SDL_RWFromConstMem(font_data, font_size), 1, 38);
  if (!win || !R || !F || !H) return 1;
  std::string dir = plat::dataDir(), path = dir + "/config.txt"; makeDirs(dir + "/mods");
  Config c; bool loaded = c.load(path);
  std::string msg = loaded ? "" : "Aucune configuration lisible : valeurs par défaut";
  auto save = [&] { if (!c.save(path)) msg = "Échec de la sauvegarde sur la carte SD"; };
  // Vérification réseau dans un fil séparé
  std::thread worker; std::atomic<bool> busy{false}; Status st, result; std::string stFor, resultFor;
  auto idOf = [](const Server& s) { return s.host + ":" + std::to_string(s.port) + ":" + s.password; };
  auto check = [&](int i) { if (busy || i < 0) return; if (worker.joinable()) worker.join(); Server s = c.servers[i]; busy = true; resultFor = idOf(s); int t = c.timeoutMs;
    worker = std::thread([&result, &busy, s, t] { result = ping(s, t); busy = false; }); };
  // Clavier virtuel
  std::string kb, kbTitle; int kx = 0, ky = 0; bool typing = false; std::function<void(std::string)> done;
  const char* keys[] = {"1234567890.-_", "abcdefghijklm", "nopqrstuvwxyz", "ABCDEFGHIJKLM", "NOPQRSTUVWXYZ", " !?@#$%&*()+="};
  auto ask = [&](const std::string& title, const std::string& init, std::function<void(std::string)> f) { typing = true; kbTitle = title; kb = init; done = f; kx = ky = 0; };
  auto editServer = [&](int i) {
    Server s = i < 0 ? Server{} : c.servers[i];
    ask("Nom du serveur", s.name, [&, s, i](std::string v) mutable { s.name = v.empty() ? "Serveur" : v;
    ask("Adresse IPv4 ou nom de domaine", s.host, [&, s, i](std::string v) mutable { if (v.empty() || v.find(' ') != std::string::npos) { msg = "Adresse invalide : rien n'a été enregistré"; return; } s.host = v;
    ask("Port", std::to_string(s.port), [&, s, i](std::string v) mutable { int p = atoi(v.c_str()); if (p < 1 || p > 65535 || v.find_first_not_of("0123456789") != std::string::npos) { msg = "Port invalide : rien n'a été enregistré"; return; } s.port = p;
    ask("Mot de passe (vide si aucun)", s.password, [&, s, i](std::string v) mutable { s.password = v; if (i < 0) { c.servers.push_back(s); c.server = c.servers.size() - 1; } else c.servers[i] = s; stFor.clear(); save(); }); }); }); });
  };
  int tab = 0, sel = 0, confirm = -1; bool run = true; const char* tabs[] = {"Accueil", "Profils", "Serveurs", "Mods", "Paramètres"};
  ModManager mm{dir, plat::modTarget(c.region), plat::modPlatform()}; std::vector<Mod> mods = mm.scan();
  const char* regions[] = {"JPN", "USA", "EUR"};
  Key held = plat::NONE; int heldButton = -1; SDL_Scancode heldCode = SDL_SCANCODE_UNKNOWN; Uint32 nextRepeat = 0;
  SDL_Joystick* pad = SDL_JoystickFromInstanceID(0); if (!pad) pad = SDL_JoystickOpen(0);
  while (run) {
    if (!busy && !resultFor.empty()) { if (worker.joinable()) worker.join(); st = result; stFor = resultFor; resultFor.clear();
      if (st.online && st.passwordOk) { for (auto& s : c.servers) if (idOf(s) == stFor) s.used = (long)time(nullptr); save(); } }
    std::vector<Row> rows; bool has = c.server >= 0; bool fresh = has && stFor == idOf(c.servers[c.server]);
    if (tab == 0) {
      rows.push_back({"Vérifier le serveur sélectionné", [&] { if (c.server < 0) msg = "Ajoutez d'abord un serveur"; else check(c.server); }, {}, {}});
      rows.push_back({"Rejoindre la partie (indisponible sur console)", [&] { msg = "Le client multijoueur MBL est une DLL Windows pour Cemu : non porté"; }, {}, {}});
      rows.push_back({"Lancer Breath of the Wild (hors multijoueur)", [&] { save(); msg = plat::launchGame(c.region) ? "Lancement demandé…" : "Lancement impossible ici : utilisez le menu HOME"; }, {}, {}});
    } else if (tab == 1) {
      for (int i = 0; i < (int)c.profiles.size(); ++i) rows.push_back({(i == c.profile ? "● " : "○ ") + c.profiles[i].name,
        [&, i] { c.profile = i; if (c.profiles[i].server >= 0 && c.profiles[i].server < (int)c.servers.size()) c.server = c.profiles[i].server; save(); },
        [&, i] { ask("Pseudo (18 max)", c.profiles[i].name, [&, i](std::string v) { if (validName(v)) { c.profiles[i].name = v; save(); } else msg = "Pseudo invalide"; }); },
        [&, i] { if (c.profiles.size() < 2) { msg = "Il faut au moins un profil"; return; } c.profiles.erase(c.profiles.begin() + i); c.profile = 0; save(); }});
      rows.push_back({"+ Nouveau profil", [&] { ask("Pseudo (18 max)", "", [&](std::string v) { if (validName(v)) { c.profiles.push_back({v, c.server}); save(); } else msg = "Pseudo invalide"; }); }, {}, {}});
    } else if (tab == 2) {
      std::vector<int> order; for (int i = 0; i < (int)c.servers.size(); ++i) order.push_back(i);
      std::stable_sort(order.begin(), order.end(), [&](int a, int b) { auto &p = c.servers[a], &q = c.servers[b]; return p.favorite != q.favorite ? p.favorite : p.used > q.used; });
      for (int i : order) { auto& s = c.servers[i];
        rows.push_back({std::string(i == c.server ? "● " : "○ ") + (s.favorite ? "★ " : "") + s.name + "  " + s.host + ":" + std::to_string(s.port) + (s.used ? "  (récent)" : "") + (stFor == idOf(s) ? "  — " + st.message : ""),
          [&, i] { c.server = i; c.profiles[c.profile].server = i; check(i); save(); }, [&, i] { editServer(i); },
          [&, i] { c.servers.erase(c.servers.begin() + i); c.server = -1; for (auto& p : c.profiles) p.server = -1; save(); }, [&, i] { c.servers[i].favorite = !c.servers[i].favorite; save(); }}); }
      rows.push_back({"+ Ajouter un serveur", [&] { editServer(-1); }, {}, {}});
    } else if (tab == 3) {
      for (auto& m : mods) rows.push_back({std::string(m.enabled ? "[ON]  " : "[OFF] ") + m.name + " " + m.version + (m.required ? " (requis)" : " (facultatif)") + (m.compatible ? "" : " — incompatible"),
        [&, m] { std::string e = m.enabled ? mm.disable(m) : mm.enable(m); msg = e.empty() ? (m.enabled ? "Mod désactivé, originaux restaurés" : "Mod activé et vérifié") : e; mods = mm.scan(); },
        [&, m] { std::string e = mm.verify(m); msg = e.empty() ? "Tous les fichiers sont intacts" : e; },
        [&, m] { if (!m.enabled) { msg = "Mod non activé"; return; } std::string e = mm.disable(m); if (e.empty()) e = mm.enable(m); msg = e.empty() ? "Mod réparé" : e; mods = mm.scan(); }});
      rows.push_back({"Actualiser la liste", [&] { mods = mm.scan(); }, {}, {}});
    } else {
      rows.push_back({"Délai réseau : " + std::to_string(c.timeoutMs / 1000) + " s", [&] { c.timeoutMs = c.timeoutMs >= 10000 ? 2000 : c.timeoutMs + 2000; save(); }, {}, {}});
      rows.push_back({std::string("Région du jeu (Wii U) : ") + regions[c.region], [&] { for (auto& m : mods) if (m.enabled) { msg = "Désactivez les mods avant de changer de région"; return; } c.region = (c.region + 1) % 3; mm.target = plat::modTarget(c.region); save(); }, {}, {}});
      rows.push_back({"Sauvegarder la configuration", [&] { msg = c.save(dir + "/config.backup.txt") ? "Copie créée" : "Échec de la copie"; }, {}, {}});
      rows.push_back({"Restaurer la sauvegarde", [&] { Config b; if (b.load(dir + "/config.backup.txt")) { c = b; mm.target = plat::modTarget(c.region); stFor.clear(); save(); msg = "Configuration restaurée"; } else msg = "Aucune sauvegarde valide"; }, {}, {}});
      rows.push_back({confirm == 4 ? "Confirmer la réinitialisation (A)" : "Réinitialiser les paramètres", [&] { if (confirm != 4) { confirm = 4; return; } c = Config(); confirm = -1; stFor.clear(); mm.target = plat::modTarget(c.region); save(); msg = "Paramètres réinitialisés"; }, {}, {}});
    }
    sel = std::max(0, std::min(sel, (int)rows.size() - 1));
    SDL_Event e;
    for (;;) {
      Key k = plat::NONE;
      if (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) run = false;
        if (e.type == SDL_KEYDOWN && e.key.repeat) continue;
        k = plat::key(e); if (k == plat::NONE) continue;
        if (k >= plat::UP && k <= plat::RIGHT) { held = k; nextRepeat = SDL_GetTicks() + 280;
          heldButton = e.type == SDL_JOYBUTTONDOWN ? e.jbutton.button : -1; heldCode = e.type == SDL_KEYDOWN ? e.key.keysym.scancode : SDL_SCANCODE_UNKNOWN; }
      } else {
        bool down = heldButton >= 0 ? pad && SDL_JoystickGetButton(pad, heldButton) : SDL_GetKeyboardState(nullptr)[heldCode];
        if (held == plat::NONE || !down) { held = plat::NONE; break; }
        if (!typing && (held == plat::LEFT || held == plat::RIGHT)) break;   // pas de défilement rapide des onglets
        if (!SDL_TICKS_PASSED(SDL_GetTicks(), nextRepeat)) break;
        k = held; nextRepeat = SDL_GetTicks() + 70;
      }
      if (typing) {
        if (k == plat::UP) ky = (ky + 5) % 6; if (k == plat::DOWN) ky = (ky + 1) % 6;
        if (k == plat::LEFT) kx = (kx + 12) % 13; if (k == plat::RIGHT) kx = (kx + 1) % 13;
        if (k == plat::A && kb.size() < (kbTitle[0] == 'P' && kbTitle[1] == 's' ? 18u : 120u)) kb += keys[ky][kx];
        if (k == plat::B && !kb.empty()) kb.pop_back();
        if (k == plat::Y && kb.size() < (kbTitle.compare(0, 2, "Ps") ? 120u : 18u)) kb += '.'; if (k == plat::MINUS) typing = false;
        if (k == plat::PLUS) { typing = false; auto f = done; f(kb); }
        break;
      }
      if (k == plat::PLUS) run = false;
      if (k == plat::LEFT || k == plat::RIGHT) { tab = (tab + (k == plat::LEFT ? 4 : 1)) % 5; sel = 0; confirm = -1; msg.clear(); if (tab == 3) mods = mm.scan(); break; }
      int n = rows.size(); if (k == plat::UP && n) sel = (sel + n - 1) % n; if (k == plat::DOWN && n) sel = (sel + 1) % n;
      if (k == plat::UP || k == plat::DOWN) confirm = -1;
      std::function<void()> f = n ? (k == plat::A ? rows[sel].a : k == plat::X ? rows[sel].x : k == plat::Y ? rows[sel].y : k == plat::MINUS ? rows[sel].fav : nullptr) : nullptr;
      if (f) { msg.clear(); f(); break; }
    }
    box(0, 0, 1280, 720, 18, 28, 30); box(0, 0, 1280, 84, 28, 44, 44); box(0, 84, 1280, 3, 190, 160, 90);
    text("BOTW Multiplayer  1.0", 30, 20, {110, 220, 230, 255}, H);
    text(plat::networkUp() ? "Réseau : connecté" : "Réseau : hors ligne", 980, 28);
    for (int i = 0; i < 5; ++i) { if (i == tab) box(30 + i * 190, 102, 180, 44, 70, 96, 70); text(tabs[i], 46 + i * 190, 108); }
    int top = 168;
    if (tab == 0) {
      text("Pseudo : " + c.profiles[c.profile].name, 50, 168);
      text("Serveur : " + (has ? c.servers[c.server].name : std::string("aucun")), 50, 204);
      text(busy ? "Vérification…" : fresh ? "Service : " + st.message + (st.online ? " (" + std::to_string(st.ms) + " ms)" : "") : "Service : non vérifié", 50, 240, {110, 220, 230, 255});
      if (fresh && st.online && st.passwordOk) { std::string who; for (auto& p : st.players) who += " " + p; text("Joueurs : " + std::to_string(st.players.size()) + "/" + std::to_string(st.limit) + who, 50, 276); text(st.mode + " — " + st.description, 50, 312); }
      text("Mod visé : Milk Bar Launcher 2.0.1 (Wii U). Console : " + std::string(plat::name()), 50, 348, {160, 160, 145, 255});
      top = 404;
    }
    int first = std::max(0, sel - 8);
    for (int i = first; i < (int)rows.size() && i < first + 9 && top + (i - first) * 50 < 610; ++i) { int y = top + (i - first) * 50; box(40, y, 1200, 44, i == sel ? 70 : 30, i == sel ? 96 : 46, i == sel ? 70 : 46); if (i == sel) box(40, y, 6, 44, 190, 160, 90); text(rows[i].label, 62, y + 7); }
    if (tab == 3 && mods.empty()) text("Aucun mod : placez-les dans " + dir + "/mods (voir README)", 50, 240);
    if (tab == 3 && !mods.empty() && sel < (int)mods.size()) text(mods[sel].description + (mods[sel].depends.empty() ? "" : "  Dépend de : " + mods[sel].depends), 50, 615);
    text(msg, 40, 646, {240, 190, 110, 255});
    const char* help[] = {"A Choisir", "A Choisir   X Renommer   Y Supprimer", "", "A Activer/désactiver   X Vérifier   Y Réparer", "A Modifier"};
    text(std::string(tab == 2 ? "A Choisir et vérifier   X Modifier   Y Supprimer   - Favori" : help[tab]) + "   ←/→ Onglets   + Quitter", 40, 682, {160, 160, 145, 255});
    if (typing) { box(160, 130, 960, 520, 34, 52, 52); text(kbTitle, 190, 145); box(190, 190, 900, 50, 12, 20, 22); text(kb + "_", 205, 197);
      for (int y = 0; y < 6; ++y) for (int x = 0; x < 13; ++x) { box(190 + x * 69, 262 + y * 56, 62, 48, x == kx && y == ky ? 190 : 50, x == kx && y == ky ? 160 : 74, x == kx && y == ky ? 90 : 70); text(y == 5 && x == 0 ? "␣" : std::string(1, keys[y][x]), 210 + x * 69, 270 + y * 56); }
      text("A Saisir   B Effacer   Y Point   + Valider   - Annuler   (maintenir pour défiler)", 190, 608); }
    SDL_RenderPresent(R); SDL_Delay(8);
    if (getenv("BM_SHOT")) { SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 1280, 720, 32, SDL_PIXELFORMAT_ARGB8888); SDL_RenderReadPixels(R, nullptr, s->format->format, s->pixels, s->pitch); SDL_SaveBMP(s, getenv("BM_SHOT")); SDL_FreeSurface(s); run = false; }
  }
  if (worker.joinable()) worker.join();
  TTF_Quit(); SDL_Quit(); plat::quit(); return 0;
}
