#pragma once

// Replacement for the C runtime's _stricmp (gamemd 0x7C8D20, listed in
// ledger/library.tsv), which the game uses to compare INI names, string table
// labels and theme ids: a case-insensitive comparison that folds only A-Z (the
// "C" locale), returning the difference of the first pair of folded bytes
// that differs (so < 0, 0 or > 0). Not a conversion.
int Game_stricmp(char const * left, char const * right);
