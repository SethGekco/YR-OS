#pragma once

class Surface;

// (?) A GDI DIB section with a surface over its pixels (0x24 bytes), named
// by behavior; YRpp does not declare it. Its constructor (0x4A6840, a
// __thiscall of four arguments, not in the ledger) allocates a
// BITMAPINFO of 0x42C bytes (a 0x28-byte header of `width` x -`height`,
// one plane, 8 bits, 256 colours from a palette of RGB triplets),
// creates the section (CreateDIBSection, on a device context it gets
// and releases), records its size, top row and signed pitch, and wraps the
// bits in a BSurface (0x20 bytes, an external buffer); a failure sets
// Failed. Nothing in the executable constructs one (the constructor and
// the destructor have no callers).
class DIBSectionClass
{
public:
	DIBSectionClass() = default;

	// (?) 0x4A6840: the fields cleared (Width and Height `width` and
	// `height`), the BITMAPINFO made (its palette from `palette`, 256 RGB
	// triplets, stored blue, green, red), the section created on `window`'s
	// device context, then the size, top row, pitch and surface; Failed
	// when the info, the section or the surface cannot be had. The top row
	// of a bottom-up section is Bits + (Height - 1) * Width (rows of Width
	// bytes, not of the pitch: quirk kept; the header asks for a top-down
	// one, so it is Bits). Named by behavior.
	DIBSectionClass(void * window, int width, int height, unsigned char const * palette);

	// (?) 0x4A6A20: Width x Height bytes of the pixels (the rows' padding
	// not counted) set to `color`; nothing without pixels. Named by
	// behavior.
	void Clear(unsigned char color);

	// (?) 0x4A69F0: the BITMAPINFO freed (operator delete), the section
	// deleted (DeleteObject, 0x7E10AC) and the surface deleted (its
	// deleting destructor, slot 0), each only when there is one. The
	// pointers are left as they were. Named by behavior.
	~DIBSectionClass();

	bool Failed = false;           // +0x00 (?) set when the info, the section or the surface could not be made
	void * Info = nullptr;         // +0x04 (?) the BITMAPINFO (0x42C bytes)
	void * Bitmap = nullptr;       // +0x08 (?) the HBITMAP of the section
	void * Bits = nullptr;         // +0x0C (?) the section's pixels
	int Width = 0;                 // +0x10 (?)
	int Height = 0;                // +0x14 (?) the header's height made positive
	void * TopRow = nullptr;       // +0x18 (?) the top row's address
	int Pitch = 0;                 // +0x1C (?) bytes from one row to the next down (negative for a bottom-up DIB)
	Surface * View = nullptr;      // +0x20 (?) a BSurface over Bits
};

// (?) A 16-byte pattern kept at 0x8A0150: eleven zero bytes, then `value`
// five times; answers its address. A __fastcall (the byte in CL). No
// caller in the executable (laid out after Scheme_Text_Print_Wide). Named
// by behavior.
unsigned char * Make_Fill_Pattern(unsigned char value);
