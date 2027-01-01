#pragma once
#include <string>
#include <vector>
namespace bm {
struct Profile { std::string name; int server = -1; };
struct Server { std::string name, host, password; int port = 5050; bool favorite = false; long used = 0; };
struct Config {
  std::vector<Profile> profiles{{"Link"}}; std::vector<Server> servers;
  int profile = 0, server = -1, timeoutMs = 4000, region = 2;
  bool load(const std::string& path); bool save(const std::string& path) const;
};
bool validName(const std::string&);            // 1..18 ASCII, limite de l'écran d'origine
struct Status { bool online = false, passwordOk = false; std::string message, description, mode; std::vector<std::string> players; int limit = 0, ms = 0; };
std::string buildPing(const std::string& password);
bool parsePing(const std::string& json, Status&);
Status ping(const Server&, int timeoutMs);
struct Mod { std::string id, name, description, version, platform, depends; bool required = false, compatible = false, enabled = false; };
struct ModManager {
  std::string base, target, platform;          // base: données du launcher ; target: dossier lu par le jeu
  std::vector<Mod> scan() const;
  std::string enable(const Mod&); std::string disable(const Mod&); std::string verify(const Mod&) const;  // "" = OK
};
void makeDirs(const std::string&);
}
