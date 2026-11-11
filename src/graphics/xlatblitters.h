#pragma once

#include "drawing/drawing.h"
#include "graphics/abuffer.h"
#include "graphics/blitters.h"
#include "graphics/zbuffer.h"
#include "lighting/alphalightingremapclass.h"

// The pixel-run blitters that draw through a palette table (YRpp
// Blitters/BlitPlainXlat.h and its neighbours give the class and member
// names): the source is always a run of bytes, the destination a run of
// T pixels. Every class has the five slots of Blitter (graphics/blitters.h)
// and the same three forwarders: Copy_Tinted, Move and Move_Tinted call
// slot 1 with their first seven words and a zero warp (byte for byte the
// same code in every class). The constructors are inline in the code that
// makes the blitters and only store their arguments.
//
// Declared here: the table blitters without depth test, with and without
// the alpha buffer, and behind them the ones that read or write the depth
// buffer without the alpha buffer (the ...ZRead, ...ZReadWarp and
// ...ZReadWrite classes, 0x492A10 to 0x493C90), and last the ones that do
// both (the ...AlphaZRead... classes, 0x494B60 to 0x496070).
// ZBuffer::Instance (0x887644) and ZBuffer::AdjustPointer, which the depth
// blitters read, are declared in graphics/zbuffer.h.

// The row of the alpha table for the brightness word of a call (`alvl`):
// nothing below zero, times 261, divided by 2048, 254 at most. Inline at
// the head of every alpha blitter's slot 1. The executable multiplies in
// 32 bits, so from a brightness of 8,227,907 on the product can come out
// negative, which reads before the table; row 0 here.
inline int Blitter_Alpha_Row(int alvl)
{
	unsigned const level = alvl > 0 ? static_cast<unsigned>(alvl) : 0u;
	int row = static_cast<int>(level * 0x105u) >> 11;
	if (row > 0xFE) {
		row = 0xFE;
	}
	if (row < 0) {
		row = 0;
	}
	return row;
}

// The lighting level of an alpha word in that row: Table[row][alpha], the
// level in the high byte. The executable indexes the row with the whole
// 16-bit word, so a word above 0xFF reads on into the following rows (the
// same words here) and, past the last row, whatever follows the table (0
// here).
inline unsigned Blitter_Alpha_Level(AlphaLightingRemapClass const * remapper, int row, unsigned short alpha)
{
	unsigned const index = static_cast<unsigned>(row) * 256u + alpha;
	if (index >= 256u * 256u) {
		return 0;
	}
	return remapper->Table[index >> 8][index & 0xFFu];
}

// Copies every pixel of the run through a palette table: the source byte
// indexes PaletteData. Vtables: unsigned char at 0x7E5B70, unsigned short at
// 0x7E5A38.
template <typename T>
class BlitPlainXlat final : public Blitter
{
public:
	explicit BlitPlainXlat(T * data) : PaletteData(data) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x499CE0 BlitPlainXlat<unsigned char>::~BlitPlainXlat() (deleting)
	// gamemd 0x499F20 BlitPlainXlat<unsigned short>::~BlitPlainXlat() (deleting)
	~BlitPlainXlat() override {}

	// Runs for len > 0.
	// gamemd 0x4913F0 BlitPlainXlat<unsigned char>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	// gamemd 0x4924C0 BlitPlainXlat<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)zval; (void)zbuf; (void)abuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			out[i] = PaletteData[src[i]];
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x491460 BlitPlainXlat<unsigned char>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	// gamemd 0x492530 BlitPlainXlat<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x491430 BlitPlainXlat<unsigned char>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	// gamemd 0x492500 BlitPlainXlat<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x491490 BlitPlainXlat<unsigned char>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	// gamemd 0x492560 BlitPlainXlat<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData; // +0x04  the pixel of each source byte
};

// The same through a palette table, leaving the destination where the source
// byte is zero (transparent). Vtables: unsigned char at 0x7E5B58, unsigned
// short at 0x7E5A20.
template <typename T>
class BlitTransXlat final : public Blitter
{
public:
	explicit BlitTransXlat(T * data) : PaletteData(data) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x499D00 BlitTransXlat<unsigned char>::~BlitTransXlat() (deleting)
	// gamemd 0x499CA0 BlitTransXlat<unsigned short>::~BlitTransXlat() (deleting)
	~BlitTransXlat() override {}

	// The unsigned char loop runs for len > 0. The unsigned short loop
	// counts len down to zero without that test, so a negative len walks
	// four gigabytes there; nothing is copied for one here.
	// gamemd 0x4914C0 BlitTransXlat<unsigned char>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	// gamemd 0x4912B0 BlitTransXlat<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)zval; (void)zbuf; (void)abuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (src[i] != 0) {
				out[i] = PaletteData[src[i]];
			}
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x491530 BlitTransXlat<unsigned char>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	// gamemd 0x491330 BlitTransXlat<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x491500 BlitTransXlat<unsigned char>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	// gamemd 0x491300 BlitTransXlat<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x491560 BlitTransXlat<unsigned char>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	// gamemd 0x491360 BlitTransXlat<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData; // +0x04
};

// Transparent copy through two tables: the source byte goes through the byte
// table Remap points at (a pointer to the pointer, so that the owner can
// switch tables), and the result indexes PaletteData. Vtables: unsigned char
// at 0x7E5B40, unsigned short at 0x7E5A08.
template <typename T>
class BlitTransZRemapXlat final : public Blitter
{
public:
	BlitTransZRemapXlat(unsigned char ** remap, T * data) : Remap(remap), PaletteData(data) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x499D20 BlitTransZRemapXlat<unsigned char>::~BlitTransZRemapXlat() (deleting)
	// gamemd 0x499F40 BlitTransZRemapXlat<unsigned short>::~BlitTransZRemapXlat() (deleting)
	~BlitTransZRemapXlat() override {}

	// The table pointer is fetched once, before the length is looked at
	// (so Remap must point at something even for an empty run).
	// gamemd 0x491590 BlitTransZRemapXlat<unsigned char>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	// gamemd 0x492590 BlitTransZRemapXlat<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)zval; (void)zbuf; (void)abuf; (void)alvl; (void)warp;
		unsigned char const * const remap = *Remap;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (src[i] != 0) {
				out[i] = PaletteData[remap[src[i]]];
			}
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x491610 BlitTransZRemapXlat<unsigned char>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	// gamemd 0x492610 BlitTransZRemapXlat<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x4915E0 BlitTransZRemapXlat<unsigned char>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	// gamemd 0x4925E0 BlitTransZRemapXlat<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x491640 BlitTransZRemapXlat<unsigned char>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	// gamemd 0x492640 BlitTransZRemapXlat<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	unsigned char ** Remap; // +0x04  where the byte table's address is kept
	T * PaletteData;        // +0x08
};

// Where the source byte is not zero, the destination pixel is replaced by its
// own entry in RemapDest (the source only says where). Only the unsigned char
// class exists in the executable. Vtable: unsigned char at 0x7E5B28.
template <typename T>
class BlitTransRemapDest final : public Blitter
{
public:
	explicit BlitTransRemapDest(T * data) : RemapDest(data) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x499D40 BlitTransRemapDest<unsigned char>::~BlitTransRemapDest() (deleting)
	~BlitTransRemapDest() override {}

	// Runs for len > 0.
	// gamemd 0x491670 BlitTransRemapDest<unsigned char>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)zval; (void)zbuf; (void)abuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (src[i] != 0) {
				out[i] = RemapDest[out[i]];
			}
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x4916E0 BlitTransRemapDest<unsigned char>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x4916B0 BlitTransRemapDest<unsigned char>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x491710 BlitTransRemapDest<unsigned char>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * RemapDest; // +0x04  indexed by the destination pixel
};

// Transparent copy through two tables held directly: RemapData by the source
// byte, then PaletteData by that. Only the unsigned char class exists in the
// executable. Vtable: unsigned char at 0x7E5B10.
template <typename T>
class BlitTransRemapXlat final : public Blitter
{
public:
	BlitTransRemapXlat(T * remap, T * palette) : RemapData(remap), PaletteData(palette) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x499D60 BlitTransRemapXlat<unsigned char>::~BlitTransRemapXlat() (deleting)
	~BlitTransRemapXlat() override {}

	// Runs for len > 0.
	// gamemd 0x491740 BlitTransRemapXlat<unsigned char>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)zval; (void)zbuf; (void)abuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (src[i] != 0) {
				out[i] = PaletteData[RemapData[src[i]]];
			}
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x4917C0 BlitTransRemapXlat<unsigned char>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x491790 BlitTransRemapXlat<unsigned char>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x4917F0 BlitTransRemapXlat<unsigned char>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * RemapData;   // +0x04
	T * PaletteData; // +0x08
};

// Where the source byte is not zero, the destination pixel is halved: shifted
// right one bit and masked with Mask, which clears the bit each colour
// component took from its neighbour. Only the unsigned short class exists in
// the executable (so do all the classes below). Vtable: unsigned short at
// 0x7E59F0.
template <typename T>
class BlitTransDarken final : public Blitter
{
public:
	explicit BlitTransDarken(unsigned short mask) : Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x499F60 BlitTransDarken<unsigned short>::~BlitTransDarken() (deleting)
	~BlitTransDarken() override {}

	// Runs for len > 0.
	// gamemd 0x492670 BlitTransDarken<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)zval; (void)zbuf; (void)abuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (src[i] != 0) {
				out[i] = static_cast<T>((out[i] >> 1) & Mask);
			}
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x4926E0 BlitTransDarken<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x4926B0 BlitTransDarken<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x492710 BlitTransDarken<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	unsigned short Mask; // +0x04
};

