// Host tests for the T-Deck keyboard symbol maps (v3.2.3).
#include <cassert>
#include <cstdio>

#include "kb_symbols.h"

using namespace dm::kbsym;

static char at(char key, bool sym, bool shift) {
  for (int c = 0; c < 5; ++c)
    for (int r = 0; r < 7; ++r)
      if (kKeys[c][r] == key) return map(c, r, sym, shift);
  return 0;
}

int main() {
  assert(at('q', false, false) == 'q');
  assert(at('q', false, true) == 'Q');
  assert(at('q', true, false) == '#');
  assert(at('a', true, false) == '*');
  assert(at('p', true, false) == '@');
  assert(at('$', false, false) == '$');

  bool seen[128] = {};
  for (int c = 0; c < 5; ++c) {
    for (int r = 0; r < 7; ++r) {
      for (int sym = 0; sym < 2; ++sym) {
        for (int shift = 0; shift < 2; ++shift) {
          const unsigned char ch = (unsigned char)map(c, r, sym, shift);
          if (ch >= 32 && ch < 127) seen[ch] = true;
        }
      }
    }
  }
  for (int ch = 32; ch < 127; ++ch) {
    if (!seen[ch]) {
      std::printf("missing printable ASCII %d '%c'\n", ch, ch);
      assert(false);
    }
  }
  assert(at('w', true, true) == '&');
  assert(at('q', true, true) == '%');
  std::puts("test_kb_symbols: all passed");
  return 0;
}
