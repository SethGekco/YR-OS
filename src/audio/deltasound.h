#pragma once

// A delta sound decoder (wave 25a): hand-written assembly at 0x7C5BC0
// (cdecl, no source), read from the disassembly. Nothing in the executable
// calls it or holds its address; it is kept as the executable has it.
// Named by behavior (?): YRpp names none of this.
namespace DeltaSound {

// The step tables after the function's code (0x7C5D92: 4 steps for a
// 2-bit code; 0x7C5D96: 16 for a 4-bit one).
extern signed char const TwoBitSteps[4];   // 0x7C5D92
extern signed char const FourBitSteps[16]; // 0x7C5D96

// (?) 8-bit unsigned samples made at `dest` from the codes at `source`
// (0x7C5BC0), from a sample of 0x80, until `size` bytes are made; returns
// the count of source bytes read (0 for a null pointer or a size of 0 or
// less). Each code byte's top two bits say what follows, its low six bits
// n (a count of n + 1):
//   0: n + 1 bytes, each four 2-bit codes (low bits first), each sample
//      the last plus TwoBitSteps[code], held to 0 .. 0xFF;
//   1: n + 1 bytes, each two 4-bit codes (the low nibble first), stepped
//      by FourBitSteps the same way;
//   2 with bit 5 set: one sample, the last plus the low five bits taken
//      as signed (wrapping, not held);
//   2 without: n + 1 bytes copied as they are, the last of them the
//      sample after;
//   3: n + 1 copies of the last sample.
// A code's samples are written whole even past `size` (up to 256 bytes;
// FIX DeltaSoundBound, see DeltaSound::Decompress).
int Decompress(void const * source, void * dest, int size);

} // namespace DeltaSound
