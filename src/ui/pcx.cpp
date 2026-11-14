#include "ui/pcx.h"

PCX PCX::Instance;          // 0xAC4848
PCX::Entry PCX::LastFound;  // 0xB0B948

// gamemd 0x6BA140 PCX::GetSurface(const char*, BytePalette*)
BSurface * PCX::GetSurface(char const * name, BytePalette * palette)
{
	Wstring const key(name); // 0x7B4630
	// The function-local static is built on first use (only its surface
	// word stored; BytePalette has no constructor in the executable) and
	// its destructor registered (0x7C978A, atexit); here it is a class
	// static.
	LastFound.Surface = nullptr;
	// The bucket walk is inline (count +0x04, hash function +0x18, the
	// bucket mask from +0x0C, next node +0x308); keys compare with
	// Wstring::operator== (0x7B4780).
	Entry const * const found = Pictures.Find(key);
	if (found == nullptr) {
		return nullptr; // ~Wstring, 0x7B46F0
	}
	LastFound = *found; // rep movsd, 0xC1 words
	if (palette != nullptr) {
		*palette = LastFound.Palette; // rep movsd, 0xC0 words
	}
	return LastFound.Surface;
}
