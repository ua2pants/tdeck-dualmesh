// SPDX-License-Identifier: MIT
// T.A.S.K. Deck keyboard character maps (v3.2.3).
// Base layer and Sym layer follow LilyGo's keyboard firmware.
// Shift+Sym is a second symbol layer for printable ASCII that the Sym layer lacks.
#pragma once

namespace dm {
namespace kbsym {

// [column][row]. 0 = modifier or no character.
inline constexpr char kKeys[5][7] = {
    {'q', 'w', 0, 'a', 0, ' ', 0},
    {'e', 's', 'd', 'p', 'x', 'z', 0},
    {'r', 'g', 't', 0, 'v', 'c', 'f'},
    {'u', 'h', 'y', 0, 'b', 'n', 'j'},
    {'o', 'l', 'i', 0, '$', 'm', 'k'},
};

inline constexpr char kSymbols[5][7] = {
    {'#', '1', 0, '*', 0, 0, '0'},
    {'2', '4', '5', '@', '8', '7', 0},
    {'3', '/', '(', 0, '?', '9', '6'},
    {'_', ':', ')', 0, '!', ',', ';'},
    {'+', '"', '-', 0, 0, '.', '\''},
};

// Shift+Sym. 0 = use the normal Sym result.
// q %   w &   e ^   r =   t <   y >   u [   i ]   o {   p }   a |   s \   d ~   f `
inline constexpr char kShiftSymbols[5][7] = {
    {'%', '&', 0, '|', 0, 0, 0},
    {'^', '\\', '~', '}', 0, 0, 0},
    {'=', 0, '<', 0, 0, 0, '`'},
    {'[', 0, '>', 0, 0, 0, 0},
    {'{', 0, ']', 0, 0, 0, 0},
};

inline char map(int col, int row, bool sym, bool shift) {
  if (col < 0 || col > 4 || row < 0 || row > 6) return 0;
  if (sym && shift) {
    const char c = kShiftSymbols[col][row];
    if (c) return c;
  }
  char c = sym ? kSymbols[col][row] : kKeys[col][row];
  if (!c && sym) c = kKeys[col][row];
  if (shift && c >= 'a' && c <= 'z') c = char(c - 32);
  return c;
}

}  // namespace kbsym
}  // namespace dm