// Transparent copy that lets three quarters of the destination show through:
// a quarter of the palette colour plus three quarters of the pixel
// underneath, each quarter being the pixel shifted right two bits and masked.
// Vtable: unsigned short at 0x7E59D8.
template <typename T>
class BlitTransLucent75 final : public Blitter
{
public:
	BlitTransLucent75(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x499F80 BlitTransLucent75<unsigned short>::~BlitTransLucent75() (deleting)
	~BlitTransLucent75() override {}

	// Runs for len > 0. The sum is cut to the pixel's 16 bits.
	// gamemd 0x492740 BlitTransLucent75<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)zval; (void)zbuf; (void)abuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (src[i] != 0) {
				unsigned const color = static_cast<unsigned>(PaletteData[src[i]] >> 2) & Mask;
				unsigned const under = static_cast<unsigned>(out[i] >> 2) & Mask;
				out[i] = static_cast<T>(color + under * 3);
			}
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x4927D0 BlitTransLucent75<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x4927A0 BlitTransLucent75<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x492800 BlitTransLucent75<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08  clears the two bits each component took from its neighbour
};

// Transparent copy that mixes half and half: the palette colour and the pixel
// underneath, each shifted right one bit and masked. Vtable: unsigned short
// at 0x7E59C0.
template <typename T>
class BlitTransLucent50 final : public Blitter
{
public:
	BlitTransLucent50(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x499FA0 BlitTransLucent50<unsigned short>::~BlitTransLucent50() (deleting)
	~BlitTransLucent50() override {}

	// Quirk kept: this loop tests its count at the bottom only (`dec`,
	// `jg`), so one pixel is handled even when len is zero or negative.
	// gamemd 0x492830 BlitTransLucent50<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)zval; (void)zbuf; (void)abuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		do {
			if (*src != 0) {
				unsigned const color = static_cast<unsigned>(PaletteData[*src] >> 1) & Mask;
				unsigned const under = static_cast<unsigned>(*out >> 1) & Mask;
				*out = static_cast<T>(color + under);
			}
			++src;
			++out;
		} while (--len > 0);
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x4928C0 BlitTransLucent50<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x492890 BlitTransLucent50<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x4928F0 BlitTransLucent50<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08  clears the bit each component took from its neighbour
};

// Transparent copy that lets a quarter of the destination show through: three
// quarters of the palette colour plus a quarter of the pixel underneath.
// Vtable: unsigned short at 0x7E59A8.
template <typename T>
class BlitTransLucent25 final : public Blitter
{
public:
	BlitTransLucent25(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x499FC0 BlitTransLucent25<unsigned short>::~BlitTransLucent25() (deleting)
	~BlitTransLucent25() override {}

	// Runs for len > 0. The sum is cut to the pixel's 16 bits.
	// gamemd 0x492920 BlitTransLucent25<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)zval; (void)zbuf; (void)abuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (src[i] != 0) {
				unsigned const color = static_cast<unsigned>(PaletteData[src[i]] >> 2) & Mask;
				unsigned const under = static_cast<unsigned>(out[i] >> 2) & Mask;
				out[i] = static_cast<T>(color * 3 + under);
			}
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x4929B0 BlitTransLucent25<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x492980 BlitTransLucent25<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x4929E0 BlitTransLucent25<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08  as in BlitTransLucent75
};

// Copies every pixel through the palette table of its lighting level: the
// alpha buffer's word for the pixel, looked up in the alpha table's row for
// the run's brightness (Blitter_Alpha_Row), gives the level in its high byte;
// or-ed with the source byte it indexes PaletteData (one row of 256 pixels
// per level). Vtable: unsigned short at 0x7E57F8.
template <typename T>
class BlitPlainXlatAlpha final : public Blitter
{
public:
	BlitPlainXlatAlpha(T * data, AlphaLightingRemapClass * remapper) : PaletteData(data), AlphaRemapper(remapper) {}

	// The deleting destructor: gives the alpha table back
	// (AlphaLightingRemapClass::Release, 0x420270) and clears the pointer,
	// then restores the base vtable and frees on flag 1.
	// gamemd 0x49A200 BlitPlainXlatAlpha<unsigned short>::~BlitPlainXlatAlpha() (deleting)
	~BlitPlainXlatAlpha() override 
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// Runs for len > 0. `abuf` walks the alpha buffer's ring one word per
	// pixel (ABuffer::AdjustPointer).
	// gamemd 0x493CC0 BlitPlainXlatAlpha<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)zval; (void)zbuf; (void)warp;
		int const row = Blitter_Alpha_Row(alvl);
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			out[i] = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, *abuf) | src[i]];
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x493D90 BlitPlainXlatAlpha<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x493D60 BlitPlainXlatAlpha<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x493DC0 BlitPlainXlatAlpha<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;                         // +0x04  [level][source byte]
	AlphaLightingRemapClass * AlphaRemapper; // +0x08  one reference held
};

// The same, leaving the destination where the source byte is zero. Vtable:
// unsigned short at 0x7E57E0.
template <typename T>
class BlitTransXlatAlpha final : public Blitter
{
public:
	BlitTransXlatAlpha(T * data, AlphaLightingRemapClass * remapper) : PaletteData(data), AlphaRemapper(remapper) {}

	// The deleting destructor: gives the alpha table back
	// (AlphaLightingRemapClass::Release, 0x420270) and clears the pointer,
	// then restores the base vtable and frees on flag 1.
	// gamemd 0x49A240 BlitTransXlatAlpha<unsigned short>::~BlitTransXlatAlpha() (deleting)
	~BlitTransXlatAlpha() override 
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// Runs for len > 0. `abuf` walks the alpha buffer's ring one word per
	// pixel (ABuffer::AdjustPointer);
	// the alpha word of a transparent pixel is not read.
	// gamemd 0x493DF0 BlitTransXlatAlpha<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)zval; (void)zbuf; (void)warp;
		int const row = Blitter_Alpha_Row(alvl);
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (src[i] != 0) {
				out[i] = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, *abuf) | src[i]];
			}
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x493ED0 BlitTransXlatAlpha<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x493EA0 BlitTransXlatAlpha<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x493F00 BlitTransXlatAlpha<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;                         // +0x04
	AlphaLightingRemapClass * AlphaRemapper; // +0x08
};

// Transparent, lit copy whose source byte first goes through the byte table
// Remap points at. Vtable: unsigned short at 0x7E57C8.
template <typename T>
class BlitTransZRemapXlatAlpha final : public Blitter
{
public:
	BlitTransZRemapXlatAlpha(unsigned char ** remap, T * data, AlphaLightingRemapClass * remapper)
		: Remap(remap), PaletteData(data), AlphaRemapper(remapper) {}

	// The deleting destructor: gives the alpha table back
	// (AlphaLightingRemapClass::Release, 0x420270) and clears the pointer,
	// then restores the base vtable and frees on flag 1.
	// gamemd 0x49A280 BlitTransZRemapXlatAlpha<unsigned short>::~BlitTransZRemapXlatAlpha() (deleting)
	~BlitTransZRemapXlatAlpha() override 
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// Runs for len > 0. `abuf` walks the alpha buffer's ring one word per
	// pixel (ABuffer::AdjustPointer). The
	// byte table's address is fetched once, before the length is looked at.
	// gamemd 0x493F30 BlitTransZRemapXlatAlpha<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)zval; (void)zbuf; (void)warp;
		unsigned char const * const remap = *Remap;
		int const row = Blitter_Alpha_Row(alvl);
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (src[i] != 0) {
				out[i] = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, *abuf) | remap[src[i]]];
			}
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x494020 BlitTransZRemapXlatAlpha<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x493FF0 BlitTransZRemapXlatAlpha<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x494050 BlitTransZRemapXlatAlpha<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	unsigned char ** Remap;                  // +0x04
	T * PaletteData;                         // +0x08
	AlphaLightingRemapClass * AlphaRemapper; // +0x0C
};

// BlitTransLucent75 with the lit palette colour of BlitTransXlatAlpha: a
// quarter of it plus three quarters of the pixel underneath. Vtable: unsigned
// short at 0x7E57B0.
template <typename T>
class BlitTransLucent75Alpha final : public Blitter
{
public:
	BlitTransLucent75Alpha(T * data, AlphaLightingRemapClass * remapper, unsigned short mask)
		: PaletteData(data), AlphaRemapper(remapper), Mask(mask) {}

	// The deleting destructor: gives the alpha table back
	// (AlphaLightingRemapClass::Release, 0x420270) and clears the pointer,
	// then restores the base vtable and frees on flag 1.
	// gamemd 0x49A2C0 BlitTransLucent75Alpha<unsigned short>::~BlitTransLucent75Alpha() (deleting)
	~BlitTransLucent75Alpha() override 
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// Runs for len > 0. `abuf` walks the alpha buffer's ring one word per
	// pixel (ABuffer::AdjustPointer).
	// gamemd 0x494080 BlitTransLucent75Alpha<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)zval; (void)zbuf; (void)warp;
		int const row = Blitter_Alpha_Row(alvl);
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (src[i] != 0) {
				T const lit = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, *abuf) | src[i]];
				unsigned const color = static_cast<unsigned>(lit >> 2) & Mask;
				unsigned const under = static_cast<unsigned>(out[i] >> 2) & Mask;
				out[i] = static_cast<T>(color + under * 3);
			}
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x494180 BlitTransLucent75Alpha<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x494150 BlitTransLucent75Alpha<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x4941B0 BlitTransLucent75Alpha<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;                         // +0x04
	AlphaLightingRemapClass * AlphaRemapper; // +0x08
	unsigned short Mask;                     // +0x0C
};

