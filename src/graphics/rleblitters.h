#pragma once

#include "graphics/blitters.h"
#include "graphics/zbuffer.h"

// The run-length blitters that draw through a palette table without the
// alpha buffer (the class names are the RTTI's; YRpp Blitters/ has the
// plain blitters they are named after). Each draws one line of a
// compressed shape: in the source a zero byte is followed by the length of
// a transparent run, any other byte is one pixel. `line` pixels at the
// start of the source are passed over first (the part of the line left of
// the clip): when the last transparent run reaches past them, the
// destination (and the depth word) moves on by the overshoot and `len`
// shrinks by it. Then `len` pixels are drawn: a transparent run moves the
// destination on (even past `len`), an opaque pixel goes through the
// class's operation.
//
// The depth classes (...ZRead, ...ZReadWarp, ...ZReadWrite) walk the depth
// buffer's ring (ZBuffer::Instance, graphics/zbuffer.h) from `zbuf` and a
// row of signed depth-adjust bytes from `zadjust`, one of each per pixel:
// a pixel is in front when `zbase` less its adjust byte is below the depth
// word (zero extended, compared signed). The depth pointer is wrapped
// around the ring's end after every step, and once after the pixels
// passed over at the start; the adjust bytes are not moved for those.
//
// Every class has the three slots of RLEBlitter (graphics/blitters.h): the
// deleting destructor (one body, 32 bytes, in all of them), Blit_Copy, and
// Blit_Copy_Tinted, which hands its first ten words to slot 1 and drops
// the tint (one body, 58 bytes, in all of them). The constructors are
// inline in ConvertClass::AllocateBlitters and only store their arguments.
//
// The classes with the alpha buffer (...Alpha, ...AlphaZRead,
// ...AlphaZReadWarp, ...AlphaZReadWrite; vtables 0x7E5360 to 0x7E5470) are
// in graphics/rlealphablitters.h (wave 11b; not made by rle_gen.py).

// Not a game function: the pixels passed over at the start of a line.
// Answers how far the last transparent run overshot (0 when `line` is not
// positive: nothing is read then).
inline int RLE_Skip(unsigned char const *& src, int line)
{
	if (line <= 0) {
		return 0;
	}
	do {
		unsigned char const value = *src++;
		if (value == 0) {
			line -= *src++;
		} else {
			--line;
		}
	} while (line > 0);
	return -line;
}

// Not a game function: the walk every class without depth test is.
template <typename T, typename Op>
void RLE_Copy(T * out, unsigned char const * src, int len, int line, Op op)
{
	int const over = RLE_Skip(src, line);
	out += over;
	len -= over;
	while (len > 0) {
		unsigned const index = *src++;
		if (index == 0) {
			unsigned const run = *src++;
			out += run;
			len -= static_cast<int>(run);
		} else {
			op(out, index);
			++out;
			--len;
		}
	}
}

// How a depth class treats the depth buffer.
enum class RLEDepth
{
	Read,               // tested only
	Write,              // tested, and the pixel's depth stored when drawn
	WriteTwoAdjust,     // as Write, but two adjust bytes a pixel: the first tested, the second stored
	WriteRunsKeepDepth, // as Write, but a transparent run leaves the depth word and the adjust byte alone
};

// Not a game function: the walk every depth class is.
template <typename T, typename Op>
void RLE_Copy_Depth(T * out, unsigned char const * src, int len, int line, int zbase, unsigned short * zbuf,
	unsigned char const * zadjust, RLEDepth mode, Op op)
{
	if (line > 0) {
		int const over = RLE_Skip(src, line);
		out += over;
		len -= over;
		zbuf = ZBuffer::Instance->AdjustPointer(zbuf + over);
	}
	while (len > 0) {
		unsigned const index = *src++;
		if (index == 0) {
			unsigned const run = *src++;
			out += run;
			len -= static_cast<int>(run);
			if (mode != RLEDepth::WriteRunsKeepDepth) {
				zbuf += run;
				zadjust += run;
			}
		} else {
			int const depth = zbase - static_cast<signed char>(*zadjust);
			bool const front = depth < static_cast<int>(static_cast<unsigned>(*zbuf));
			if (mode == RLEDepth::WriteTwoAdjust) {
				if (front) {
					op(out, index);
					*zbuf = static_cast<unsigned short>(zbase - static_cast<signed char>(zadjust[1]));
				}
				zadjust += 2;
			} else {
				if (front) {
					op(out, index);
					if (mode != RLEDepth::Read) {
						*zbuf = static_cast<unsigned short>(depth);
					}
				}
				++zadjust;
			}
			++out;
			++zbuf;
			--len;
		}
		zbuf = ZBuffer::Instance->AdjustPointer(zbuf);
	}
}

