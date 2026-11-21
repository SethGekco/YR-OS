#pragma once

#include "core/basicstructures.h"

// Platform shim, not a conversion: stands in for the C runtime's wcsstr
// (0x7CC682, ledger/library.tsv) on 16-bit strings (the host's wchar_t is
// 32 bits). The first place `needle` occurs in `text`, or null; an empty
// needle is found at `text`.
inline WideChar const * Platform_Wcsstr(WideChar const * text, WideChar const * needle)
{
	if (*needle == 0) {
		return text;
	}
	for (; *text != 0; ++text) {
		WideChar const * a = text;
		WideChar const * b = needle;
		while (*a != 0 && *a == *b) {
			++a;
			++b;
		}
		if (*b == 0) {
			return text;
		}
	}
	return nullptr;
}