// Half the lit palette colour plus half the pixel underneath. (Unlike
// BlitTransLucent50 this loop tests len before it starts.) Vtable: unsigned
// short at 0x7E5798.
template <typename T>
class BlitTransLucent50Alpha final : public Blitter
{
public:
	BlitTransLucent50Alpha(T * data, AlphaLightingRemapClass * remapper, unsigned short mask)
		: PaletteData(data), AlphaRemapper(remapper), Mask(mask) {}

	// The deleting destructor: gives the alpha table back
	// (AlphaLightingRemapClass::Release, 0x420270) and clears the pointer,
	// then restores the base vtable and frees on flag 1.
	// gamemd 0x49A300 BlitTransLucent50Alpha<unsigned short>::~BlitTransLucent50Alpha() (deleting)
	~BlitTransLucent50Alpha() override 
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// Runs for len > 0. `abuf` walks the alpha buffer's ring one word per
	// pixel (ABuffer::AdjustPointer).
	// gamemd 0x4941E0 BlitTransLucent50Alpha<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)zval; (void)zbuf; (void)warp;
		int const row = Blitter_Alpha_Row(alvl);
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (src[i] != 0) {
				T const lit = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, *abuf) | src[i]];
				unsigned const color = static_cast<unsigned>(lit >> 1) & Mask;
				unsigned const under = static_cast<unsigned>(out[i] >> 1) & Mask;
				out[i] = static_cast<T>(color + under);
			}
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x4942D0 BlitTransLucent50Alpha<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x4942A0 BlitTransLucent50Alpha<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x494300 BlitTransLucent50Alpha<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;                         // +0x04
	AlphaLightingRemapClass * AlphaRemapper; // +0x08
	unsigned short Mask;                     // +0x0C
};

// Three quarters of the lit palette colour plus a quarter of the pixel
// underneath. Vtable: unsigned short at 0x7E5780.
template <typename T>
class BlitTransLucent25Alpha final : public Blitter
{
public:
	BlitTransLucent25Alpha(T * data, AlphaLightingRemapClass * remapper, unsigned short mask)
		: PaletteData(data), AlphaRemapper(remapper), Mask(mask) {}

	// The deleting destructor: gives the alpha table back
	// (AlphaLightingRemapClass::Release, 0x420270) and clears the pointer,
	// then restores the base vtable and frees on flag 1.
	// gamemd 0x49A340 BlitTransLucent25Alpha<unsigned short>::~BlitTransLucent25Alpha() (deleting)
	~BlitTransLucent25Alpha() override 
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// Runs for len > 0. `abuf` walks the alpha buffer's ring one word per
	// pixel (ABuffer::AdjustPointer).
	// gamemd 0x494330 BlitTransLucent25Alpha<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)zval; (void)zbuf; (void)warp;
		int const row = Blitter_Alpha_Row(alvl);
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (src[i] != 0) {
				T const lit = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, *abuf) | src[i]];
				unsigned const color = static_cast<unsigned>(lit >> 2) & Mask;
				unsigned const under = static_cast<unsigned>(out[i] >> 2) & Mask;
				out[i] = static_cast<T>(color * 3 + under);
			}
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x494430 BlitTransLucent25Alpha<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x494400 BlitTransLucent25Alpha<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x494460 BlitTransLucent25Alpha<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;                         // +0x04
	AlphaLightingRemapClass * AlphaRemapper; // +0x08
	unsigned short Mask;                     // +0x0C
};

// Writes the alpha buffer, not the picture: where the source byte is not
// zero, the alpha word becomes the byte plus the fourth word of the call (the
// `zval` place), capped at 0xFF. The class has no fields; `dst` is not read.
// Vtable: unsigned short at 0x7E5768.
template <typename T>
class BlitTransXlatWriteAlpha final : public Blitter
{
public:
	BlitTransXlatWriteAlpha() = default;

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A380 BlitTransXlatWriteAlpha<unsigned short>::~BlitTransXlatWriteAlpha() (deleting)
	~BlitTransXlatWriteAlpha() override {}

	// Runs for len > 0. The cap is a signed compare (0xFF and above become
	// 0xFF); a negative sum is stored as it is, cut to 16 bits.
	// gamemd 0x494490 BlitTransXlatWriteAlpha<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)dst; (void)zbuf; (void)alvl; (void)warp;
		for (int i = 0; i < len; ++i) {
			if (src[i] != 0) {
				int value = static_cast<int>(static_cast<unsigned>(src[i]) + static_cast<unsigned>(zval));
				if (value >= 0xFF) {
					value = 0xFF;
				}
				*abuf = static_cast<unsigned short>(value);
			}
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x494530 BlitTransXlatWriteAlpha<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x494500 BlitTransXlatWriteAlpha<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x494560 BlitTransXlatWriteAlpha<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}
};

// The same with the source byte multiplied by the seventh word of the call
// (the `alvl` place) before the fourth is added. Vtable: unsigned short at
// 0x7E5750.
template <typename T>
class BlitTransXlatMultWriteAlpha final : public Blitter
{
public:
	BlitTransXlatMultWriteAlpha() = default;

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A3A0 BlitTransXlatMultWriteAlpha<unsigned short>::~BlitTransXlatMultWriteAlpha() (deleting)
	~BlitTransXlatMultWriteAlpha() override {}

	// Runs for len > 0. 32-bit arithmetic, capped as above.
	// gamemd 0x494590 BlitTransXlatMultWriteAlpha<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)dst; (void)zbuf; (void)warp;
		for (int i = 0; i < len; ++i) {
			if (src[i] != 0) {
				int value = static_cast<int>(static_cast<unsigned>(src[i]) * static_cast<unsigned>(alvl)
					+ static_cast<unsigned>(zval));
				if (value >= 0xFF) {
					value = 0xFF;
				}
				*abuf = static_cast<unsigned short>(value);
			}
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x494630 BlitTransXlatMultWriteAlpha<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x494600 BlitTransXlatMultWriteAlpha<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x494660 BlitTransXlatMultWriteAlpha<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}
};

// Despite its name this one reads the alpha buffer: where the source byte is
// not zero, the palette colour is mixed into the destination pixel by the
// alpha word, component by component, with the display's colour shifts
// (Drawing::RedShiftLeft and the others). Vtable: unsigned short at 0x7E5738.
template <typename T>
class BlitTranslucentWriteAlpha final : public Blitter
{
public:
	explicit BlitTranslucentWriteAlpha(T * data) : PaletteData(data) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A3C0 BlitTranslucentWriteAlpha<unsigned short>::~BlitTranslucentWriteAlpha() (deleting)
	~BlitTranslucentWriteAlpha() override {}

	// Runs for len > 0. The colour weighs `alpha` (0x100 for 0xFF) and the
	// pixel underneath 0xFF - alpha, the sum divided by 256: with alpha 0
	// the pixel keeps 255/256 of itself (quirk kept). Each component is
	// taken out as a byte (the pixel shifted right as a 16-bit word, then
	// left as a byte), mixed, capped at 0xFF and put back with the reverse
	// shifts. An alpha word above 0xFF gives the pixel underneath a
	// negative weight; the arithmetic is the executable's (signed, 32 bits,
	// shift counts taken modulo 32).
	// gamemd 0x494690 BlitTranslucentWriteAlpha<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)zval; (void)zbuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (src[i] != 0) {
				int weight = *abuf;
				int const rest = 0xFF - weight;
				if (weight == 0xFF) {
					weight = 0x100;
				}
				unsigned const color = PaletteData[src[i]];
				unsigned const under = out[i];
				int red = (Component(under, Drawing::RedShiftLeft, Drawing::RedShiftRight) * rest
					+ Component(color, Drawing::RedShiftLeft, Drawing::RedShiftRight) * weight) >> 8;
				int green = (Component(under, Drawing::GreenShiftLeft, Drawing::GreenShiftRight) * rest
					+ Component(color, Drawing::GreenShiftLeft, Drawing::GreenShiftRight) * weight) >> 8;
				int blue = (Component(under, Drawing::BlueShiftLeft, Drawing::BlueShiftRight) * rest
					+ Component(color, Drawing::BlueShiftLeft, Drawing::BlueShiftRight) * weight) >> 8;
				if (blue > 0xFF) {
					blue = 0xFF;
				}
				if (green > 0xFF) {
					green = 0xFF;
				}
				if (red > 0xFF) {
					red = 0xFF;
				}
				out[i] = static_cast<T>(Packed(red, Drawing::RedShiftLeft, Drawing::RedShiftRight)
					| Packed(green, Drawing::GreenShiftLeft, Drawing::GreenShiftRight)
					| Packed(blue, Drawing::BlueShiftLeft, Drawing::BlueShiftRight));
			}
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x4948C0 BlitTranslucentWriteAlpha<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x494890 BlitTranslucentWriteAlpha<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x4948F0 BlitTranslucentWriteAlpha<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData; // +0x04

private:
	// One colour component of a 16-bit pixel as a byte: `shr` on the word by
	// the component's left shift, `shl` on the low byte by its right shift.
	static int Component(unsigned pixel, int shiftLeft, int shiftRight)
	{
		unsigned const word = (pixel & 0xFFFFu) >> (shiftLeft & 31);
		return static_cast<int>(((word & 0xFFu) << (shiftRight & 31)) & 0xFFu);
	}

	// The component back in its place: `sar` by the right shift, `shl` by
	// the left one.
	static unsigned Packed(int component, int shiftLeft, int shiftRight)
	{
		return static_cast<unsigned>(component >> (shiftRight & 31)) << (shiftLeft & 31);
	}
};