// Run-length copy: the source byte indexes PaletteData.
// Vtables: unsigned char at 0x7E5B00, unsigned short at 0x7E55C0.
template <typename T>
class RLEBlitTransXlat final : public RLEBlitter
{
public:
	explicit RLEBlitTransXlat(T * data) : PaletteData(data) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x499D80 RLEBlitTransXlat<unsigned char>::~RLEBlitTransXlat() (deleting)
	// gamemd 0x49A760 RLEBlitTransXlat<unsigned short>::~RLEBlitTransXlat() (deleting)
	~RLEBlitTransXlat() override {}

	// gamemd 0x491820 RLEBlitTransXlat<unsigned char>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	// gamemd 0x4960A0 RLEBlitTransXlat<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)zbase; (void)zbuf; (void)abuf; (void)alvl; (void)warp; (void)zadjust;
		RLE_Copy(static_cast<T *>(dst), src, len, line, [this](T * out, unsigned index) {
			(void)index;
			*out = PaletteData[index];
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x4918A0 RLEBlitTransXlat<unsigned char>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	// gamemd 0x496130 RLEBlitTransXlat<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData; // +0x04
};

// Run-length copy: the source byte goes through the byte table Remap points
// at and the result indexes PaletteData; the table's address is fetched once,
// before anything else.
// Vtables: unsigned char at 0x7E5AF0, unsigned short at 0x7E55B0.
template <typename T>
class RLEBlitTransZRemapXlat final : public RLEBlitter
{
public:
	RLEBlitTransZRemapXlat(unsigned char ** remap, T * data) : Remap(remap), PaletteData(data) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x499DC0 RLEBlitTransZRemapXlat<unsigned char>::~RLEBlitTransZRemapXlat() (deleting)
	// gamemd 0x49A780 RLEBlitTransZRemapXlat<unsigned short>::~RLEBlitTransZRemapXlat() (deleting)
	~RLEBlitTransZRemapXlat() override {}

	// gamemd 0x4918E0 RLEBlitTransZRemapXlat<unsigned char>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	// gamemd 0x496170 RLEBlitTransZRemapXlat<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)zbase; (void)zbuf; (void)abuf; (void)alvl; (void)warp; (void)zadjust;
		unsigned char const * const remap = *Remap;
		RLE_Copy(static_cast<T *>(dst), src, len, line, [this, remap](T * out, unsigned index) {
			(void)index;
			*out = PaletteData[remap[index]];
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x491970 RLEBlitTransZRemapXlat<unsigned char>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	// gamemd 0x496210 RLEBlitTransZRemapXlat<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	unsigned char ** Remap; // +0x04  where the byte table's address is kept
	T * PaletteData;        // +0x08
};

// Run-length copy: the pixel underneath is halved (shifted right one bit and
// masked); the source byte only says where.
// Only the unsigned short class exists in the executable. Vtable: unsigned short at 0x7E55A0.
template <typename T>
class RLEBlitTransDarken final : public RLEBlitter
{
public:
	explicit RLEBlitTransDarken(unsigned short mask) : Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A7A0 RLEBlitTransDarken<unsigned short>::~RLEBlitTransDarken() (deleting)
	~RLEBlitTransDarken() override {}

	// gamemd 0x496250 RLEBlitTransDarken<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)zbase; (void)zbuf; (void)abuf; (void)alvl; (void)warp; (void)zadjust;
		RLE_Copy(static_cast<T *>(dst), src, len, line, [this](T * out, unsigned index) {
			(void)index;
			*out = static_cast<T>((*out >> 1) & Mask);
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x4962D0 RLEBlitTransDarken<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	unsigned short Mask; // +0x04
};

// Run-length copy: a quarter of the palette colour plus three quarters of the
// pixel underneath.
// Only the unsigned short class exists in the executable. Vtable: unsigned short at 0x7E5590.
template <typename T>
class RLEBlitTransLucent75 final : public RLEBlitter
{
public:
	RLEBlitTransLucent75(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A7C0 RLEBlitTransLucent75<unsigned short>::~RLEBlitTransLucent75() (deleting)
	~RLEBlitTransLucent75() override {}

	// gamemd 0x496310 RLEBlitTransLucent75<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)zbase; (void)zbuf; (void)abuf; (void)alvl; (void)warp; (void)zadjust;
		RLE_Copy(static_cast<T *>(dst), src, len, line, [this](T * out, unsigned index) {
			(void)index;
			*out = static_cast<T>(((PaletteData[index] >> 2) & Mask) + ((*out >> 2) & Mask) * 3);
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x4963B0 RLEBlitTransLucent75<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08
};

// Run-length copy: half the palette colour plus half the pixel underneath.
// Only the unsigned short class exists in the executable. Vtable: unsigned short at 0x7E5580.
template <typename T>
class RLEBlitTransLucent50 final : public RLEBlitter
{
public:
	RLEBlitTransLucent50(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A7E0 RLEBlitTransLucent50<unsigned short>::~RLEBlitTransLucent50() (deleting)
	~RLEBlitTransLucent50() override {}

	// gamemd 0x4963F0 RLEBlitTransLucent50<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)zbase; (void)zbuf; (void)abuf; (void)alvl; (void)warp; (void)zadjust;
		RLE_Copy(static_cast<T *>(dst), src, len, line, [this](T * out, unsigned index) {
			(void)index;
			*out = static_cast<T>(((PaletteData[index] >> 1) & Mask) + ((*out >> 1) & Mask));
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x496490 RLEBlitTransLucent50<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08
};

// Run-length copy: three quarters of the palette colour plus a quarter of the
// pixel underneath.
// Only the unsigned short class exists in the executable. Vtable: unsigned short at 0x7E5570.
template <typename T>
class RLEBlitTransLucent25 final : public RLEBlitter
{
public:
	RLEBlitTransLucent25(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A800 RLEBlitTransLucent25<unsigned short>::~RLEBlitTransLucent25() (deleting)
	~RLEBlitTransLucent25() override {}

	// gamemd 0x4964D0 RLEBlitTransLucent25<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)zbase; (void)zbuf; (void)abuf; (void)alvl; (void)warp; (void)zadjust;
		RLE_Copy(static_cast<T *>(dst), src, len, line, [this](T * out, unsigned index) {
			(void)index;
			*out = static_cast<T>(((PaletteData[index] >> 2) & Mask) * 3 + ((*out >> 2) & Mask));
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x496570 RLEBlitTransLucent25<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08
};

// Run-length copy: the pixel underneath is replaced by its own entry in
// RemapDest; the source byte only says where.
// Only the unsigned char class exists in the executable. Vtable: unsigned char at 0x7E5AE0.
template <typename T>
class RLEBlitTransRemapDest final : public RLEBlitter
{
public:
	explicit RLEBlitTransRemapDest(T * data) : RemapDest(data) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x499DE0 RLEBlitTransRemapDest<unsigned char>::~RLEBlitTransRemapDest() (deleting)
	~RLEBlitTransRemapDest() override {}

	// gamemd 0x4919B0 RLEBlitTransRemapDest<unsigned char>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)zbase; (void)zbuf; (void)abuf; (void)alvl; (void)warp; (void)zadjust;
		RLE_Copy(static_cast<T *>(dst), src, len, line, [this](T * out, unsigned index) {
			(void)index;
			*out = RemapDest[*out];
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x491A30 RLEBlitTransRemapDest<unsigned char>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * RemapDest; // +0x04  indexed by the destination pixel
};

// Run-length copy: the source byte goes through RemapData and the result
// indexes PaletteData.
// Only the unsigned char class exists in the executable. Vtable: unsigned char at 0x7E5AD0.
template <typename T>
class RLEBlitTransRemapXlat final : public RLEBlitter
{
public:
	RLEBlitTransRemapXlat(T * remap, T * palette) : RemapData(remap), PaletteData(palette) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x499E00 RLEBlitTransRemapXlat<unsigned char>::~RLEBlitTransRemapXlat() (deleting)
	~RLEBlitTransRemapXlat() override {}

	// gamemd 0x491A70 RLEBlitTransRemapXlat<unsigned char>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)zbase; (void)zbuf; (void)abuf; (void)alvl; (void)warp; (void)zadjust;
		RLE_Copy(static_cast<T *>(dst), src, len, line, [this](T * out, unsigned index) {
			(void)index;
			*out = PaletteData[RemapData[index]];
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x491B00 RLEBlitTransRemapXlat<unsigned char>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * RemapData;   // +0x04
	T * PaletteData; // +0x08
};

// Run-length copy: the source byte indexes PaletteData. A pixel is drawn only
// in front of the depth buffer.
// Vtables: unsigned char at 0x7E5AC0, unsigned short at 0x7E5560.
template <typename T>
class RLEBlitTransXlatZRead final : public RLEBlitter
{
public:
	explicit RLEBlitTransXlatZRead(T * data) : PaletteData(data) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x499E20 RLEBlitTransXlatZRead<unsigned char>::~RLEBlitTransXlatZRead() (deleting)
	// gamemd 0x49A820 RLEBlitTransXlatZRead<unsigned short>::~RLEBlitTransXlatZRead() (deleting)
	~RLEBlitTransXlatZRead() override {}

	// gamemd 0x491B40 RLEBlitTransXlatZRead<unsigned char>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	// gamemd 0x4965B0 RLEBlitTransXlatZRead<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)abuf; (void)alvl; (void)warp;
		RLE_Copy_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, zadjust, RLEDepth::Read, [this](T * out, unsigned index) {
			(void)index;
			*out = PaletteData[index];
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x491C10 RLEBlitTransXlatZRead<unsigned char>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	// gamemd 0x496690 RLEBlitTransXlatZRead<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData; // +0x04
};

// Run-length copy: the source byte goes through the byte table Remap points
// at and the result indexes PaletteData; the table's address is fetched once,
// before anything else. A pixel is drawn only in front of the depth buffer.
// Vtables: unsigned char at 0x7E5AB0, unsigned short at 0x7E5550.
template <typename T>
class RLEBlitTransZRemapXlatZRead final : public RLEBlitter
{
public:
	RLEBlitTransZRemapXlatZRead(unsigned char ** remap, T * data) : Remap(remap), PaletteData(data) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x499E40 RLEBlitTransZRemapXlatZRead<unsigned char>::~RLEBlitTransZRemapXlatZRead() (deleting)
	// gamemd 0x49A840 RLEBlitTransZRemapXlatZRead<unsigned short>::~RLEBlitTransZRemapXlatZRead() (deleting)
	~RLEBlitTransZRemapXlatZRead() override {}

	// gamemd 0x491C50 RLEBlitTransZRemapXlatZRead<unsigned char>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	// gamemd 0x4966D0 RLEBlitTransZRemapXlatZRead<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)abuf; (void)alvl; (void)warp;
		unsigned char const * const remap = *Remap;
		RLE_Copy_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, zadjust, RLEDepth::Read, [this, remap](T * out, unsigned index) {
			(void)index;
			*out = PaletteData[remap[index]];
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x491D50 RLEBlitTransZRemapXlatZRead<unsigned char>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	// gamemd 0x4967E0 RLEBlitTransZRemapXlatZRead<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	unsigned char ** Remap; // +0x04  where the byte table's address is kept
	T * PaletteData;        // +0x08
};

// Run-length copy: the pixel underneath is halved (shifted right one bit and
// masked); the source byte only says where. A pixel is drawn only in front of
// the depth buffer.
// Only the unsigned short class exists in the executable. Vtable: unsigned short at 0x7E5540.
template <typename T>
class RLEBlitTransDarkenZRead final : public RLEBlitter
{
public:
	explicit RLEBlitTransDarkenZRead(unsigned short mask) : Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A860 RLEBlitTransDarkenZRead<unsigned short>::~RLEBlitTransDarkenZRead() (deleting)
	~RLEBlitTransDarkenZRead() override {}

	// gamemd 0x496820 RLEBlitTransDarkenZRead<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)abuf; (void)alvl; (void)warp;
		RLE_Copy_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, zadjust, RLEDepth::Read, [this](T * out, unsigned index) {
			(void)index;
			*out = static_cast<T>((*out >> 1) & Mask);
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x4968F0 RLEBlitTransDarkenZRead<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	unsigned short Mask; // +0x04
};

// Run-length copy: a quarter of the palette colour plus three quarters of the
// pixel underneath. A pixel is drawn only in front of the depth buffer.
// Only the unsigned short class exists in the executable. Vtable: unsigned short at 0x7E5530.
template <typename T>
class RLEBlitTransLucent75ZRead final : public RLEBlitter
{
public:
	RLEBlitTransLucent75ZRead(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A880 RLEBlitTransLucent75ZRead<unsigned short>::~RLEBlitTransLucent75ZRead() (deleting)
	~RLEBlitTransLucent75ZRead() override {}

	// gamemd 0x496930 RLEBlitTransLucent75ZRead<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)abuf; (void)alvl; (void)warp;
		RLE_Copy_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, zadjust, RLEDepth::Read, [this](T * out, unsigned index) {
			(void)index;
			*out = static_cast<T>(((PaletteData[index] >> 2) & Mask) + ((*out >> 2) & Mask) * 3);
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x496A40 RLEBlitTransLucent75ZRead<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08
};

// Run-length copy: half the palette colour plus half the pixel underneath. A
// pixel is drawn only in front of the depth buffer.
// Only the unsigned short class exists in the executable. Vtable: unsigned short at 0x7E5520.
template <typename T>
class RLEBlitTransLucent50ZRead final : public RLEBlitter
{
public:
	RLEBlitTransLucent50ZRead(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A8A0 RLEBlitTransLucent50ZRead<unsigned short>::~RLEBlitTransLucent50ZRead() (deleting)
	~RLEBlitTransLucent50ZRead() override {}

	// gamemd 0x496A80 RLEBlitTransLucent50ZRead<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)abuf; (void)alvl; (void)warp;
		RLE_Copy_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, zadjust, RLEDepth::Read, [this](T * out, unsigned index) {
			(void)index;
			*out = static_cast<T>(((PaletteData[index] >> 1) & Mask) + ((*out >> 1) & Mask));
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x496B80 RLEBlitTransLucent50ZRead<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08
};

// Run-length copy: three quarters of the palette colour plus a quarter of the
// pixel underneath. A pixel is drawn only in front of the depth buffer.
// Only the unsigned short class exists in the executable. Vtable: unsigned short at 0x7E5510.
template <typename T>
class RLEBlitTransLucent25ZRead final : public RLEBlitter
{
public:
	RLEBlitTransLucent25ZRead(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A8C0 RLEBlitTransLucent25ZRead<unsigned short>::~RLEBlitTransLucent25ZRead() (deleting)
	~RLEBlitTransLucent25ZRead() override {}

	// gamemd 0x496BC0 RLEBlitTransLucent25ZRead<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)abuf; (void)alvl; (void)warp;
		RLE_Copy_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, zadjust, RLEDepth::Read, [this](T * out, unsigned index) {
			(void)index;
			*out = static_cast<T>(((PaletteData[index] >> 2) & Mask) * 3 + ((*out >> 2) & Mask));
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x496CD0 RLEBlitTransLucent25ZRead<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08
};

// Run-length copy: the pixel underneath is replaced by its own entry in
// RemapDest; the source byte only says where. A pixel is drawn only in front
// of the depth buffer.
// Only the unsigned char class exists in the executable. Vtable: unsigned char at 0x7E5AA0.
template <typename T>
class RLEBlitTransRemapDestZRead final : public RLEBlitter
{
public:
	explicit RLEBlitTransRemapDestZRead(T * data) : RemapDest(data) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x499E60 RLEBlitTransRemapDestZRead<unsigned char>::~RLEBlitTransRemapDestZRead() (deleting)
	~RLEBlitTransRemapDestZRead() override {}

	// gamemd 0x491D90 RLEBlitTransRemapDestZRead<unsigned char>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)abuf; (void)alvl; (void)warp;
		RLE_Copy_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, zadjust, RLEDepth::Read, [this](T * out, unsigned index) {
			(void)index;
			*out = RemapDest[*out];
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x491E60 RLEBlitTransRemapDestZRead<unsigned char>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * RemapDest; // +0x04  indexed by the destination pixel
};

// Run-length copy: the source byte goes through RemapData and the result
// indexes PaletteData. A pixel is drawn only in front of the depth buffer.
// Only the unsigned char class exists in the executable. Vtable: unsigned char at 0x7E5A90.
template <typename T>
class RLEBlitTransRemapXlatZRead final : public RLEBlitter
{
public:
	RLEBlitTransRemapXlatZRead(T * remap, T * palette) : RemapData(remap), PaletteData(palette) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x499E80 RLEBlitTransRemapXlatZRead<unsigned char>::~RLEBlitTransRemapXlatZRead() (deleting)
	~RLEBlitTransRemapXlatZRead() override {}

	// gamemd 0x491EA0 RLEBlitTransRemapXlatZRead<unsigned char>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)abuf; (void)alvl; (void)warp;
		RLE_Copy_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, zadjust, RLEDepth::Read, [this](T * out, unsigned index) {
			(void)index;
			*out = PaletteData[RemapData[index]];
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x491F90 RLEBlitTransRemapXlatZRead<unsigned char>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * RemapData;   // +0x04
	T * PaletteData; // +0x08
};

// Run-length copy: a quarter of the palette colour plus three quarters of the
// pixel underneath. A pixel is drawn only in front of the depth buffer; the
// pixel "underneath" is read `warp` pixels away from the one written.
// Only the unsigned short class exists in the executable. Vtable: unsigned short at 0x7E5500.
template <typename T>
class RLEBlitTransLucent75ZReadWarp final : public RLEBlitter
{
public:
	RLEBlitTransLucent75ZReadWarp(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A8E0 RLEBlitTransLucent75ZReadWarp<unsigned short>::~RLEBlitTransLucent75ZReadWarp() (deleting)
	~RLEBlitTransLucent75ZReadWarp() override {}

	// gamemd 0x496D10 RLEBlitTransLucent75ZReadWarp<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)abuf; (void)alvl;
		RLE_Copy_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, zadjust, RLEDepth::Read, [this, warp](T * out, unsigned index) {
			(void)index;
			*out = static_cast<T>(((PaletteData[index] >> 2) & Mask) + ((out[warp] >> 2) & Mask) * 3);
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x496E20 RLEBlitTransLucent75ZReadWarp<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08
};

// Run-length copy: half the palette colour plus half the pixel underneath. A
// pixel is drawn only in front of the depth buffer; the pixel "underneath" is
// read `warp` pixels away from the one written.
// Only the unsigned short class exists in the executable. Vtable: unsigned short at 0x7E54F0.
template <typename T>
class RLEBlitTransLucent50ZReadWarp final : public RLEBlitter
{
public:
	RLEBlitTransLucent50ZReadWarp(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A900 RLEBlitTransLucent50ZReadWarp<unsigned short>::~RLEBlitTransLucent50ZReadWarp() (deleting)
	~RLEBlitTransLucent50ZReadWarp() override {}

	// gamemd 0x496E60 RLEBlitTransLucent50ZReadWarp<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)abuf; (void)alvl;
		RLE_Copy_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, zadjust, RLEDepth::Read, [this, warp](T * out, unsigned index) {
			(void)index;
			*out = static_cast<T>(((PaletteData[index] >> 1) & Mask) + ((out[warp] >> 1) & Mask));
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x496F70 RLEBlitTransLucent50ZReadWarp<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08
};

// Run-length copy: three quarters of the palette colour plus a quarter of the
// pixel underneath. A pixel is drawn only in front of the depth buffer; the
// pixel "underneath" is read `warp` pixels away from the one written.
// Only the unsigned short class exists in the executable. Vtable: unsigned short at 0x7E54E0.
template <typename T>
class RLEBlitTransLucent25ZReadWarp final : public RLEBlitter
{
public:
	RLEBlitTransLucent25ZReadWarp(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A920 RLEBlitTransLucent25ZReadWarp<unsigned short>::~RLEBlitTransLucent25ZReadWarp() (deleting)
	~RLEBlitTransLucent25ZReadWarp() override {}

	// gamemd 0x496FB0 RLEBlitTransLucent25ZReadWarp<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)abuf; (void)alvl;
		RLE_Copy_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, zadjust, RLEDepth::Read, [this, warp](T * out, unsigned index) {
			(void)index;
			*out = static_cast<T>(((PaletteData[index] >> 2) & Mask) * 3 + ((out[warp] >> 2) & Mask));
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x4970C0 RLEBlitTransLucent25ZReadWarp<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08
};

// Run-length copy: the source byte indexes PaletteData. A pixel is drawn only
// in front of the depth buffer, and its depth is stored there.
// Vtables: unsigned char at 0x7E5A80, unsigned short at 0x7E54D0.
template <typename T>
class RLEBlitTransXlatZReadWrite final : public RLEBlitter
{
public:
	explicit RLEBlitTransXlatZReadWrite(T * data) : PaletteData(data) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x499EA0 RLEBlitTransXlatZReadWrite<unsigned char>::~RLEBlitTransXlatZReadWrite() (deleting)
	// gamemd 0x49A940 RLEBlitTransXlatZReadWrite<unsigned short>::~RLEBlitTransXlatZReadWrite() (deleting)
	~RLEBlitTransXlatZReadWrite() override {}

	// gamemd 0x491FD0 RLEBlitTransXlatZReadWrite<unsigned char>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	// gamemd 0x497100 RLEBlitTransXlatZReadWrite<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)abuf; (void)alvl; (void)warp;
		RLE_Copy_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, zadjust, RLEDepth::Write, [this](T * out, unsigned index) {
			(void)index;
			*out = PaletteData[index];
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x4920C0 RLEBlitTransXlatZReadWrite<unsigned char>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	// gamemd 0x4971F0 RLEBlitTransXlatZReadWrite<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData; // +0x04
};

// Run-length copy: the source byte goes through the byte table Remap points
// at and the result indexes PaletteData; the table's address is fetched once,
// before anything else. A pixel is drawn only in front of the depth buffer,
// and a depth is stored there. Quirk kept: every drawn or hidden pixel uses
// up two depth-adjust bytes, the first for the test and the second for the
// stored depth.
// Vtables: unsigned char at 0x7E5A70, unsigned short at 0x7E54C0.
template <typename T>
class RLEBlitTransZRemapXlatZReadWrite final : public RLEBlitter
{
public:
	RLEBlitTransZRemapXlatZReadWrite(unsigned char ** remap, T * data) : Remap(remap), PaletteData(data) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x499EC0 RLEBlitTransZRemapXlatZReadWrite<unsigned char>::~RLEBlitTransZRemapXlatZReadWrite() (deleting)
	// gamemd 0x49A960 RLEBlitTransZRemapXlatZReadWrite<unsigned short>::~RLEBlitTransZRemapXlatZReadWrite() (deleting)
	~RLEBlitTransZRemapXlatZReadWrite() override {}

	// gamemd 0x492100 RLEBlitTransZRemapXlatZReadWrite<unsigned char>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	// gamemd 0x497230 RLEBlitTransZRemapXlatZReadWrite<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)abuf; (void)alvl; (void)warp;
		unsigned char const * const remap = *Remap;
		RLE_Copy_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, zadjust, RLEDepth::WriteTwoAdjust, [this, remap](T * out, unsigned index) {
			(void)index;
			*out = PaletteData[remap[index]];
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x492210 RLEBlitTransZRemapXlatZReadWrite<unsigned char>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	// gamemd 0x497350 RLEBlitTransZRemapXlatZReadWrite<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	unsigned char ** Remap; // +0x04  where the byte table's address is kept
	T * PaletteData;        // +0x08
};

// Run-length copy: the pixel underneath is halved (shifted right one bit and
// masked); the source byte only says where. A pixel is drawn only in front of
// the depth buffer, and its depth is stored there.
// Only the unsigned short class exists in the executable. Vtable: unsigned short at 0x7E54B0.
template <typename T>
class RLEBlitTransDarkenZReadWrite final : public RLEBlitter
{
public:
	explicit RLEBlitTransDarkenZReadWrite(unsigned short mask) : Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A980 RLEBlitTransDarkenZReadWrite<unsigned short>::~RLEBlitTransDarkenZReadWrite() (deleting)
	~RLEBlitTransDarkenZReadWrite() override {}

	// gamemd 0x497390 RLEBlitTransDarkenZReadWrite<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)abuf; (void)alvl; (void)warp;
		RLE_Copy_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, zadjust, RLEDepth::Write, [this](T * out, unsigned index) {
			(void)index;
			*out = static_cast<T>((*out >> 1) & Mask);
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x497470 RLEBlitTransDarkenZReadWrite<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	unsigned short Mask; // +0x04
};

// Run-length copy: a quarter of the palette colour plus three quarters of the
// pixel underneath. A pixel is drawn only in front of the depth buffer, and
// its depth is stored there. Quirk kept: a transparent run moves only the
// destination; the depth word and the depth-adjust byte stay where they are.
// Only the unsigned short class exists in the executable. Vtable: unsigned short at 0x7E54A0.
template <typename T>
class RLEBlitTransLucent75ZReadWrite final : public RLEBlitter
{
public:
	RLEBlitTransLucent75ZReadWrite(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A9A0 RLEBlitTransLucent75ZReadWrite<unsigned short>::~RLEBlitTransLucent75ZReadWrite() (deleting)
	~RLEBlitTransLucent75ZReadWrite() override {}

	// gamemd 0x4974B0 RLEBlitTransLucent75ZReadWrite<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)abuf; (void)alvl; (void)warp;
		RLE_Copy_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, zadjust, RLEDepth::WriteRunsKeepDepth, [this](T * out, unsigned index) {
			(void)index;
			*out = static_cast<T>(((PaletteData[index] >> 2) & Mask) + ((*out >> 2) & Mask) * 3);
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x4975D0 RLEBlitTransLucent75ZReadWrite<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08
};

// Run-length copy: half the palette colour plus half the pixel underneath. A
// pixel is drawn only in front of the depth buffer, and its depth is stored
// there.
// Only the unsigned short class exists in the executable. Vtable: unsigned short at 0x7E5490.
template <typename T>
class RLEBlitTransLucent50ZReadWrite final : public RLEBlitter
{
public:
	RLEBlitTransLucent50ZReadWrite(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A9C0 RLEBlitTransLucent50ZReadWrite<unsigned short>::~RLEBlitTransLucent50ZReadWrite() (deleting)
	~RLEBlitTransLucent50ZReadWrite() override {}

	// gamemd 0x497610 RLEBlitTransLucent50ZReadWrite<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)abuf; (void)alvl; (void)warp;
		RLE_Copy_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, zadjust, RLEDepth::Write, [this](T * out, unsigned index) {
			(void)index;
			*out = static_cast<T>(((PaletteData[index] >> 1) & Mask) + ((*out >> 1) & Mask));
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x497720 RLEBlitTransLucent50ZReadWrite<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08
};

// Run-length copy: three quarters of the palette colour plus a quarter of the
// pixel underneath. A pixel is drawn only in front of the depth buffer, and
// its depth is stored there. Quirk kept: a transparent run moves only the
// destination; the depth word and the depth-adjust byte stay where they are.
// Only the unsigned short class exists in the executable. Vtable: unsigned short at 0x7E5480.
template <typename T>
class RLEBlitTransLucent25ZReadWrite final : public RLEBlitter
{
public:
	RLEBlitTransLucent25ZReadWrite(T * data, unsigned short mask) : PaletteData(data), Mask(mask) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x49A9E0 RLEBlitTransLucent25ZReadWrite<unsigned short>::~RLEBlitTransLucent25ZReadWrite() (deleting)
	~RLEBlitTransLucent25ZReadWrite() override {}

	// gamemd 0x497760 RLEBlitTransLucent25ZReadWrite<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)abuf; (void)alvl; (void)warp;
		RLE_Copy_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, zadjust, RLEDepth::WriteRunsKeepDepth, [this](T * out, unsigned index) {
			(void)index;
			*out = static_cast<T>(((PaletteData[index] >> 2) & Mask) * 3 + ((*out >> 2) & Mask));
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x497880 RLEBlitTransLucent25ZReadWrite<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;     // +0x04
	unsigned short Mask; // +0x08
};

// Run-length copy: the pixel underneath is replaced by its own entry in
// RemapDest; the source byte only says where. A pixel is drawn only in front
// of the depth buffer, and a depth is stored there. Quirk kept: every drawn
// or hidden pixel uses up two depth-adjust bytes, the first for the test and
// the second for the stored depth.
// Only the unsigned char class exists in the executable. Vtable: unsigned char at 0x7E5A60.
template <typename T>
class RLEBlitTransRemapDestZReadWrite final : public RLEBlitter
{
public:
	explicit RLEBlitTransRemapDestZReadWrite(T * data) : RemapDest(data) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x499EE0 RLEBlitTransRemapDestZReadWrite<unsigned char>::~RLEBlitTransRemapDestZReadWrite() (deleting)
	~RLEBlitTransRemapDestZReadWrite() override {}

	// gamemd 0x492250 RLEBlitTransRemapDestZReadWrite<unsigned char>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)abuf; (void)alvl; (void)warp;
		RLE_Copy_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, zadjust, RLEDepth::WriteTwoAdjust, [this](T * out, unsigned index) {
			(void)index;
			*out = RemapDest[*out];
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x492330 RLEBlitTransRemapDestZReadWrite<unsigned char>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * RemapDest; // +0x04  indexed by the destination pixel
};

// Run-length copy: the source byte goes through RemapData and the result
// indexes PaletteData. A pixel is drawn only in front of the depth buffer,
// and its depth is stored there.
// Only the unsigned char class exists in the executable. Vtable: unsigned char at 0x7E5A50.
template <typename T>
class RLEBlitTransRemapXlatZReadWrite final : public RLEBlitter
{
public:
	RLEBlitTransRemapXlatZReadWrite(T * remap, T * palette) : RemapData(remap), PaletteData(palette) {}

	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x499F00 RLEBlitTransRemapXlatZReadWrite<unsigned char>::~RLEBlitTransRemapXlatZReadWrite() (deleting)
	~RLEBlitTransRemapXlatZReadWrite() override {}

	// gamemd 0x492370 RLEBlitTransRemapXlatZReadWrite<unsigned char>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)abuf; (void)alvl; (void)warp;
		RLE_Copy_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, zadjust, RLEDepth::Write, [this](T * out, unsigned index) {
			(void)index;
			*out = PaletteData[RemapData[index]];
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x492480 RLEBlitTransRemapXlatZReadWrite<unsigned char>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * RemapData;   // +0x04
	T * PaletteData; // +0x08
};
