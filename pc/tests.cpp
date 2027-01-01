#include "core.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
using namespace bm;
static void put(const std::string& p, const std::string& s) { makeDirs(p.substr(0, p.rfind('/'))); std::ofstream(p) << s; }
static std::string get(const std::string& p) { std::ifstream f(p); return {std::istreambuf_iterator<char>(f), {}}; }
int main(int argc, char** argv) {
  if (argc > 1) {  // tests contre le serveur dédié d'origine
    Server s{"t", "127.0.0.1", "secret"}; auto r = ping(s, 4000); assert(r.online && r.passwordOk && r.limit == 32 && r.mode == "Custom");
    s.password = "faux"; r = ping(s, 4000); assert(r.online && !r.passwordOk);
    s.port = 5999; r = ping(s, 1000); assert(!r.online); puts("serveur : OK"); return 0; }
  assert(system("rm -rf /tmp/t") == 0); makeDirs("/tmp/t");
  Config c, d; c.servers.push_back({"Maison", "example.org", "", 5050, true, 12}); c.server = 0; assert(c.save("/tmp/t/c") && c.save("/tmp/t/c"));
  assert(d.load("/tmp/t/c") && d.servers.size() == 1 && d.servers[0].favorite && d.server == 0);
  put("/tmp/t/c", "corrompu"); Config e; assert(e.load("/tmp/t/c") && e.servers.size() == 1);
  assert(validName("Link") && !validName("") && !validName(std::string(19, 'a')) && !validName("é"));
  put("/tmp/t/mods/a/content/Pack/x", "mod"); put("/tmp/t/mods/a/content/new", "n"); put("/tmp/t/mods/a/mod.ini", "platform=wiiu\n"); put("/tmp/t/game/Pack/x", "original");
  ModManager m{"/tmp/t", "/tmp/t/game", "wiiu"}; auto a = m.scan().at(0);
  assert(m.enable(a).empty() && get("/tmp/t/game/Pack/x") == "mod" && m.verify(a).empty());
  put("/tmp/t/game/new", "abime"); assert(!m.verify(a).empty());
  assert(m.disable(a).empty() && get("/tmp/t/game/Pack/x") == "original" && get("/tmp/t/game/new").empty());
  m.platform = "switch"; assert(!m.enable(m.scan().at(0)).empty()); puts("config + mods : OK");
}