// The half-and-half mix of BlitTransLucent50, only where the alpha buffer's
// word is not zero. Vtable: unsigned short at 0x7E5720.
template <typename T>
class BlitTranslucent50NonzeroAlpha final : public Blitter
{
public:
	BlitTranslucent50NonzeroAlpha(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A3E0 BlitTranslucent50NonzeroAlpha<unsigned short>::~BlitTranslucent50NonzeroAlpha() (deleting)
	~BlitTranslucent50NonzeroAlpha() override {}

	// Runs for len > 0. The alpha word of a transparent pixel is not
	// read.
	// gamemd 0x494920 BlitTranslucent50NonzeroAlpha<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)zval; (void)zbuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (src[i] != 0 && *abuf != 0) {
				unsigned const color = static_cast<unsigned>(PaletteData[src[i]] >> 1) & Mask;
				unsigned const under = static_cast<unsigned>(out[i] >> 1) & Mask;
				out[i] = static_cast<T>(color + under);
			}
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x4949E0 BlitTranslucent50NonzeroAlpha<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x4949B0 BlitTranslucent50NonzeroAlpha<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x494A10 BlitTranslucent50NonzeroAlpha<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08
};

// The half-and-half mix, only where the alpha buffer's word is zero. Vtable:
// unsigned short at 0x7E5708.
template <typename T>
class BlitTranslucent50ZeroAlpha final : public Blitter
{
public:
	BlitTranslucent50ZeroAlpha(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A400 BlitTranslucent50ZeroAlpha<unsigned short>::~BlitTranslucent50ZeroAlpha() (deleting)
	~BlitTranslucent50ZeroAlpha() override {}

	// Runs for len > 0. The alpha word of a transparent pixel is not
	// read.
	// gamemd 0x494A40 BlitTranslucent50ZeroAlpha<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)zval; (void)zbuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (src[i] != 0 && *abuf == 0) {
				unsigned const color = static_cast<unsigned>(PaletteData[src[i]] >> 1) & Mask;
				unsigned const under = static_cast<unsigned>(out[i] >> 1) & Mask;
				out[i] = static_cast<T>(color + under);
			}
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x494B00 BlitTranslucent50ZeroAlpha<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x494AD0 BlitTranslucent50ZeroAlpha<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x494B30 BlitTranslucent50ZeroAlpha<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08
};

// ---------------------------------------------------------------------------
// The table blitters that test the depth buffer (0x492A10 to 0x493C90). Each
// pixel of a run has a depth word in the ring of ZBuffer::Instance, starting
// at `zbuf`; a pixel is drawn when the run's depth `zval` is below that word.
// Only the unsigned short classes exist in the executable.

// The depth test of one pixel: the run's depth against the depth word, zero
// extended, as a signed compare (a negative depth is in front of every
// word, a depth above 0xFFFF behind every word).
inline bool Blitter_In_Front(int zval, unsigned short const * zbuf)
{
	return zval < static_cast<int>(static_cast<unsigned>(*zbuf));
}

// The depth word of the next pixel: one word on, wrapped around the ring's
// end. (The executable keeps ZBuffer::Instance in a register and reads it
// again after every pixel it draws; nothing a blitter does changes it.)
inline unsigned short * Blitter_Next_Depth(unsigned short * zbuf)
{
	return ZBuffer::Instance->AdjustPointer(zbuf + 1);
}

// Copies every pixel in front of the depth buffer through the palette table.
// Vtable: unsigned short at 0x7E5990.
template <typename T>
class BlitPlainXlatZRead final : public Blitter
{
public:
	explicit BlitPlainXlatZRead(T * data) : PaletteData(data) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x499FE0 BlitPlainXlatZRead<unsigned short>::~BlitPlainXlatZRead() (deleting)
	~BlitPlainXlatZRead() override {}

	// Runs for len > 0.
	// gamemd 0x492A10 BlitPlainXlatZRead<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)abuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf)) {
				out[i] = PaletteData[src[i]];
			}
			zbuf = Blitter_Next_Depth(zbuf);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x492AA0 BlitPlainXlatZRead<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x492A70 BlitPlainXlatZRead<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x492AD0 BlitPlainXlatZRead<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData; // +0x04
};

// Transparent copy through the palette table of the pixels in front of the
// depth buffer. Vtable: unsigned short at 0x7E5978.
template <typename T>
class BlitTransXlatZRead final : public Blitter
{
public:
	explicit BlitTransXlatZRead(T * data) : PaletteData(data) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A000 BlitTransXlatZRead<unsigned short>::~BlitTransXlatZRead() (deleting)
	~BlitTransXlatZRead() override {}

	// Runs for len > 0.
	// gamemd 0x492B00 BlitTransXlatZRead<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)abuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				out[i] = PaletteData[src[i]];
			}
			zbuf = Blitter_Next_Depth(zbuf);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x492BA0 BlitTransXlatZRead<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x492B70 BlitTransXlatZRead<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x492BD0 BlitTransXlatZRead<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData; // +0x04
};

// Transparent copy through a byte table reached through a pointer and then
// the palette table, of the pixels in front of the depth buffer. Vtable:
// unsigned short at 0x7E5960.
template <typename T>
class BlitTransZRemapXlatZRead final : public Blitter
{
public:
	BlitTransZRemapXlatZRead(unsigned char ** remap, T * data) : Remap(remap), PaletteData(data) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A020 BlitTransZRemapXlatZRead<unsigned short>::~BlitTransZRemapXlatZRead() (deleting)
	~BlitTransZRemapXlatZRead() override {}

	// Runs for len > 0. The table pointer is fetched once, before the length is
	// looked at.
	// gamemd 0x492C00 BlitTransZRemapXlatZRead<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)abuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		unsigned char const * const remap = *Remap;
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				out[i] = PaletteData[remap[src[i]]];
			}
			zbuf = Blitter_Next_Depth(zbuf);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x492CC0 BlitTransZRemapXlatZRead<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x492C90 BlitTransZRemapXlatZRead<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x492CF0 BlitTransZRemapXlatZRead<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	unsigned char ** Remap; // +0x04  the byte table is looked up at each call
	T * PaletteData;        // +0x08
};

// Halves the pixel underneath (shifted right one bit and masked) wherever the
// source byte is not zero and the pixel is in front of the depth buffer.
// Vtable: unsigned short at 0x7E5948.
template <typename T>
class BlitTransDarkenZRead final : public Blitter
{
public:
	explicit BlitTransDarkenZRead(unsigned short mask) : Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A040 BlitTransDarkenZRead<unsigned short>::~BlitTransDarkenZRead() (deleting)
	~BlitTransDarkenZRead() override {}

	// Runs for len > 0.
	// gamemd 0x492D20 BlitTransDarkenZRead<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)abuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				out[i] = static_cast<T>((out[i] >> 1) & Mask);
			}
			zbuf = Blitter_Next_Depth(zbuf);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x492DB0 BlitTransDarkenZRead<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x492D80 BlitTransDarkenZRead<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x492DE0 BlitTransDarkenZRead<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	unsigned short Mask; // +0x04
};

// A quarter of the palette colour plus three quarters of the pixel
// underneath, wherever the source byte is not zero and the pixel is in front
// of the depth buffer. Vtable: unsigned short at 0x7E5930.
template <typename T>
class BlitTransLucent75ZRead final : public Blitter
{
public:
	BlitTransLucent75ZRead(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A060 BlitTransLucent75ZRead<unsigned short>::~BlitTransLucent75ZRead() (deleting)
	~BlitTransLucent75ZRead() override {}

	// Runs for len > 0. The sum is cut to the pixel's 16 bits.
	// gamemd 0x492E10 BlitTransLucent75ZRead<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)abuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				unsigned const color = static_cast<unsigned>(PaletteData[src[i]] >> 2) & Mask;
				unsigned const under = static_cast<unsigned>(out[i] >> 2) & Mask;
				out[i] = static_cast<T>(color + under * 3);
			}
			zbuf = Blitter_Next_Depth(zbuf);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x492ED0 BlitTransLucent75ZRead<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x492EA0 BlitTransLucent75ZRead<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x492F00 BlitTransLucent75ZRead<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08
};

// Half the palette colour plus half the pixel underneath, wherever the source
// byte is not zero and the pixel is in front of the depth buffer. Vtable:
// unsigned short at 0x7E5918.
template <typename T>
class BlitTransLucent50ZRead final : public Blitter
{
public:
	BlitTransLucent50ZRead(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A080 BlitTransLucent50ZRead<unsigned short>::~BlitTransLucent50ZRead() (deleting)
	~BlitTransLucent50ZRead() override {}

	// Runs for len > 0. The sum is cut to the pixel's 16 bits.
	// gamemd 0x492F30 BlitTransLucent50ZRead<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)abuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				unsigned const color = static_cast<unsigned>(PaletteData[src[i]] >> 1) & Mask;
				unsigned const under = static_cast<unsigned>(out[i] >> 1) & Mask;
				out[i] = static_cast<T>(color + under);
			}
			zbuf = Blitter_Next_Depth(zbuf);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x492FF0 BlitTransLucent50ZRead<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x492FC0 BlitTransLucent50ZRead<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x493020 BlitTransLucent50ZRead<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08
};

// Three quarters of the palette colour plus a quarter of the pixel
// underneath, wherever the source byte is not zero and the pixel is in front
// of the depth buffer. Vtable: unsigned short at 0x7E5900.
template <typename T>
class BlitTransLucent25ZRead final : public Blitter
{
public:
	BlitTransLucent25ZRead(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A0A0 BlitTransLucent25ZRead<unsigned short>::~BlitTransLucent25ZRead() (deleting)
	~BlitTransLucent25ZRead() override {}

	// Runs for len > 0. The sum is cut to the pixel's 16 bits.
	// gamemd 0x493050 BlitTransLucent25ZRead<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)abuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				unsigned const color = static_cast<unsigned>(PaletteData[src[i]] >> 2) & Mask;
				unsigned const under = static_cast<unsigned>(out[i] >> 2) & Mask;
				out[i] = static_cast<T>(color * 3 + under);
			}
			zbuf = Blitter_Next_Depth(zbuf);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x493110 BlitTransLucent25ZRead<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x4930E0 BlitTransLucent25ZRead<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x493140 BlitTransLucent25ZRead<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08
};

