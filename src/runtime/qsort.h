#pragma once

#include <cstddef>

// The C runtime's qsort as linked into the executable (MSVC: median-of-three
// quicksort with an explicit stack and an insertion-style sort for runs of
// eight or fewer), converted faithfully because the order it leaves equal
// keys in is observable: the INI index sorts section and key hashes with it
// and then binary-searches them, so which of two colliding hashes is found
// depends on this exact algorithm. Converted from gamemd 0x7C8B48 with its
// helpers 0x7C8C9C and 0x7C8CEA (ledger/library.tsv: behavior matters).
void CRT_qsort(void * base, std::size_t count, std::size_t width,
	int (*compare)(void const *, void const *));
