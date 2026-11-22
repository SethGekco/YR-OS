#pragma once

// The C runtime's random numbers as linked into the executable (MSVC's
// rand and srand), converted because their sequence is observable: the
// glints of water and ore (PixelFXClass::Reset) take their place, jitter,
// rate and wait from it, and the skirmish setup (0x5B82F0) and the save
// dialog (0x558DD0) seed or draw from it (ledger/library.tsv: behavior
// matters). The executable keeps the state per thread (ptd->_holdrand,
// +0x14 of the thread's data, 1 when the thread starts); one state for
// each host thread here.

// srand (0x7CB49D): the state becomes `seed`.
void CRT_srand(unsigned seed);

// rand (0x7CB4AA): state = state * 0x343FD + 0x269EC3 (modulo
// 2^32); the answer is bits 16 to 30 of the new state (0 to 0x7FFF).
int CRT_rand();