// A quarter of the palette colour plus three quarters of the pixel
// underneath, wherever the source byte is not zero and the pixel is in front
// of the depth buffer; the pixel underneath is read `warp` pixels away from
// the one written (slot 1's last word), which the three forwarders hand over
// as zero. Vtable: unsigned short at 0x7E58E8.
template <typename T>
class BlitTransLucent75ZReadWarp final : public Blitter
{
public:
	BlitTransLucent75ZReadWarp(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A0C0 BlitTransLucent75ZReadWarp<unsigned short>::~BlitTransLucent75ZReadWarp() (deleting)
	~BlitTransLucent75ZReadWarp() override {}

	// Runs for len > 0. The sum is cut to the pixel's 16 bits.
	// gamemd 0x493170 BlitTransLucent75ZReadWarp<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)abuf; (void)alvl;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				unsigned const color = static_cast<unsigned>(PaletteData[src[i]] >> 2) & Mask;
				unsigned const under = static_cast<unsigned>(out[i + warp] >> 2) & Mask;
				out[i] = static_cast<T>(color + under * 3);
			}
			zbuf = Blitter_Next_Depth(zbuf);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x493240 BlitTransLucent75ZReadWarp<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x493210 BlitTransLucent75ZReadWarp<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x493270 BlitTransLucent75ZReadWarp<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08
};

// Half the palette colour plus half the pixel underneath, wherever the source
// byte is not zero and the pixel is in front of the depth buffer; the pixel
// underneath is read `warp` pixels away from the one written (slot 1's last
// word), which the three forwarders hand over as zero. Vtable: unsigned short
// at 0x7E58D0.
template <typename T>
class BlitTransLucent50ZReadWarp final : public Blitter
{
public:
	BlitTransLucent50ZReadWarp(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A0E0 BlitTransLucent50ZReadWarp<unsigned short>::~BlitTransLucent50ZReadWarp() (deleting)
	~BlitTransLucent50ZReadWarp() override {}

	// Runs for len > 0. The sum is cut to the pixel's 16 bits.
	// gamemd 0x4932A0 BlitTransLucent50ZReadWarp<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)abuf; (void)alvl;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				unsigned const color = static_cast<unsigned>(PaletteData[src[i]] >> 1) & Mask;
				unsigned const under = static_cast<unsigned>(out[i + warp] >> 1) & Mask;
				out[i] = static_cast<T>(color + under);
			}
			zbuf = Blitter_Next_Depth(zbuf);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x493370 BlitTransLucent50ZReadWarp<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x493340 BlitTransLucent50ZReadWarp<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x4933A0 BlitTransLucent50ZReadWarp<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08
};

// Three quarters of the palette colour plus a quarter of the pixel
// underneath, wherever the source byte is not zero and the pixel is in front
// of the depth buffer; the pixel underneath is read `warp` pixels away from
// the one written (slot 1's last word), which the three forwarders hand over
// as zero. Vtable: unsigned short at 0x7E58B8.
template <typename T>
class BlitTransLucent25ZReadWarp final : public Blitter
{
public:
	BlitTransLucent25ZReadWarp(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A100 BlitTransLucent25ZReadWarp<unsigned short>::~BlitTransLucent25ZReadWarp() (deleting)
	~BlitTransLucent25ZReadWarp() override {}

	// Runs for len > 0. The sum is cut to the pixel's 16 bits.
	// gamemd 0x4933D0 BlitTransLucent25ZReadWarp<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)abuf; (void)alvl;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				unsigned const color = static_cast<unsigned>(PaletteData[src[i]] >> 2) & Mask;
				unsigned const under = static_cast<unsigned>(out[i + warp] >> 2) & Mask;
				out[i] = static_cast<T>(color * 3 + under);
			}
			zbuf = Blitter_Next_Depth(zbuf);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x4934A0 BlitTransLucent25ZReadWarp<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x493470 BlitTransLucent25ZReadWarp<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x4934D0 BlitTransLucent25ZReadWarp<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08
};

// Copies every pixel in front of the depth buffer through the palette table;
// a pixel drawn stores the depth's low BYTE in the depth buffer (movzx di,
// cl: the other ...ZReadWrite classes store its low word; quirk kept).
// Vtable: unsigned short at 0x7E58A0.
template <typename T>
class BlitPlainXlatZReadWrite final : public Blitter
{
public:
	explicit BlitPlainXlatZReadWrite(T * data) : PaletteData(data) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A120 BlitPlainXlatZReadWrite<unsigned short>::~BlitPlainXlatZReadWrite() (deleting)
	~BlitPlainXlatZReadWrite() override {}

	// Runs for len > 0.
	// gamemd 0x493500 BlitPlainXlatZReadWrite<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)abuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf)) {
				out[i] = PaletteData[src[i]];
				*zbuf = static_cast<unsigned short>(zval & 0xFF); // the low byte only
			}
			zbuf = Blitter_Next_Depth(zbuf);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x4935A0 BlitPlainXlatZReadWrite<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x493570 BlitPlainXlatZReadWrite<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x4935D0 BlitPlainXlatZReadWrite<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData; // +0x04
};

// Transparent copy through the palette table of the pixels in front of the
// depth buffer; a pixel drawn stores the depth's low word in the depth
// buffer. Vtable: unsigned short at 0x7E5888.
template <typename T>
class BlitTransXlatZReadWrite final : public Blitter
{
public:
	explicit BlitTransXlatZReadWrite(T * data) : PaletteData(data) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A140 BlitTransXlatZReadWrite<unsigned short>::~BlitTransXlatZReadWrite() (deleting)
	~BlitTransXlatZReadWrite() override {}

	// Runs for len > 0.
	// gamemd 0x493600 BlitTransXlatZReadWrite<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)abuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				out[i] = PaletteData[src[i]];
				*zbuf = static_cast<unsigned short>(zval);
			}
			zbuf = Blitter_Next_Depth(zbuf);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x4936B0 BlitTransXlatZReadWrite<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x493680 BlitTransXlatZReadWrite<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x4936E0 BlitTransXlatZReadWrite<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData; // +0x04
};

// Transparent copy through a byte table reached through a pointer and then
// the palette table, of the pixels in front of the depth buffer; a pixel
// drawn stores the depth's low word in the depth buffer. Vtable: unsigned
// short at 0x7E5870.
template <typename T>
class BlitTransZRemapXlatZReadWrite final : public Blitter
{
public:
	BlitTransZRemapXlatZReadWrite(unsigned char ** remap, T * data) : Remap(remap), PaletteData(data) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A160 BlitTransZRemapXlatZReadWrite<unsigned short>::~BlitTransZRemapXlatZReadWrite() (deleting)
	~BlitTransZRemapXlatZReadWrite() override {}

	// Runs for len > 0. The table pointer is fetched once, before the length is
	// looked at.
	// gamemd 0x493710 BlitTransZRemapXlatZReadWrite<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)abuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		unsigned char const * const remap = *Remap;
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				out[i] = PaletteData[remap[src[i]]];
				*zbuf = static_cast<unsigned short>(zval);
			}
			zbuf = Blitter_Next_Depth(zbuf);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x4937D0 BlitTransZRemapXlatZReadWrite<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x4937A0 BlitTransZRemapXlatZReadWrite<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x493800 BlitTransZRemapXlatZReadWrite<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	unsigned char ** Remap; // +0x04  the byte table is looked up at each call
	T * PaletteData;        // +0x08
};

// Halves the pixel underneath (shifted right one bit and masked) wherever the
// source byte is not zero and the pixel is in front of the depth buffer; a
// pixel drawn stores the depth's low word in the depth buffer. Vtable:
// unsigned short at 0x7E5858.
template <typename T>
class BlitTransDarkenZReadWrite final : public Blitter
{
public:
	explicit BlitTransDarkenZReadWrite(unsigned short mask) : Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A180 BlitTransDarkenZReadWrite<unsigned short>::~BlitTransDarkenZReadWrite() (deleting)
	~BlitTransDarkenZReadWrite() override {}

	// Runs for len > 0.
	// gamemd 0x493830 BlitTransDarkenZReadWrite<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)abuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				out[i] = static_cast<T>((out[i] >> 1) & Mask);
				*zbuf = static_cast<unsigned short>(zval);
			}
			zbuf = Blitter_Next_Depth(zbuf);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x4938D0 BlitTransDarkenZReadWrite<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x4938A0 BlitTransDarkenZReadWrite<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x493900 BlitTransDarkenZReadWrite<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	unsigned short Mask; // +0x04
};

// A quarter of the palette colour plus three quarters of the pixel
// underneath, wherever the source byte is not zero and the pixel is in front
// of the depth buffer; a pixel drawn stores the depth's low word in the depth
// buffer. Vtable: unsigned short at 0x7E5840.
template <typename T>
class BlitTransLucent75ZReadWrite final : public Blitter
{
public:
	BlitTransLucent75ZReadWrite(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A1A0 BlitTransLucent75ZReadWrite<unsigned short>::~BlitTransLucent75ZReadWrite() (deleting)
	~BlitTransLucent75ZReadWrite() override {}

	// Runs for len > 0. The sum is cut to the pixel's 16 bits.
	// gamemd 0x493930 BlitTransLucent75ZReadWrite<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)abuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				unsigned const color = static_cast<unsigned>(PaletteData[src[i]] >> 2) & Mask;
				unsigned const under = static_cast<unsigned>(out[i] >> 2) & Mask;
				out[i] = static_cast<T>(color + under * 3);
				*zbuf = static_cast<unsigned short>(zval);
			}
			zbuf = Blitter_Next_Depth(zbuf);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x493A00 BlitTransLucent75ZReadWrite<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x4939D0 BlitTransLucent75ZReadWrite<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x493A30 BlitTransLucent75ZReadWrite<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08
};

