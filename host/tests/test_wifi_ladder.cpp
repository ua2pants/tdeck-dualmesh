// Host tests for the Wi-Fi connect ladder and saved rung (v3.2.4).
#include <cassert>
#include <cstdio>

#include "wifi_ladder.h"

using namespace dm::wifiladder;

int main() {
  assert(shouldAdvance(2) && shouldAdvance(15) && shouldAdvance(204) && shouldAdvance(202));
  assert(!shouldAdvance(201) && !shouldAdvance(0));

  Ladder l;
  l.begin(0);
  assert(l.rung() == 0);
  assert(l.advance() && l.rung() == 1);
  assert(l.advance() && l.rung() == 2);
  assert(l.advance() && l.rung() == 3);
  assert(l.advance() && l.rung() == 4);
  assert(!l.advance());

  l.begin(3);
  assert(l.rung() == 3);
  assert(l.advance() && l.rung() == 0);
  assert(l.advance() && l.rung() == 1);
  assert(l.advance() && l.rung() == 2);
  assert(l.advance() && l.rung() == 4);
  assert(!l.advance());

  assert(parseRung(nullptr) == 0);
  assert(parseRung("") == 0);
  assert(parseRung("4") == 4);
  assert(parseRung("2") == 2);
  assert(parseRung("9") == 0);
  assert(parseRung("1x") == 0);
  std::puts("test_wifi_ladder: all passed");
  return 0;
}
