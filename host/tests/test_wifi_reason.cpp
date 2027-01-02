// Host tests for Wi-Fi disconnect reason text (v3.2.3).
#include <cassert>
#include <cstdio>
#include <cstring>

#include "wifi_reason.h"

using namespace dm::wifireason;

int main() {
  assert(std::strcmp(text(202, false), "Wrong password or security mismatch") == 0);
  assert(std::strcmp(text(15, false), "Handshake timed out (check password / move closer)") == 0);
  assert(std::strcmp(text(204, false), "Handshake timed out (check password / move closer)") == 0);
  assert(std::strcmp(text(2, false), "Router rejected auth") == 0);
  assert(std::strstr(text(15, false), "Wrong password") == nullptr);
  assert(std::strstr(text(204, false), "Wrong password") == nullptr);
  assert(std::strstr(text(2, false), "Wrong password") == nullptr);
  assert(handshakeTimeout(15) && handshakeTimeout(204));
  assert(!handshakeTimeout(202) && !handshakeTimeout(2));
  char buf[80];
  format(buf, sizeof(buf), 202, false);
  assert(std::strcmp(buf, "Wrong password or security mismatch (reason 202)") == 0);
  format(buf, sizeof(buf), 204, false);
  assert(std::strstr(buf, "(reason 204)") != nullptr);
  std::puts("test_wifi_reason: all passed");
  return 0;
}