// Half the palette colour plus half the pixel underneath, wherever the source
// byte is not zero and the pixel is in front of the depth buffer; a pixel
// drawn stores the depth's low word in the depth buffer. Vtable: unsigned
// short at 0x7E5828.
template <typename T>
class BlitTransLucent50ZReadWrite final : public Blitter
{
public:
	BlitTransLucent50ZReadWrite(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A1C0 BlitTransLucent50ZReadWrite<unsigned short>::~BlitTransLucent50ZReadWrite() (deleting)
	~BlitTransLucent50ZReadWrite() override {}

	// Runs for len > 0. The sum is cut to the pixel's 16 bits.
	// gamemd 0x493A60 BlitTransLucent50ZReadWrite<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)abuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				unsigned const color = static_cast<unsigned>(PaletteData[src[i]] >> 1) & Mask;
				unsigned const under = static_cast<unsigned>(out[i] >> 1) & Mask;
				out[i] = static_cast<T>(color + under);
				*zbuf = static_cast<unsigned short>(zval);
			}
			zbuf = Blitter_Next_Depth(zbuf);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x493B30 BlitTransLucent50ZReadWrite<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x493B00 BlitTransLucent50ZReadWrite<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x493B60 BlitTransLucent50ZReadWrite<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08
};

// Three quarters of the palette colour plus a quarter of the pixel
// underneath, wherever the source byte is not zero and the pixel is in front
// of the depth buffer; a pixel drawn stores the depth's low word in the depth
// buffer. Vtable: unsigned short at 0x7E5810.
template <typename T>
class BlitTransLucent25ZReadWrite final : public Blitter
{
public:
	BlitTransLucent25ZReadWrite(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A1E0 BlitTransLucent25ZReadWrite<unsigned short>::~BlitTransLucent25ZReadWrite() (deleting)
	~BlitTransLucent25ZReadWrite() override {}

	// Runs for len > 0. The sum is cut to the pixel's 16 bits.
	// gamemd 0x493B90 BlitTransLucent25ZReadWrite<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)abuf; (void)alvl; (void)warp;
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				unsigned const color = static_cast<unsigned>(PaletteData[src[i]] >> 2) & Mask;
				unsigned const under = static_cast<unsigned>(out[i] >> 2) & Mask;
				out[i] = static_cast<T>(color * 3 + under);
				*zbuf = static_cast<unsigned short>(zval);
			}
			zbuf = Blitter_Next_Depth(zbuf);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x493C60 BlitTransLucent25ZReadWrite<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x493C30 BlitTransLucent25ZReadWrite<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x493C90 BlitTransLucent25ZReadWrite<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08
};

// ---------------------------------------------------------------------------
// The table blitters that test the depth buffer and light through the alpha
// buffer (0x494B60 to 0x496070): the ...Alpha classes above with the depth
// test of the ...ZRead, ...ZReadWarp and ...ZReadWrite classes in front.
// The depth word is looked at first, then the source byte; the alpha word
// is read only for a pixel that is drawn, and both rings move on one word
// for every pixel of the run. Only the unsigned short classes exist in the
// executable. The forwarders are the usual three, but for
// BlitTransXlatAlphaZRead, whose Copy_Tinted has a loop of its own.

// The lit palette colour of BlitTransXlatAlpha, drawn only in front of the
// depth buffer. Vtable: unsigned short at 0x7E56F0.
template <typename T>
class BlitTransXlatAlphaZRead final : public Blitter
{
public:
	BlitTransXlatAlphaZRead(T * data, AlphaLightingRemapClass * remapper) : PaletteData(data), AlphaRemapper(remapper) {}

	// The deleting destructor: gives the alpha table back
	// (AlphaLightingRemapClass::Release, 0x420270) and clears the pointer,
	// then restores the base vtable and frees on flag 1.
	// gamemd 0x49A420 BlitTransXlatAlphaZRead<unsigned short>::~BlitTransXlatAlphaZRead() (deleting)
	~BlitTransXlatAlphaZRead() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// Runs for len > 0. A pixel is drawn where the run's depth is in front
	// of the depth word and the source byte is not zero; only then is the
	// alpha word read. Both rings move on one word per pixel.
	// gamemd 0x494B60 BlitTransXlatAlphaZRead<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)warp;
		int const row = Blitter_Alpha_Row(alvl);
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				out[i] = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, *abuf) | src[i]];
			}
			zbuf = Blitter_Next_Depth(zbuf);
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// This class alone has a body of its own here: slot 1's loop with the
	// tint or-ed into every pixel drawn; the warp is not read.
	// gamemd 0x494C40 BlitTransXlatAlphaZRead<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp;
		int const row = Blitter_Alpha_Row(alvl);
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				out[i] = static_cast<T>(PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, *abuf) | src[i]] | tint);
			}
			zbuf = Blitter_Next_Depth(zbuf);
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// Slot 1 with a zero warp.
	// gamemd 0x494D20 BlitTransXlatAlphaZRead<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// Slot 2 with a zero warp and the tint.
	// gamemd 0x494D50 BlitTransXlatAlphaZRead<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		Blit_Copy_Tinted(dst, src, len, zval, zbuf, abuf, alvl, 0, tint);
	}

	T * PaletteData;                         // +0x04
	AlphaLightingRemapClass * AlphaRemapper; // +0x08
};

// The lit palette colour of BlitTransZRemapXlatAlpha (the source byte first
// goes through the byte table Remap points at), drawn only in front of the
// depth buffer. Vtable: unsigned short at 0x7E56D8.
template <typename T>
class BlitTransZRemapXlatAlphaZRead final : public Blitter
{
public:
	BlitTransZRemapXlatAlphaZRead(unsigned char ** remap, T * data, AlphaLightingRemapClass * remapper)
		: Remap(remap), PaletteData(data), AlphaRemapper(remapper) {}

	// The deleting destructor: gives the alpha table back
	// (AlphaLightingRemapClass::Release, 0x420270) and clears the pointer,
	// then restores the base vtable and frees on flag 1.
	// gamemd 0x49A460 BlitTransZRemapXlatAlphaZRead<unsigned short>::~BlitTransZRemapXlatAlphaZRead() (deleting)
	~BlitTransZRemapXlatAlphaZRead() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// Runs for len > 0. A pixel is drawn where the run's depth is in front
	// of the depth word and the source byte is not zero; only then is the
	// alpha word read. Both rings move on one word per pixel. The byte
	// table's address is fetched once, before the length is looked at.
	// gamemd 0x494D90 BlitTransZRemapXlatAlphaZRead<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)warp;
		unsigned char const * const remap = *Remap;
		int const row = Blitter_Alpha_Row(alvl);
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				out[i] = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, *abuf) | remap[src[i]]];
			}
			zbuf = Blitter_Next_Depth(zbuf);
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x494EC0 BlitTransZRemapXlatAlphaZRead<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x494E90 BlitTransZRemapXlatAlphaZRead<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x494EF0 BlitTransZRemapXlatAlphaZRead<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	unsigned char ** Remap;                  // +0x04
	T * PaletteData;                         // +0x08
	AlphaLightingRemapClass * AlphaRemapper; // +0x0C
};

// A quarter of the lit palette colour plus three quarters of the pixel
// underneath (BlitTransLucent75Alpha), drawn only in front of the depth
// buffer. Vtable: unsigned short at 0x7E56C0.
template <typename T>
class BlitTransLucent75AlphaZRead final : public Blitter
{
public:
	BlitTransLucent75AlphaZRead(T * data, AlphaLightingRemapClass * remapper, unsigned short mask)
		: PaletteData(data), AlphaRemapper(remapper), Mask(mask) {}

	// The deleting destructor: gives the alpha table back
	// (AlphaLightingRemapClass::Release, 0x420270) and clears the pointer,
	// then restores the base vtable and frees on flag 1.
	// gamemd 0x49A4A0 BlitTransLucent75AlphaZRead<unsigned short>::~BlitTransLucent75AlphaZRead() (deleting)
	~BlitTransLucent75AlphaZRead() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// Runs for len > 0. A pixel is drawn where the run's depth is in front
	// of the depth word and the source byte is not zero; only then is the
	// alpha word read. Both rings move on one word per pixel. The
	// sum is cut to the pixel's 16 bits.
	// gamemd 0x494F20 BlitTransLucent75AlphaZRead<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)warp;
		int const row = Blitter_Alpha_Row(alvl);
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				T const lit = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, *abuf) | src[i]];
				unsigned const color = static_cast<unsigned>(lit >> 2) & Mask;
				unsigned const under = static_cast<unsigned>(out[i] >> 2) & Mask;
				out[i] = static_cast<T>(color + under * 3);
			}
			zbuf = Blitter_Next_Depth(zbuf);
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x495060 BlitTransLucent75AlphaZRead<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x495030 BlitTransLucent75AlphaZRead<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x495090 BlitTransLucent75AlphaZRead<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;                         // +0x04
	AlphaLightingRemapClass * AlphaRemapper; // +0x08
	unsigned short Mask;                     // +0x0C
};

// Half the lit palette colour plus half the pixel underneath
// (BlitTransLucent50Alpha), drawn only in front of the depth buffer. Vtable:
// unsigned short at 0x7E56A8.
template <typename T>
class BlitTransLucent50AlphaZRead final : public Blitter
{
public:
	BlitTransLucent50AlphaZRead(T * data, AlphaLightingRemapClass * remapper, unsigned short mask)
		: PaletteData(data), AlphaRemapper(remapper), Mask(mask) {}

