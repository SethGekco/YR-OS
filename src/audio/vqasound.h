#pragma once

// The lower range's sound code the VQA library (movie/vqalibrary.h) calls
// around a movie's sound: two six-byte functions, both `mov eax, 1; ret`.
// VQA::Open calls the first after the sound opened, VQA::Close the second
// when the first was called; neither reads the answer. The ledger's names.
int Audio_Unknown4125F0();
int Audio_Unknown412600();
