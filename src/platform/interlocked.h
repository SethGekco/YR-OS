#pragma once

// Platform shim, not a conversion: kernel32's InterlockedIncrement and
// InterlockedDecrement (the executable's imports at 0x7E11C8 and
// 0x7E11CC), which its COM objects count their references with. They
// answer the new count. One thread uses the counts here, so a plain step
// is the same; tools/vc6/translate.py turns the calls back into the
// imports for byte matching.
inline long Platform_InterlockedIncrement(long * value)
{
	return ++*value;
}

inline long Platform_InterlockedDecrement(long * value)
{
	return --*value;
}