	// The deleting destructor: gives the alpha table back
	// (AlphaLightingRemapClass::Release, 0x420270) and clears the pointer,
	// then restores the base vtable and frees on flag 1.
	// gamemd 0x49A4E0 BlitTransLucent50AlphaZRead<unsigned short>::~BlitTransLucent50AlphaZRead() (deleting)
	~BlitTransLucent50AlphaZRead() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// Runs for len > 0. A pixel is drawn where the run's depth is in front
	// of the depth word and the source byte is not zero; only then is the
	// alpha word read. Both rings move on one word per pixel. The
	// sum is cut to the pixel's 16 bits.
	// gamemd 0x4950C0 BlitTransLucent50AlphaZRead<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)warp;
		int const row = Blitter_Alpha_Row(alvl);
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				T const lit = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, *abuf) | src[i]];
				unsigned const color = static_cast<unsigned>(lit >> 1) & Mask;
				unsigned const under = static_cast<unsigned>(out[i] >> 1) & Mask;
				out[i] = static_cast<T>(color + under);
			}
			zbuf = Blitter_Next_Depth(zbuf);
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x4951F0 BlitTransLucent50AlphaZRead<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x4951C0 BlitTransLucent50AlphaZRead<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x495220 BlitTransLucent50AlphaZRead<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;                         // +0x04
	AlphaLightingRemapClass * AlphaRemapper; // +0x08
	unsigned short Mask;                     // +0x0C
};

// Three quarters of the lit palette colour plus a quarter of the pixel
// underneath (BlitTransLucent25Alpha), drawn only in front of the depth
// buffer. Vtable: unsigned short at 0x7E5690.
template <typename T>
class BlitTransLucent25AlphaZRead final : public Blitter
{
public:
	BlitTransLucent25AlphaZRead(T * data, AlphaLightingRemapClass * remapper, unsigned short mask)
		: PaletteData(data), AlphaRemapper(remapper), Mask(mask) {}

	// The deleting destructor: gives the alpha table back
	// (AlphaLightingRemapClass::Release, 0x420270) and clears the pointer,
	// then restores the base vtable and frees on flag 1.
	// gamemd 0x49A520 BlitTransLucent25AlphaZRead<unsigned short>::~BlitTransLucent25AlphaZRead() (deleting)
	~BlitTransLucent25AlphaZRead() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// Runs for len > 0. A pixel is drawn where the run's depth is in front
	// of the depth word and the source byte is not zero; only then is the
	// alpha word read. Both rings move on one word per pixel. The
	// sum is cut to the pixel's 16 bits.
	// gamemd 0x495250 BlitTransLucent25AlphaZRead<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)warp;
		int const row = Blitter_Alpha_Row(alvl);
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				T const lit = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, *abuf) | src[i]];
				unsigned const color = static_cast<unsigned>(lit >> 2) & Mask;
				unsigned const under = static_cast<unsigned>(out[i] >> 2) & Mask;
				out[i] = static_cast<T>(color * 3 + under);
			}
			zbuf = Blitter_Next_Depth(zbuf);
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x495390 BlitTransLucent25AlphaZRead<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x495360 BlitTransLucent25AlphaZRead<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x4953C0 BlitTransLucent25AlphaZRead<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;                         // +0x04
	AlphaLightingRemapClass * AlphaRemapper; // +0x08
	unsigned short Mask;                     // +0x0C
};

// A quarter of the lit palette colour plus three quarters of the pixel
// underneath (BlitTransLucent75Alpha), drawn only in front of the depth
// buffer; the pixel underneath is read `warp` pixels on from the one
// written. Vtable: unsigned short at 0x7E5678.
template <typename T>
class BlitTransLucent75AlphaZReadWarp final : public Blitter
{
public:
	BlitTransLucent75AlphaZReadWarp(T * data, AlphaLightingRemapClass * remapper, unsigned short mask)
		: PaletteData(data), AlphaRemapper(remapper), Mask(mask) {}

	// The deleting destructor: gives the alpha table back
	// (AlphaLightingRemapClass::Release, 0x420270) and clears the pointer,
	// then restores the base vtable and frees on flag 1.
	// gamemd 0x49A560 BlitTransLucent75AlphaZReadWarp<unsigned short>::~BlitTransLucent75AlphaZReadWarp() (deleting)
	~BlitTransLucent75AlphaZReadWarp() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// Runs for len > 0. A pixel is drawn where the run's depth is in front
	// of the depth word and the source byte is not zero; only then is the
	// alpha word read. Both rings move on one word per pixel. The
	// sum is cut to the pixel's 16 bits.
	// gamemd 0x4953F0 BlitTransLucent75AlphaZReadWarp<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		int const row = Blitter_Alpha_Row(alvl);
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				T const lit = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, *abuf) | src[i]];
				unsigned const color = static_cast<unsigned>(lit >> 2) & Mask;
				unsigned const under = static_cast<unsigned>(out[i + warp] >> 2) & Mask;
				out[i] = static_cast<T>(color + under * 3);
			}
			zbuf = Blitter_Next_Depth(zbuf);
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x495530 BlitTransLucent75AlphaZReadWarp<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x495500 BlitTransLucent75AlphaZReadWarp<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x495560 BlitTransLucent75AlphaZReadWarp<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;                         // +0x04
	AlphaLightingRemapClass * AlphaRemapper; // +0x08
	unsigned short Mask;                     // +0x0C
};

// Half the lit palette colour plus half the pixel underneath
// (BlitTransLucent50Alpha), drawn only in front of the depth buffer; the
// pixel underneath is read `warp` pixels on from the one written. Vtable:
// unsigned short at 0x7E5660.
template <typename T>
class BlitTransLucent50AlphaZReadWarp final : public Blitter
{
public:
	BlitTransLucent50AlphaZReadWarp(T * data, AlphaLightingRemapClass * remapper, unsigned short mask)
		: PaletteData(data), AlphaRemapper(remapper), Mask(mask) {}

	// The deleting destructor: gives the alpha table back
	// (AlphaLightingRemapClass::Release, 0x420270) and clears the pointer,
	// then restores the base vtable and frees on flag 1.
	// gamemd 0x49A5A0 BlitTransLucent50AlphaZReadWarp<unsigned short>::~BlitTransLucent50AlphaZReadWarp() (deleting)
	~BlitTransLucent50AlphaZReadWarp() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// Runs for len > 0. A pixel is drawn where the run's depth is in front
	// of the depth word and the source byte is not zero; only then is the
	// alpha word read. Both rings move on one word per pixel. The
	// sum is cut to the pixel's 16 bits.
	// gamemd 0x495590 BlitTransLucent50AlphaZReadWarp<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		int const row = Blitter_Alpha_Row(alvl);
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				T const lit = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, *abuf) | src[i]];
				unsigned const color = static_cast<unsigned>(lit >> 1) & Mask;
				unsigned const under = static_cast<unsigned>(out[i + warp] >> 1) & Mask;
				out[i] = static_cast<T>(color + under);
			}
			zbuf = Blitter_Next_Depth(zbuf);
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x4956D0 BlitTransLucent50AlphaZReadWarp<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x4956A0 BlitTransLucent50AlphaZReadWarp<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x495700 BlitTransLucent50AlphaZReadWarp<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;                         // +0x04
	AlphaLightingRemapClass * AlphaRemapper; // +0x08
	unsigned short Mask;                     // +0x0C
};

// Three quarters of the lit palette colour plus a quarter of the pixel
// underneath (BlitTransLucent25Alpha), drawn only in front of the depth
// buffer; the pixel underneath is read `warp` pixels on from the one
// written. Vtable: unsigned short at 0x7E5648.
template <typename T>
class BlitTransLucent25AlphaZReadWarp final : public Blitter
{
public:
	BlitTransLucent25AlphaZReadWarp(T * data, AlphaLightingRemapClass * remapper, unsigned short mask)
		: PaletteData(data), AlphaRemapper(remapper), Mask(mask) {}

	// The deleting destructor: gives the alpha table back
	// (AlphaLightingRemapClass::Release, 0x420270) and clears the pointer,
	// then restores the base vtable and frees on flag 1.
	// gamemd 0x49A5E0 BlitTransLucent25AlphaZReadWarp<unsigned short>::~BlitTransLucent25AlphaZReadWarp() (deleting)
	~BlitTransLucent25AlphaZReadWarp() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// Runs for len > 0. A pixel is drawn where the run's depth is in front
	// of the depth word and the source byte is not zero; only then is the
	// alpha word read. Both rings move on one word per pixel. The
	// sum is cut to the pixel's 16 bits.
	// gamemd 0x495730 BlitTransLucent25AlphaZReadWarp<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		int const row = Blitter_Alpha_Row(alvl);
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				T const lit = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, *abuf) | src[i]];
				unsigned const color = static_cast<unsigned>(lit >> 2) & Mask;
				unsigned const under = static_cast<unsigned>(out[i + warp] >> 2) & Mask;
				out[i] = static_cast<T>(color * 3 + under);
			}
			zbuf = Blitter_Next_Depth(zbuf);
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x495870 BlitTransLucent25AlphaZReadWarp<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x495840 BlitTransLucent25AlphaZReadWarp<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x4958A0 BlitTransLucent25AlphaZReadWarp<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;                         // +0x04
	AlphaLightingRemapClass * AlphaRemapper; // +0x08
	unsigned short Mask;                     // +0x0C
};

// The lit palette colour of BlitTransXlatAlpha, drawn only in front of the
// depth buffer, where the run's depth is then stored (its low word). Vtable:
// unsigned short at 0x7E5630.
template <typename T>
class BlitTransXlatAlphaZReadWrite final : public Blitter
{
public:
	BlitTransXlatAlphaZReadWrite(T * data, AlphaLightingRemapClass * remapper) : PaletteData(data), AlphaRemapper(remapper) {}

