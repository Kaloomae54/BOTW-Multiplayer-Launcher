#include "core.hpp"
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <cerrno>
#include <fcntl.h>
#include <netdb.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <unistd.h>
namespace bm {
// Protocole MBL : requête de 6144 octets, [type=1][mot de passe][zéros]
std::string buildPing(const std::string& pw) { std::string p(1, '\x01'); p += pw.substr(0, 255); p.resize(6144, '\0'); return p; }
namespace {
struct Json { const char* p; const char* e; bool ok = true;
  void ws() { while (p < e && strchr(" \r\n\t", *p)) ++p; }
  bool eat(char c) { ws(); if (p < e && *p == c) { ++p; return true; } return false; }
  std::string str() { std::string o; if (!eat('"')) { ok = false; return o; }
    while (p < e && *p != '"') { char c = *p++;
      if (c == '\\' && p < e) { c = *p++; if (c == 'n') c = ' '; else if (c == 'u') { p += (e - p >= 4) ? 4 : e - p; c = '?'; } }
      o += c; }
    if (!eat('"')) ok = false; return o; }
  // parcourt une valeur ; key = dernier nom de champ, parent = objet englobant
  void value(const std::string& key, const std::string& parent, Status& s, int depth) {
    ws(); if (p >= e || depth > 6) { ok = false; return; }
    if (*p == '{') { ++p; if (eat('}')) return;
      do { std::string k = str(); if (!eat(':')) ok = false; if (!ok) return; value(k, key, s, depth + 1); } while (ok && eat(','));
      if (!eat('}')) ok = false; return; }
    if (*p == '"') { std::string v = str();
      if (parent == "Names") { if (!v.empty()) s.players.push_back(v); }
      else if (key == "Description") s.description = v; else if (key == "GameMode") s.mode = v;
      return; }
    const char* b = p; while (p < e && !strchr(",}] ", *p)) ++p;
    std::string v(b, p); if (v.empty()) ok = false;
    if (key == "CorrectPassword") s.passwordOk = v == "true"; if (key == "PlayerLimit") s.limit = atoi(v.c_str()); }
};
}
bool parsePing(const std::string& j, Status& s) {
  if (j.find("\"CorrectPassword\"") == std::string::npos) return false;
  Json x{j.data(), j.data() + j.size()}; x.value("", "", s, 0); return x.ok;
}
static bool wait(int fd, bool write, int ms) {
  if (ms <= 0) return false;
  fd_set set; FD_ZERO(&set); FD_SET(fd, &set); timeval tv{}; tv.tv_sec = ms / 1000; tv.tv_usec = (ms % 1000) * 1000;
  return select(fd + 1, write ? nullptr : &set, write ? &set : nullptr, nullptr, &tv) > 0;
}
Status ping(const Server& sv, int timeout) {
  Status s; auto start = std::chrono::steady_clock::now();
  auto elapsed = [&] { return (int)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count(); };
  addrinfo hints{}, *res = nullptr; hints.ai_family = AF_INET; hints.ai_socktype = SOCK_STREAM;
  if (getaddrinfo(sv.host.c_str(), std::to_string(sv.port).c_str(), &hints, &res) || !res) { s.message = "Adresse introuvable"; return s; }
  int fd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
  if (fd < 0) { freeaddrinfo(res); s.message = "Réseau indisponible"; return s; }
  fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
  int rc = connect(fd, res->ai_addr, res->ai_addrlen); freeaddrinfo(res);
  if (rc < 0) {
    if (errno != EINPROGRESS) s.message = "Connexion refusée";
    else if (!wait(fd, true, timeout)) s.message = "Délai de connexion dépassé";
    else { int err = 0; socklen_t n = sizeof err; getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &n); if (err) s.message = "Connexion refusée"; }
  }
  std::string out = buildPing(sv.password), in; size_t sent = 0;
  while (s.message.empty() && sent < out.size()) {
    if (!wait(fd, true, timeout - elapsed())) { s.message = "Délai d'envoi dépassé"; break; }
    int n = send(fd, out.data() + sent, out.size() - sent, 0);
    if (n <= 0) s.message = "Connexion interrompue"; else sent += n;
  }
  while (s.message.empty() && in.size() < 65536) {     // le serveur ferme après sa réponse
    if (!wait(fd, false, timeout - elapsed())) break;
    char buf[2048]; int n = recv(fd, buf, sizeof buf, 0); if (n <= 0) break; in.append(buf, n);
  }
  close(fd); s.ms = elapsed();
  if (!s.message.empty()) return s;
  if (!parsePing(in, s)) { s = Status(); s.message = in.empty() ? "Aucune réponse du serveur" : "Réponse incompatible (pas un serveur MBL ?)"; return s; }
  s.online = true; s.message = s.passwordOk ? "En ligne" : "Mot de passe refusé"; return s;
}
}
