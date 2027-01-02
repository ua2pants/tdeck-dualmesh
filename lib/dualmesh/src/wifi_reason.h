// SPDX-License-Identifier: MIT
// T.A.S.K. Deck - Wi-Fi disconnect reason text (v3.2.3).
// Only AUTH_FAIL (202) is reported as a password/security problem. Handshake timeouts
// (15, 204) and AUTH_EXPIRE (2) are not called a wrong password.
#pragma once
#include <cstdint>
#include <cstdio>

namespace dm {
namespace wifireason {

inline const char* text(uint16_t r, bool associated) {
  switch (r) {
    case 202: return "Wrong password or security mismatch";
    case 15:
    case 204: return "Handshake timed out (check password / move closer)";
    case 2: return "Router rejected auth";
    case 201: return "The network was not found";
    case 203: return "The router refused association";
    case 205: return "The connection failed";
    case 17: return "The router refused (security settings)";
    case 23: return "Needs 802.1X login (not supported)";
    case 5: return "The router is full (too many devices)";
    case 4:
    case 200: return "No reply from the router";
    case 0: return associated ? "No IP address from the router (DHCP)" : "No reply (timeout)";
    default: return "Refused by the router";
  }
}

inline bool handshakeTimeout(uint16_t r) { return r == 15 || r == 204; }

// "text (reason N)". out should hold about 80 bytes.
inline void format(char* out, size_t n, uint16_t r, bool associated) {
  std::snprintf(out, n, "%s (reason %u)", text(r, associated), unsigned(r));
}

}  // namespace wifireason
}  // namespace dm