	// The deleting destructor: gives the alpha table back
	// (AlphaLightingRemapClass::Release, 0x420270) and clears the pointer,
	// then restores the base vtable and frees on flag 1.
	// gamemd 0x49A620 BlitTransXlatAlphaZReadWrite<unsigned short>::~BlitTransXlatAlphaZReadWrite() (deleting)
	~BlitTransXlatAlphaZReadWrite() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// Runs for len > 0. A pixel is drawn where the run's depth is in front
	// of the depth word and the source byte is not zero; only then is the
	// alpha word read. Both rings move on one word per pixel.
	// gamemd 0x4958D0 BlitTransXlatAlphaZReadWrite<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)warp;
		int const row = Blitter_Alpha_Row(alvl);
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				out[i] = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, *abuf) | src[i]];
				*zbuf = static_cast<unsigned short>(zval);
			}
			zbuf = Blitter_Next_Depth(zbuf);
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x4959F0 BlitTransXlatAlphaZReadWrite<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x4959C0 BlitTransXlatAlphaZReadWrite<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x495A20 BlitTransXlatAlphaZReadWrite<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;                         // +0x04
	AlphaLightingRemapClass * AlphaRemapper; // +0x08
};

// The lit palette colour of BlitTransZRemapXlatAlpha (the source byte first
// goes through the byte table Remap points at), drawn only in front of the
// depth buffer, where the run's depth is then stored (its low word). Vtable:
// unsigned short at 0x7E5618.
template <typename T>
class BlitTransZRemapXlatAlphaZReadWrite final : public Blitter
{
public:
	BlitTransZRemapXlatAlphaZReadWrite(unsigned char ** remap, T * data, AlphaLightingRemapClass * remapper)
		: Remap(remap), PaletteData(data), AlphaRemapper(remapper) {}

	// The deleting destructor: gives the alpha table back
	// (AlphaLightingRemapClass::Release, 0x420270) and clears the pointer,
	// then restores the base vtable and frees on flag 1.
	// gamemd 0x49A660 BlitTransZRemapXlatAlphaZReadWrite<unsigned short>::~BlitTransZRemapXlatAlphaZReadWrite() (deleting)
	~BlitTransZRemapXlatAlphaZReadWrite() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// Runs for len > 0. A pixel is drawn where the run's depth is in front
	// of the depth word and the source byte is not zero; only then is the
	// alpha word read. Both rings move on one word per pixel. The byte
	// table's address is fetched once, before the length is looked at.
	// gamemd 0x495A50 BlitTransZRemapXlatAlphaZReadWrite<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)warp;
		unsigned char const * const remap = *Remap;
		int const row = Blitter_Alpha_Row(alvl);
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				out[i] = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, *abuf) | remap[src[i]]];
				*zbuf = static_cast<unsigned short>(zval);
			}
			zbuf = Blitter_Next_Depth(zbuf);
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x495B60 BlitTransZRemapXlatAlphaZReadWrite<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x495B30 BlitTransZRemapXlatAlphaZReadWrite<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x495B90 BlitTransZRemapXlatAlphaZReadWrite<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	unsigned char ** Remap;                  // +0x04
	T * PaletteData;                         // +0x08
	AlphaLightingRemapClass * AlphaRemapper; // +0x0C
};

// A quarter of the lit palette colour plus three quarters of the pixel
// underneath (BlitTransLucent75Alpha), drawn only in front of the depth
// buffer, where the run's depth is then stored (its low word). Vtable:
// unsigned short at 0x7E5600.
template <typename T>
class BlitTransLucent75AlphaZReadWrite final : public Blitter
{
public:
	BlitTransLucent75AlphaZReadWrite(T * data, AlphaLightingRemapClass * remapper, unsigned short mask)
		: PaletteData(data), AlphaRemapper(remapper), Mask(mask) {}

	// The deleting destructor: gives the alpha table back
	// (AlphaLightingRemapClass::Release, 0x420270) and clears the pointer,
	// then restores the base vtable and frees on flag 1.
	// gamemd 0x49A6A0 BlitTransLucent75AlphaZReadWrite<unsigned short>::~BlitTransLucent75AlphaZReadWrite() (deleting)
	~BlitTransLucent75AlphaZReadWrite() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// Runs for len > 0. A pixel is drawn where the run's depth is in front
	// of the depth word and the source byte is not zero; only then is the
	// alpha word read. Both rings move on one word per pixel. The
	// sum is cut to the pixel's 16 bits.
	// gamemd 0x495BC0 BlitTransLucent75AlphaZReadWrite<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)warp;
		int const row = Blitter_Alpha_Row(alvl);
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				T const lit = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, *abuf) | src[i]];
				unsigned const color = static_cast<unsigned>(lit >> 2) & Mask;
				unsigned const under = static_cast<unsigned>(out[i] >> 2) & Mask;
				out[i] = static_cast<T>(color + under * 3);
				*zbuf = static_cast<unsigned short>(zval);
			}
			zbuf = Blitter_Next_Depth(zbuf);
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x495D00 BlitTransLucent75AlphaZReadWrite<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x495CD0 BlitTransLucent75AlphaZReadWrite<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x495D30 BlitTransLucent75AlphaZReadWrite<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;                         // +0x04
	AlphaLightingRemapClass * AlphaRemapper; // +0x08
	unsigned short Mask;                     // +0x0C
};

// Half the lit palette colour plus half the pixel underneath
// (BlitTransLucent50Alpha), drawn only in front of the depth buffer, where
// the run's depth is then stored (its low word). Vtable: unsigned short at
// 0x7E55E8.
template <typename T>
class BlitTransLucent50AlphaZReadWrite final : public Blitter
{
public:
	BlitTransLucent50AlphaZReadWrite(T * data, AlphaLightingRemapClass * remapper, unsigned short mask)
		: PaletteData(data), AlphaRemapper(remapper), Mask(mask) {}

	// The deleting destructor: gives the alpha table back
	// (AlphaLightingRemapClass::Release, 0x420270) and clears the pointer,
	// then restores the base vtable and frees on flag 1.
	// gamemd 0x49A6E0 BlitTransLucent50AlphaZReadWrite<unsigned short>::~BlitTransLucent50AlphaZReadWrite() (deleting)
	~BlitTransLucent50AlphaZReadWrite() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// Runs for len > 0. A pixel is drawn where the run's depth is in front
	// of the depth word and the source byte is not zero; only then is the
	// alpha word read. Both rings move on one word per pixel. The
	// sum is cut to the pixel's 16 bits.
	// gamemd 0x495D60 BlitTransLucent50AlphaZReadWrite<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)warp;
		int const row = Blitter_Alpha_Row(alvl);
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				T const lit = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, *abuf) | src[i]];
				unsigned const color = static_cast<unsigned>(lit >> 1) & Mask;
				unsigned const under = static_cast<unsigned>(out[i] >> 1) & Mask;
				out[i] = static_cast<T>(color + under);
				*zbuf = static_cast<unsigned short>(zval);
			}
			zbuf = Blitter_Next_Depth(zbuf);
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x495EA0 BlitTransLucent50AlphaZReadWrite<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x495E70 BlitTransLucent50AlphaZReadWrite<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x495ED0 BlitTransLucent50AlphaZReadWrite<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;                         // +0x04
	AlphaLightingRemapClass * AlphaRemapper; // +0x08
	unsigned short Mask;                     // +0x0C
};

// Three quarters of the lit palette colour plus a quarter of the pixel
// underneath (BlitTransLucent25Alpha), drawn only in front of the depth
// buffer, where the run's depth is then stored (its low word). Vtable:
// unsigned short at 0x7E55D0.
template <typename T>
class BlitTransLucent25AlphaZReadWrite final : public Blitter
{
public:
	BlitTransLucent25AlphaZReadWrite(T * data, AlphaLightingRemapClass * remapper, unsigned short mask)
		: PaletteData(data), AlphaRemapper(remapper), Mask(mask) {}

	// The deleting destructor: gives the alpha table back
	// (AlphaLightingRemapClass::Release, 0x420270) and clears the pointer,
	// then restores the base vtable and frees on flag 1.
	// gamemd 0x49A720 BlitTransLucent25AlphaZReadWrite<unsigned short>::~BlitTransLucent25AlphaZReadWrite() (deleting)
	~BlitTransLucent25AlphaZReadWrite() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// Runs for len > 0. A pixel is drawn where the run's depth is in front
	// of the depth word and the source byte is not zero; only then is the
	// alpha word read. Both rings move on one word per pixel. The
	// sum is cut to the pixel's 16 bits.
	// gamemd 0x495F00 BlitTransLucent25AlphaZReadWrite<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)warp;
		int const row = Blitter_Alpha_Row(alvl);
		T * out = static_cast<T *>(dst);
		for (int i = 0; i < len; ++i) {
			if (Blitter_In_Front(zval, zbuf) && src[i] != 0) {
				T const lit = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, *abuf) | src[i]];
				unsigned const color = static_cast<unsigned>(lit >> 2) & Mask;
				unsigned const under = static_cast<unsigned>(out[i] >> 2) & Mask;
				out[i] = static_cast<T>(color * 3 + under);
				*zbuf = static_cast<unsigned short>(zval);
			}
			zbuf = Blitter_Next_Depth(zbuf);
			abuf = ABuffer::Instance->AdjustPointer(abuf + 1);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x496040 BlitTransLucent25AlphaZReadWrite<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x496010 BlitTransLucent25AlphaZReadWrite<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x496070 BlitTransLucent25AlphaZReadWrite<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	T * PaletteData;                         // +0x04
	AlphaLightingRemapClass * AlphaRemapper; // +0x08
	unsigned short Mask;                     // +0x0C
};
