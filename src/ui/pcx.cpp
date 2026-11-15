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

#include "graphics/surface.h"

// gamemd 0x6BA580 PCX::BlitToSurface(RectangleStruct*, DSurface*, BSurface*, WORD)
bool PCX::BlitToSurface(RectangleStruct const * rect, Surface * dest, Surface * source, unsigned short key)
{
	unsigned char * const to = static_cast<unsigned char *>(dest->Lock(0, 0)); // slot 23
	if (to == nullptr) {
		return false;
	}
	unsigned short const * from = static_cast<unsigned short const *>(source->Lock(0, 0));
	if (from == nullptr) {
		dest->Unlock(); // slot 24
		return false;
	}
	// The rectangle's corner only; its size is read and dropped.
	int const x = rect->X;
	int const y = rect->Y;
	int const width = source->GetWidth();   // slot 31
	int const height = source->GetHeight(); // slot 32
	int const stride = dest->GetPitch() / 2; // slot 29; cdq, sub, sar: toward zero
	int const destWidth = dest->GetWidth();
	int const destHeight = dest->GetHeight();
	for (int row = 0; row < height; ++row) {
		for (int column = 0; column < width; ++column, ++from) {
			unsigned short const pixel = *from;
			if (pixel == key) {
				continue;
			}
			// Deliberate guard (see the header): only pixels inside `dest`.
			int const toX = x + column;
			int const toY = y + row;
			if (toX < 0 || toX >= destWidth || toY < 0 || toY >= destHeight) {
				continue;
			}
			unsigned short * const target = reinterpret_cast<unsigned short *>(to) + (toY * stride + toX);
			*target = pixel;
		}
	}
	dest->Unlock();
	source->Unlock();
	return true;
}
