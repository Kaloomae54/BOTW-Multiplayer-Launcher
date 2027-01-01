#include "core.hpp"
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <sys/stat.h>
namespace bm {
static bool exists(const std::string& p) { struct stat s; return stat(p.c_str(), &s) == 0; }
static bool isDir(const std::string& p) { struct stat s; return stat(p.c_str(), &s) == 0 && S_ISDIR(s.st_mode); }
static void walk(const std::string& root, const std::string& rel, std::vector<std::string>& out) {
  DIR* d = opendir((root + rel).c_str()); if (!d) return;
  while (dirent* e = readdir(d)) { if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
    std::string r = rel + "/" + e->d_name; if (isDir(root + r)) walk(root, r, out); else out.push_back(r.substr(1)); }
  closedir(d);
}
static bool copy(const std::string& a, const std::string& b) {
  makeDirs(b.substr(0, b.rfind('/'))); FILE* in = fopen(a.c_str(), "rb"); if (!in) return false;
  FILE* out = fopen(b.c_str(), "wb"); if (!out) { fclose(in); return false; }
  static char buf[65536]; size_t n; bool ok = true;
  while ((n = fread(buf, 1, sizeof buf, in)) > 0) if (fwrite(buf, 1, n, out) != n) { ok = false; break; }
  ok = ok && !ferror(in); fclose(in); return fclose(out) == 0 && ok;
}
static bool same(const std::string& a, const std::string& b) {
  FILE* x = fopen(a.c_str(), "rb"); FILE* y = fopen(b.c_str(), "rb"); bool ok = x && y;
  static char p[32768], q[32768];
  while (ok) { size_t n = fread(p, 1, sizeof p, x), m = fread(q, 1, sizeof q, y); if (n != m || memcmp(p, q, n)) ok = false; if (n < sizeof p) break; }
  if (x) fclose(x); if (y) fclose(y); return ok;
}
static std::vector<std::string> lines(const std::string& p) { std::vector<std::string> v; std::ifstream f(p); std::string l; while (std::getline(f, l)) { if (!l.empty() && l.back() == '\r') l.pop_back(); if (!l.empty()) v.push_back(l); } return v; }
std::vector<Mod> ModManager::scan() const {
  std::vector<Mod> out; DIR* d = opendir((base + "/mods").c_str()); if (!d) return out;
  while (dirent* e = readdir(d)) { if (e->d_name[0] == '.') continue; Mod m; m.id = m.name = e->d_name;
    for (auto& l : lines(base + "/mods/" + m.id + "/mod.ini")) { auto q = l.find('='); if (q == std::string::npos) continue; auto k = l.substr(0, q), v = l.substr(q + 1);
      if (k == "name") m.name = v; if (k == "description") m.description = v; if (k == "version") m.version = v;
      if (k == "platform") m.platform = v; if (k == "depends") m.depends = v; if (k == "required") m.required = v == "1"; }
    m.compatible = m.platform == platform && isDir(base + "/mods/" + m.id + "/content");
    m.enabled = exists(base + "/state/" + m.id); out.push_back(m); }
  closedir(d); return out;
}
// Manifeste : une ligne par fichier, préfixée par 1 si un original a été sauvegardé, sinon 0
std::string ModManager::enable(const Mod& m) {
  if (!m.compatible) return "Mod incompatible avec cette console";
  if (exists(base + "/state/" + m.id)) return "Mod déjà activé : désactivez-le d'abord";
  if (!m.depends.empty() && !exists(base + "/state/" + m.depends)) return "Activez d'abord : " + m.depends;
  std::string src = base + "/mods/" + m.id + "/content/"; std::vector<std::string> files; walk(base + "/mods/" + m.id + "/content", "", files);
  if (files.empty()) return "Aucun fichier dans le mod";
  for (auto& other : scan()) if (other.enabled) for (auto& l : lines(base + "/state/" + other.id)) for (auto& f : files) if (l.substr(1) == f) return "Conflit avec " + other.name + " : " + f;
  makeDirs(base + "/state"); std::ofstream man(base + "/state/" + m.id);
  if (!man) return "Impossible d'écrire le manifeste";
  for (auto& f : files) {
    std::string dst = target + "/" + f; bool had = exists(dst);
    if (had && !copy(dst, base + "/backups/" + m.id + "/" + f)) { man.close(); disable(m); return "Sauvegarde impossible, activation annulée"; }
    man << (had ? '1' : '0') << f << '\n'; man.flush();   // noté avant la copie, pour pouvoir annuler
    if (!man || !copy(src + f, dst) || !same(src + f, dst)) { man.close(); disable(m); return "Copie échouée (carte SD pleine ?), activation annulée"; }
  }
  return "";
}
std::string ModManager::disable(const Mod& m) {
  for (auto& o : scan()) if (o.enabled && o.depends == m.id) return "Désactivez d'abord : " + o.name;
  std::string err;
  for (auto& l : lines(base + "/state/" + m.id)) { std::string f = l.substr(1), dst = target + "/" + f, bak = base + "/backups/" + m.id + "/" + f;
    if (l[0] == '1') { if (copy(bak, dst)) remove(bak.c_str()); else err = "Restauration échouée : " + f; }
    else if (exists(dst) && remove(dst.c_str())) err = "Suppression échouée : " + f; }
  if (err.empty()) remove((base + "/state/" + m.id).c_str());
  return err;
}
std::string ModManager::verify(const Mod& m) const {
  auto l = lines(base + "/state/" + m.id); if (l.empty()) return "Mod non activé";
  int bad = 0; for (auto& x : l) if (!same(base + "/mods/" + m.id + "/content/" + x.substr(1), target + "/" + x.substr(1))) ++bad;
  return bad ? std::to_string(bad) + " fichier(s) manquant(s) ou modifié(s)" : "";
}
}
