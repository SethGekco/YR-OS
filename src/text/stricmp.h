#pragma once

#include <cstddef>

// Replacement for the C runtime's _stricmp (gamemd 0x7C8D20, listed in
// ledger/library.tsv), which the game uses to compare INI names, string table
// labels and theme ids: a case-insensitive comparison that folds only A-Z (the
// "C" locale), returning the difference of the first pair of folded bytes
// that differs (so < 0, 0 or > 0). Not a conversion.
int Game_stricmp(char const * left, char const * right);

// Replacement for the C runtime's _strnicmp (gamemd 0x7CD680,
// ledger/library.tsv): Game_stricmp over at most `count` characters (0
// for a count of 0). Not a conversion.
int Game_strnicmp(char const * left, char const * right, std::size_t count);
