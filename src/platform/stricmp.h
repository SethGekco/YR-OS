#pragma once

// Platform shim, not a conversion: stands in for the C runtime's _stricmp
// (0x7C8D20, ledger/library.tsv) that the type lookups call. Compares two
// strings ignoring ASCII case; negative, zero or positive like strcmp.
inline int Platform_Stricmp(char const * left, char const * right)
{
	for (;; ++left, ++right) {
		int a = static_cast<unsigned char>(*left);
		int b = static_cast<unsigned char>(*right);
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
