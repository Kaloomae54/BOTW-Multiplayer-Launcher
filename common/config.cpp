#include "core.hpp"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <sys/stat.h>
namespace bm {
void makeDirs(const std::string& p) { for (size_t i = p.find('/', 1); i != std::string::npos; i = p.find('/', i + 1)) mkdir(p.substr(0, i).c_str(), 0777); mkdir(p.c_str(), 0777); }
bool validName(const std::string& n) { if (n.empty() || n.size() > 18) return false; for (unsigned char c : n) if (c < 32 || c > 126) return false; return true; }
static std::vector<std::string> split(const std::string& l) { std::vector<std::string> v; std::string t; std::istringstream s(l); while (std::getline(s, t, '\t')) v.push_back(t); if (!l.empty() && l.back() == '\t') v.push_back(""); return v; }
static bool read(const std::string& path, Config& out) {
  std::ifstream f(path); std::string l; if (!std::getline(f, l) || l != "BOTWMP1") return false;
  Config c; c.profiles.clear(); bool end = false;
  while (std::getline(f, l)) {
    auto v = split(l); if (v.empty()) continue; auto n = [&](int i) { return atol(v[i].c_str()); };
    if (v[0] == "P" && v.size() == 3 && validName(v[1])) c.profiles.push_back({v[1], (int)n(2)});
    else if (v[0] == "S" && v.size() == 7) c.servers.push_back({v[1], v[2], v[3], (int)n(4), n(5) != 0, n(6)});
    else if (v[0] == "O" && v.size() == 5) { c.profile = n(1); c.server = n(2); c.timeoutMs = n(3); c.region = n(4); }
    else if (v[0] == "END") end = true;
  }
  if (!end || c.profiles.empty()) return false;
  if (c.profile < 0 || c.profile >= (int)c.profiles.size()) c.profile = 0;
  if (c.server < -1 || c.server >= (int)c.servers.size()) c.server = -1;
  if (c.region < 0 || c.region > 2) c.region = 2;
  if (c.timeoutMs < 1000 || c.timeoutMs > 15000) c.timeoutMs = 4000;
  out = c; return true;
}
bool Config::load(const std::string& p) { return read(p, *this) || read(p + ".bak", *this); }
bool Config::save(const std::string& p) const {
  { std::ofstream f(p + ".tmp", std::ios::trunc); f << "BOTWMP1\n";
    for (auto& x : profiles) f << "P\t" << x.name << '\t' << x.server << '\n';
    for (auto& s : servers) f << "S\t" << s.name << '\t' << s.host << '\t' << s.password << '\t' << s.port << '\t' << s.favorite << '\t' << s.used << '\n';
    f << "O\t" << profile << '\t' << server << '\t' << timeoutMs << '\t' << region << "\nEND\n"; f.flush(); if (!f) return false; }
  Config check; if (!read(p + ".tmp", check)) return false;
  if (read(p, check)) { remove((p + ".bak").c_str()); rename(p.c_str(), (p + ".bak").c_str()); } else remove(p.c_str());
  return rename((p + ".tmp").c_str(), p.c_str()) == 0;
}
}
