#pragma once

// (?) Reads one byte of every 4 KB page of a block (0x777160, `base` ECX,
// `size` EDX; no caller reaches it), as a stack probe or a pre-fault
// would. The executable starts from `base` plus its offset in its page
// (base + (base & 0xFFF): quirk kept, not rounded down), takes `size`
// less that offset rounded down to whole pages, and for each page offset
// from 0x10000 up to that size (none for 0x10000 or less) reads the
// signed byte there and the one 0x10000 below and sums them. Modelling:
// the executable leaves the sum in ECX and returns nothing; it is
// answered here for the tests. Wave 26 (w26b12); named by behavior.
int Touch_Pages(void const * base, int size);
