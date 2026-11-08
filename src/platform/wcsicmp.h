#pragma once

#include "core/basicstructures.h"

// Platform shim, not a conversion: stands in for the C runtime's _wcsicmp
// (0x7DD0F8, ledger/library.tsv), which the session and string code call.
// Compares two 16-bit strings ignoring ASCII case (the runtime's fast path;
// its locale fold for other characters is not reproduced); negative, zero or
// positive like wcscmp.
inline int Platform_Wcsicmp(WideChar const * left, WideChar const * right)
{
	for (;; ++left, ++right) {
		int a = *left;
		int b = *right;
		if (a >= 'A' && a <= 'Z') {
			a += 'a' - 'A';
		}
		if (b >= 'A' && b <= 'Z') {
			b += 'a' - 'A';
		}
		if (a != b) {
			return a - b;
		}
		if (a == 0) {
			return 0;
		}
	}
}
