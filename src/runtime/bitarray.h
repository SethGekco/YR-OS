#pragma once

// (?) The bit-array helpers at 0x54A900-0x54AA28 (wave 21b, middle range):
// bit `bit` of an array of bytes is byte bit / 8, bit bit % 8 (both
// rounded toward zero, as the executable's signed division does). Named
// by behavior; each is a __fastcall in the executable (the array in ECX,
// the bit in EDX). Their callers are at 0x74BCB7-0x74BF73.
namespace BitArray {

// Bit `bit` of `array` set (`value` nonzero) or cleared. Quirk kept: for a
// negative bit the shift is the remainder's low five bits (so -1 shifts by
// 31 and the byte's mask is 0: nothing changes), in the byte bit / 8.
void Set(void * array, int bit, int value);

// Whether bit `bit` of `array` is set (the same byte and mask as Set).
bool Get(void const * array, int bit);

// The index of the first set bit of `array`: the zero bytes skipped (no
// bound: the array must hold a set bit), then the first set bit of that
// byte.
int First_Set(void const * array);

// The index of the first clear bit of `array`: the bytes of 0xFF skipped
// (no bound), then the first clear bit of that byte.
int First_Clear(void const * array);

} // namespace BitArray
