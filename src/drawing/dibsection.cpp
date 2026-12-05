#include "drawing/dibsection.h"

#include "graphics/surface.h"
#include "platform/gdi.h"

#include <cstring>
#include <new>

// gamemd 0x4A69F0 DIBSectionClass::~DIBSectionClass() (?)
DIBSectionClass::~DIBSectionClass()
{
	if (Info != nullptr) {          // +0x04
		::operator delete(Info);    // 0x7C8B3D
	}
	if (Bitmap != nullptr) {        // +0x08
		Platform::Delete_Object(Bitmap); // DeleteObject; its answer not looked at
	}
	if (View != nullptr) {          // +0x20
		delete View;                // slot 0 with 1, the deleting destructor
	}
}

namespace {

void Put32(unsigned char * block, int offset, int value)
{
	std::memcpy(block + offset, &value, 4);
}

int Get32(unsigned char const * block, int offset)
{
	int value;
	std::memcpy(&value, block + offset, 4);
	return value;
}

void Put16(unsigned char * block, int offset, short value)
{
	std::memcpy(block + offset, &value, 2);
}

unsigned char FillPattern[16]; // 0x8A0150

} // namespace

// gamemd 0x4A6840 DIBSectionClass::DIBSectionClass(HWND, int, int, unsigned char const *) (?)
DIBSectionClass::DIBSectionClass(void * window, int width, int height, unsigned char const * palette)
	: Width(width), Height(height)
{
	unsigned char * const info = static_cast<unsigned char *>(::operator new(0x42C, std::nothrow)); // 0x7C8E17
	Info = info;
	if (info == nullptr) {
		Failed = true;
		return;
	}
	Put32(info, 0x00, 0x28);    // biSize
	Put32(info, 0x04, width);   // biWidth
	Put32(info, 0x08, -height); // biHeight: top-down
	Put16(info, 0x0C, 1);       // biPlanes
	Put16(info, 0x0E, 8);       // biBitCount
	Put32(info, 0x10, 0);       // biCompression
	Put32(info, 0x14, 0);       // biSizeImage
	Put32(info, 0x18, 0);       // biXPelsPerMeter
	Put32(info, 0x1C, 0);       // biYPelsPerMeter
	Put32(info, 0x20, 0x100);   // biClrUsed
	Put32(info, 0x24, 0x100);   // biClrImportant
	for (int i = 0; i < 0x100; ++i) {
		// The entry is i % 256 (signed), i itself here.
		unsigned char const * const rgb = palette + i * 3;
		unsigned char * const quad = info + 0x28 + i * 4;
		quad[0] = rgb[2];
		quad[1] = rgb[1];
		quad[2] = rgb[0];
		quad[3] = 0;
	}
	void * const dc = Platform::Get_DC(window);                         // 0x7E13A4
	Bitmap = Platform::Create_DIB_Section(dc, info, 0, &Bits, nullptr, 0); // 0x7E1058
	Platform::Release_DC(window, dc);                                   // 0x7E1464
	if (Bitmap == nullptr) {
		Failed = true;
		return;
	}
	Width = Get32(info, 0x04);
	int const headerHeight = Get32(info, 0x08);
	Height = headerHeight < 0 ? -headerHeight : headerHeight;
	int pitch = (Width + 3) & ~3;
	if (headerHeight > 0) {
		TopRow = static_cast<unsigned char *>(Bits) + (Height - 1) * Width;
		pitch = -pitch;
	} else {
		TopRow = Bits;
	}
	Pitch = pitch;
	int const rowBytes = pitch < 0 ? -pitch : pitch;
	// A BSurface (0x20 bytes; vtables 0x7E2104 then 0x7E2070) of rowBytes x
	// Height, one byte a pixel, over the section's pixels (Buffer 0x43AD00).
	View = new (std::nothrow) BSurface(rowBytes, Height, 1, Bits);
	if (View == nullptr) {
		Failed = true;
	}
}

// gamemd 0x4A6A20 DIBSectionClass::Clear(unsigned char) (?)
void DIBSectionClass::Clear(unsigned char color)
{
	if (Bits == nullptr) { // +0x0C
		return;
	}
	std::memset(Bits, color, static_cast<unsigned>(Height * Width)); // rep stosd / stosb; +0x14, +0x10
}

// gamemd 0x4A67E0 Make_Fill_Pattern(unsigned char) (?)
unsigned char * Make_Fill_Pattern(unsigned char value)
{
	std::memset(FillPattern, 0, 11);
	std::memset(FillPattern + 11, value, 5);
	return FillPattern;
}
