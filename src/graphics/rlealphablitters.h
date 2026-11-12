#pragma once

#include "graphics/abuffer.h"
#include "graphics/blitters.h"
#include "graphics/rleblitters.h"
#include "graphics/xlatblitters.h"
#include "graphics/zbuffer.h"
#include "lighting/alphalightingremapclass.h"

// The run-length blitters that light each pixel through the alpha buffer
// (wave 11b, lower range; the class names are the RTTI's). They walk a
// compressed line as the ones in graphics/rleblitters.h do (RLE_Skip, the
// transparent runs, `len` pixels drawn) and carry the alpha buffer's ring
// (ABuffer::Instance) along from `abuf`, one word per pixel: the word under
// a drawn pixel picks the lighting level, Table[row][word] of the class's
// alpha table (graphics/xlatblitters.h: Blitter_Alpha_Row for the row of
// the brightness word `alvl`, Blitter_Alpha_Level for the level), and the
// level ORed with the pixel's byte indexes PaletteData. The alpha word of a
// pixel that is not drawn (transparent, or behind the depth buffer) is not
// read. The alpha pointer moves with the destination: by the overshoot of
// the pixels passed over at the start, by every transparent run, by one for
// every pixel; it is wrapped round the ring's end after each of those.
//
// The depth classes (...ZRead, ...ZReadWarp, ...ZReadWrite) walk the depth
// buffer and the depth-adjust bytes as RLE_Copy_Depth does in its Read and
// Write modes: one adjust byte per pixel, a transparent run moves the depth
// word and the adjust byte with the destination, the adjust bytes are not
// moved for the pixels passed over at the start. The depth word is wrapped
// before the alpha word after every step.
//
// Only the unsigned short classes exist in the executable. Each has the
// three slots of RLEBlitter: the deleting destructor, which gives the alpha
// table back (AlphaLightingRemapClass::Release, 0x420270) and clears the
// pointer before it restores the base vtable and frees on flag 1 (59 bytes
// in all of them); Blit_Copy; and Blit_Copy_Tinted, which hands its first
// ten words to slot 1 and drops the tint (58 bytes) but for two classes,
// RLEBlitTransXlatAlphaZRead and RLEBlitTransXlatAlphaZReadWrite, whose
// tinted slot is a body of its own: slot 1 with the tint ORed into every
// pixel written. The constructors are inline in
// ConvertClass::AllocateBlitters and only store their arguments; one alpha
// table reference each (FindOrAllocate). MERGE: AllocateBlitters leaves
// their entries (RLEBlitters[21] to [38]) null until
// tests/w10x_convert_test.cpp stops asserting that they are.

// Not a game function: the walk every alpha class without depth test is.
// `op` is handed the destination pixel, the source byte and the alpha word.
template <typename T, typename Op>
void RLE_Copy_Alpha(T * out, unsigned char const * src, int len, int line, unsigned short * abuf, Op op)
{
	if (line > 0) {
		int const over = RLE_Skip(src, line);
		out += over;
		len -= over;
		abuf = ABuffer::Instance->AdjustPointer(abuf + over);
	}
	while (len > 0) {
		unsigned const index = *src++;
		if (index == 0) {
			unsigned const run = *src++;
			out += run;
			abuf += run;
			len -= static_cast<int>(run);
		} else {
			op(out, index, *abuf);
			++out;
			++abuf;
			--len;
		}
		abuf = ABuffer::Instance->AdjustPointer(abuf);
	}
}

// Not a game function: the walk every alpha class with depth test is.
// `write` stores the depth of every pixel drawn (the ...ZReadWrite classes).
template <typename T, typename Op>
void RLE_Copy_Alpha_Depth(T * out, unsigned char const * src, int len, int line, int zbase, unsigned short * zbuf,
	unsigned short * abuf, unsigned char const * zadjust, bool write, Op op)
{
	if (line > 0) {
		int const over = RLE_Skip(src, line);
		out += over;
		len -= over;
		zbuf = ZBuffer::Instance->AdjustPointer(zbuf + over);
		abuf = ABuffer::Instance->AdjustPointer(abuf + over);
	}
	while (len > 0) {
		unsigned const index = *src++;
		if (index == 0) {
			unsigned const run = *src++;
			out += run;
			zbuf += run;
			zadjust += run;
			abuf += run;
			len -= static_cast<int>(run);
		} else {
			int const depth = zbase - static_cast<signed char>(*zadjust);
			if (depth < static_cast<int>(static_cast<unsigned>(*zbuf))) {
				op(out, index, *abuf);
				if (write) {
					*zbuf = static_cast<unsigned short>(depth);
				}
			}
			++zadjust;
			++out;
			++zbuf;
			++abuf;
			--len;
		}
		zbuf = ZBuffer::Instance->AdjustPointer(zbuf);
		abuf = ABuffer::Instance->AdjustPointer(abuf);
	}
}

// Run-length, lit: the source byte, with the lighting level of its alpha word
// in the high byte, indexes PaletteData.
// Vtable: unsigned short at 0x7E5470 (ConvertClass::RLEBlitters[21]).
template <typename T>
class RLEBlitTransXlatAlpha final : public RLEBlitter
{
public:
	RLEBlitTransXlatAlpha(T * data, AlphaLightingRemapClass * remapper) : PaletteData(data), AlphaRemapper(remapper) {}

	// The deleting destructor: gives the alpha table back and clears the
	// pointer, then restores the base vtable and frees on flag 1.
	// gamemd 0x49AA00 RLEBlitTransXlatAlpha<unsigned short>::~RLEBlitTransXlatAlpha() (deleting)
	~RLEBlitTransXlatAlpha() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// gamemd 0x4978C0 RLEBlitTransXlatAlpha<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)zbase; (void)zbuf; (void)warp; (void)zadjust;
		int const row = Blitter_Alpha_Row(alvl);
		RLE_Copy_Alpha(static_cast<T *>(dst), src, len, line, abuf, [this, row](T * out, unsigned index, unsigned short alpha) {
			*out = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, alpha) | index];
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x4979D0 RLEBlitTransXlatAlpha<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;                         // +0x04  the lit pixels, 256 to a level
	AlphaLightingRemapClass * AlphaRemapper; // +0x08  one reference held
};

// Run-length, lit: the source byte goes through the byte table Remap points at,
// and that byte with the lighting level of the alpha word indexes PaletteData;
// the table's address is fetched once, before anything else.
// Vtable: unsigned short at 0x7E5460 (ConvertClass::RLEBlitters[22]).
template <typename T>
class RLEBlitTransZRemapXlatAlpha final : public RLEBlitter
{
public:
	RLEBlitTransZRemapXlatAlpha(unsigned char ** remap, T * data, AlphaLightingRemapClass * remapper)
		: Remap(remap), PaletteData(data), AlphaRemapper(remapper) {}

	// The deleting destructor: gives the alpha table back and clears the
	// pointer, then restores the base vtable and frees on flag 1.
	// gamemd 0x49AA40 RLEBlitTransZRemapXlatAlpha<unsigned short>::~RLEBlitTransZRemapXlatAlpha() (deleting)
	~RLEBlitTransZRemapXlatAlpha() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// gamemd 0x497A10 RLEBlitTransZRemapXlatAlpha<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)zbase; (void)zbuf; (void)warp; (void)zadjust;
		unsigned char const * const remap = *Remap;
		int const row = Blitter_Alpha_Row(alvl);
		RLE_Copy_Alpha(static_cast<T *>(dst), src, len, line, abuf, [this, row, remap](T * out, unsigned index, unsigned short alpha) {
			*out = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, alpha) | remap[index]];
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x497B40 RLEBlitTransZRemapXlatAlpha<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	unsigned char ** Remap;                  // +0x04  where the byte table's address is kept
	T * PaletteData;                         // +0x08  the lit pixels, 256 to a level
	AlphaLightingRemapClass * AlphaRemapper; // +0x0C  one reference held
};

// Run-length, lit: a quarter of the lit palette colour plus three quarters of
// the pixel underneath.
// Vtable: unsigned short at 0x7E5450 (ConvertClass::RLEBlitters[23]).
template <typename T>
class RLEBlitTransLucent75Alpha final : public RLEBlitter
{
public:
	RLEBlitTransLucent75Alpha(T * data, AlphaLightingRemapClass * remapper, unsigned short mask)
		: PaletteData(data), AlphaRemapper(remapper), Mask(mask) {}

	// The deleting destructor: gives the alpha table back and clears the
	// pointer, then restores the base vtable and frees on flag 1.
	// gamemd 0x49AA80 RLEBlitTransLucent75Alpha<unsigned short>::~RLEBlitTransLucent75Alpha() (deleting)
	~RLEBlitTransLucent75Alpha() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// gamemd 0x497B80 RLEBlitTransLucent75Alpha<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)zbase; (void)zbuf; (void)warp; (void)zadjust;
		int const row = Blitter_Alpha_Row(alvl);
		RLE_Copy_Alpha(static_cast<T *>(dst), src, len, line, abuf, [this, row](T * out, unsigned index, unsigned short alpha) {
			unsigned const color = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, alpha) | index];
			unsigned const under = *out;
			*out = static_cast<T>(((color >> 2) & Mask) + ((under >> 2) & Mask) * 3);
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x497CB0 RLEBlitTransLucent75Alpha<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;                         // +0x04  the lit pixels, 256 to a level
	AlphaLightingRemapClass * AlphaRemapper; // +0x08  one reference held
	unsigned short Mask;                     // +0x0C
};

// Run-length, lit: half the lit palette colour plus half the pixel underneath.
// Vtable: unsigned short at 0x7E5440 (ConvertClass::RLEBlitters[24]).
template <typename T>
class RLEBlitTransLucent50Alpha final : public RLEBlitter
{
public:
	RLEBlitTransLucent50Alpha(T * data, AlphaLightingRemapClass * remapper, unsigned short mask)
		: PaletteData(data), AlphaRemapper(remapper), Mask(mask) {}

	// The deleting destructor: gives the alpha table back and clears the
	// pointer, then restores the base vtable and frees on flag 1.
	// gamemd 0x49AAC0 RLEBlitTransLucent50Alpha<unsigned short>::~RLEBlitTransLucent50Alpha() (deleting)
	~RLEBlitTransLucent50Alpha() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// gamemd 0x497CF0 RLEBlitTransLucent50Alpha<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)zbase; (void)zbuf; (void)warp; (void)zadjust;
		int const row = Blitter_Alpha_Row(alvl);
		RLE_Copy_Alpha(static_cast<T *>(dst), src, len, line, abuf, [this, row](T * out, unsigned index, unsigned short alpha) {
			unsigned const color = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, alpha) | index];
			unsigned const under = *out;
			*out = static_cast<T>(((color >> 1) & Mask) + ((under >> 1) & Mask));
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x497E20 RLEBlitTransLucent50Alpha<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;                         // +0x04  the lit pixels, 256 to a level
	AlphaLightingRemapClass * AlphaRemapper; // +0x08  one reference held
	unsigned short Mask;                     // +0x0C
};

// Run-length, lit: three quarters of the lit palette colour plus a quarter of
// the pixel underneath.
// Vtable: unsigned short at 0x7E5430 (ConvertClass::RLEBlitters[25]).
template <typename T>
class RLEBlitTransLucent25Alpha final : public RLEBlitter
{
public:
	RLEBlitTransLucent25Alpha(T * data, AlphaLightingRemapClass * remapper, unsigned short mask)
		: PaletteData(data), AlphaRemapper(remapper), Mask(mask) {}

	// The deleting destructor: gives the alpha table back and clears the
	// pointer, then restores the base vtable and frees on flag 1.
	// gamemd 0x49AB00 RLEBlitTransLucent25Alpha<unsigned short>::~RLEBlitTransLucent25Alpha() (deleting)
	~RLEBlitTransLucent25Alpha() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// gamemd 0x497E60 RLEBlitTransLucent25Alpha<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)zbase; (void)zbuf; (void)warp; (void)zadjust;
		int const row = Blitter_Alpha_Row(alvl);
		RLE_Copy_Alpha(static_cast<T *>(dst), src, len, line, abuf, [this, row](T * out, unsigned index, unsigned short alpha) {
			unsigned const color = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, alpha) | index];
			unsigned const under = *out;
			*out = static_cast<T>(((color >> 2) & Mask) * 3 + ((under >> 2) & Mask));
		});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x497F90 RLEBlitTransLucent25Alpha<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;                         // +0x04  the lit pixels, 256 to a level
	AlphaLightingRemapClass * AlphaRemapper; // +0x08  one reference held
	unsigned short Mask;                     // +0x0C
};

// Run-length, lit: the source byte, with the lighting level of its alpha word
// in the high byte, indexes PaletteData. A pixel is drawn only in front of the
// depth buffer.
// Vtable: unsigned short at 0x7E5420 (ConvertClass::RLEBlitters[26]).
template <typename T>
class RLEBlitTransXlatAlphaZRead final : public RLEBlitter
{
public:
	RLEBlitTransXlatAlphaZRead(T * data, AlphaLightingRemapClass * remapper) : PaletteData(data), AlphaRemapper(remapper) {}

	// The deleting destructor: gives the alpha table back and clears the
	// pointer, then restores the base vtable and frees on flag 1.
	// gamemd 0x49AB40 RLEBlitTransXlatAlphaZRead<unsigned short>::~RLEBlitTransXlatAlphaZRead() (deleting)
	~RLEBlitTransXlatAlphaZRead() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// gamemd 0x497FD0 RLEBlitTransXlatAlphaZRead<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)warp;
		int const row = Blitter_Alpha_Row(alvl);
		RLE_Copy_Alpha_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, abuf, zadjust, false,
			[this, row](T * out, unsigned index, unsigned short alpha) {
				*out = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, alpha) | index];
			});
	}

	// Slot 1 with the tint ORed into every pixel written (a body of its own,
	// not the forwarder of the other classes).
	// gamemd 0x498150 RLEBlitTransXlatAlphaZRead<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)warp;
		int const row = Blitter_Alpha_Row(alvl);
		RLE_Copy_Alpha_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, abuf, zadjust, false,
			[this, row, tint](T * out, unsigned index, unsigned short alpha) {
				*out = static_cast<T>(PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, alpha) | index] | tint);
			});
	}

	T * PaletteData;                         // +0x04  the lit pixels, 256 to a level
	AlphaLightingRemapClass * AlphaRemapper; // +0x08  one reference held
};

// Run-length, lit: the source byte goes through the byte table Remap points at,
// and that byte with the lighting level of the alpha word indexes PaletteData;
// the table's address is fetched once, before anything else. A pixel is drawn
// only in front of the depth buffer.
// Vtable: unsigned short at 0x7E5410 (ConvertClass::RLEBlitters[27]).
template <typename T>
class RLEBlitTransZRemapXlatAlphaZRead final : public RLEBlitter
{
public:
	RLEBlitTransZRemapXlatAlphaZRead(unsigned char ** remap, T * data, AlphaLightingRemapClass * remapper)
		: Remap(remap), PaletteData(data), AlphaRemapper(remapper) {}

	// The deleting destructor: gives the alpha table back and clears the
	// pointer, then restores the base vtable and frees on flag 1.
	// gamemd 0x49AB80 RLEBlitTransZRemapXlatAlphaZRead<unsigned short>::~RLEBlitTransZRemapXlatAlphaZRead() (deleting)
	~RLEBlitTransZRemapXlatAlphaZRead() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// gamemd 0x4982E0 RLEBlitTransZRemapXlatAlphaZRead<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)warp;
		unsigned char const * const remap = *Remap;
		int const row = Blitter_Alpha_Row(alvl);
		RLE_Copy_Alpha_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, abuf, zadjust, false,
			[this, row, remap](T * out, unsigned index, unsigned short alpha) {
				*out = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, alpha) | remap[index]];
			});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x498490 RLEBlitTransZRemapXlatAlphaZRead<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	unsigned char ** Remap;                  // +0x04  where the byte table's address is kept
	T * PaletteData;                         // +0x08  the lit pixels, 256 to a level
	AlphaLightingRemapClass * AlphaRemapper; // +0x0C  one reference held
};

// Run-length, lit: a quarter of the lit palette colour plus three quarters of
// the pixel underneath. A pixel is drawn only in front of the depth buffer.
// Vtable: unsigned short at 0x7E5400 (ConvertClass::RLEBlitters[28]).
template <typename T>
class RLEBlitTransLucent75AlphaZRead final : public RLEBlitter
{
public:
	RLEBlitTransLucent75AlphaZRead(T * data, AlphaLightingRemapClass * remapper, unsigned short mask)
		: PaletteData(data), AlphaRemapper(remapper), Mask(mask) {}

	// The deleting destructor: gives the alpha table back and clears the
	// pointer, then restores the base vtable and frees on flag 1.
	// gamemd 0x49ABC0 RLEBlitTransLucent75AlphaZRead<unsigned short>::~RLEBlitTransLucent75AlphaZRead() (deleting)
	~RLEBlitTransLucent75AlphaZRead() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// gamemd 0x4984D0 RLEBlitTransLucent75AlphaZRead<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)warp;
		int const row = Blitter_Alpha_Row(alvl);
		RLE_Copy_Alpha_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, abuf, zadjust, false,
			[this, row](T * out, unsigned index, unsigned short alpha) {
				unsigned const color = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, alpha) | index];
				unsigned const under = *out;
				*out = static_cast<T>(((color >> 2) & Mask) + ((under >> 2) & Mask) * 3);
			});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x498690 RLEBlitTransLucent75AlphaZRead<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;                         // +0x04  the lit pixels, 256 to a level
	AlphaLightingRemapClass * AlphaRemapper; // +0x08  one reference held
	unsigned short Mask;                     // +0x0C
};

// Run-length, lit: half the lit palette colour plus half the pixel underneath.
// A pixel is drawn only in front of the depth buffer.
// Vtable: unsigned short at 0x7E53F0 (ConvertClass::RLEBlitters[29]).
template <typename T>
class RLEBlitTransLucent50AlphaZRead final : public RLEBlitter
{
public:
	RLEBlitTransLucent50AlphaZRead(T * data, AlphaLightingRemapClass * remapper, unsigned short mask)
		: PaletteData(data), AlphaRemapper(remapper), Mask(mask) {}

	// The deleting destructor: gives the alpha table back and clears the
	// pointer, then restores the base vtable and frees on flag 1.
	// gamemd 0x49AC00 RLEBlitTransLucent50AlphaZRead<unsigned short>::~RLEBlitTransLucent50AlphaZRead() (deleting)
	~RLEBlitTransLucent50AlphaZRead() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// gamemd 0x4986D0 RLEBlitTransLucent50AlphaZRead<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)warp;
		int const row = Blitter_Alpha_Row(alvl);
		RLE_Copy_Alpha_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, abuf, zadjust, false,
			[this, row](T * out, unsigned index, unsigned short alpha) {
				unsigned const color = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, alpha) | index];
				unsigned const under = *out;
				*out = static_cast<T>(((color >> 1) & Mask) + ((under >> 1) & Mask));
			});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x498880 RLEBlitTransLucent50AlphaZRead<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;                         // +0x04  the lit pixels, 256 to a level
	AlphaLightingRemapClass * AlphaRemapper; // +0x08  one reference held
	unsigned short Mask;                     // +0x0C
};

// Run-length, lit: three quarters of the lit palette colour plus a quarter of
// the pixel underneath. A pixel is drawn only in front of the depth buffer.
// Vtable: unsigned short at 0x7E53E0 (ConvertClass::RLEBlitters[30]).
template <typename T>
class RLEBlitTransLucent25AlphaZRead final : public RLEBlitter
{
public:
	RLEBlitTransLucent25AlphaZRead(T * data, AlphaLightingRemapClass * remapper, unsigned short mask)
		: PaletteData(data), AlphaRemapper(remapper), Mask(mask) {}

	// The deleting destructor: gives the alpha table back and clears the
	// pointer, then restores the base vtable and frees on flag 1.
	// gamemd 0x49AC40 RLEBlitTransLucent25AlphaZRead<unsigned short>::~RLEBlitTransLucent25AlphaZRead() (deleting)
	~RLEBlitTransLucent25AlphaZRead() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// gamemd 0x4988C0 RLEBlitTransLucent25AlphaZRead<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)warp;
		int const row = Blitter_Alpha_Row(alvl);
		RLE_Copy_Alpha_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, abuf, zadjust, false,
			[this, row](T * out, unsigned index, unsigned short alpha) {
				unsigned const color = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, alpha) | index];
				unsigned const under = *out;
				*out = static_cast<T>(((color >> 2) & Mask) * 3 + ((under >> 2) & Mask));
			});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x498A80 RLEBlitTransLucent25AlphaZRead<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;                         // +0x04  the lit pixels, 256 to a level
	AlphaLightingRemapClass * AlphaRemapper; // +0x08  one reference held
	unsigned short Mask;                     // +0x0C
};

// Run-length, lit: a quarter of the lit palette colour plus three quarters of
// the pixel underneath. A pixel is drawn only in front of the depth buffer; the
// pixel underneath is read `warp` pixels away from the one written.
// Vtable: unsigned short at 0x7E53D0 (ConvertClass::RLEBlitters[31]).
template <typename T>
class RLEBlitTransLucent75AlphaZReadWarp final : public RLEBlitter
{
public:
	RLEBlitTransLucent75AlphaZReadWarp(T * data, AlphaLightingRemapClass * remapper, unsigned short mask)
		: PaletteData(data), AlphaRemapper(remapper), Mask(mask) {}

	// The deleting destructor: gives the alpha table back and clears the
	// pointer, then restores the base vtable and frees on flag 1.
	// gamemd 0x49AC80 RLEBlitTransLucent75AlphaZReadWarp<unsigned short>::~RLEBlitTransLucent75AlphaZReadWarp() (deleting)
	~RLEBlitTransLucent75AlphaZReadWarp() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// gamemd 0x498AC0 RLEBlitTransLucent75AlphaZReadWarp<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		int const row = Blitter_Alpha_Row(alvl);
		RLE_Copy_Alpha_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, abuf, zadjust, false,
			[this, row, warp](T * out, unsigned index, unsigned short alpha) {
				unsigned const color = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, alpha) | index];
				unsigned const under = out[warp];
				*out = static_cast<T>(((color >> 2) & Mask) + ((under >> 2) & Mask) * 3);
			});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x498C90 RLEBlitTransLucent75AlphaZReadWarp<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;                         // +0x04  the lit pixels, 256 to a level
	AlphaLightingRemapClass * AlphaRemapper; // +0x08  one reference held
	unsigned short Mask;                     // +0x0C
};

// Run-length, lit: half the lit palette colour plus half the pixel underneath.
// A pixel is drawn only in front of the depth buffer; the pixel underneath is
// read `warp` pixels away from the one written.
// Vtable: unsigned short at 0x7E53C0 (ConvertClass::RLEBlitters[32]).
template <typename T>
class RLEBlitTransLucent50AlphaZReadWarp final : public RLEBlitter
{
public:
	RLEBlitTransLucent50AlphaZReadWarp(T * data, AlphaLightingRemapClass * remapper, unsigned short mask)
		: PaletteData(data), AlphaRemapper(remapper), Mask(mask) {}

	// The deleting destructor: gives the alpha table back and clears the
	// pointer, then restores the base vtable and frees on flag 1.
	// gamemd 0x49ACC0 RLEBlitTransLucent50AlphaZReadWarp<unsigned short>::~RLEBlitTransLucent50AlphaZReadWarp() (deleting)
	~RLEBlitTransLucent50AlphaZReadWarp() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// gamemd 0x498CD0 RLEBlitTransLucent50AlphaZReadWarp<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		int const row = Blitter_Alpha_Row(alvl);
		RLE_Copy_Alpha_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, abuf, zadjust, false,
			[this, row, warp](T * out, unsigned index, unsigned short alpha) {
				unsigned const color = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, alpha) | index];
				unsigned const under = out[warp];
				*out = static_cast<T>(((color >> 1) & Mask) + ((under >> 1) & Mask));
			});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x498E90 RLEBlitTransLucent50AlphaZReadWarp<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;                         // +0x04  the lit pixels, 256 to a level
	AlphaLightingRemapClass * AlphaRemapper; // +0x08  one reference held
	unsigned short Mask;                     // +0x0C
};

// Run-length, lit: three quarters of the lit palette colour plus a quarter of
// the pixel underneath. A pixel is drawn only in front of the depth buffer; the
// pixel underneath is read `warp` pixels away from the one written.
// Vtable: unsigned short at 0x7E53B0 (ConvertClass::RLEBlitters[33]).
template <typename T>
class RLEBlitTransLucent25AlphaZReadWarp final : public RLEBlitter
{
public:
	RLEBlitTransLucent25AlphaZReadWarp(T * data, AlphaLightingRemapClass * remapper, unsigned short mask)
		: PaletteData(data), AlphaRemapper(remapper), Mask(mask) {}

	// The deleting destructor: gives the alpha table back and clears the
	// pointer, then restores the base vtable and frees on flag 1.
	// gamemd 0x49AD00 RLEBlitTransLucent25AlphaZReadWarp<unsigned short>::~RLEBlitTransLucent25AlphaZReadWarp() (deleting)
	~RLEBlitTransLucent25AlphaZReadWarp() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// gamemd 0x498ED0 RLEBlitTransLucent25AlphaZReadWarp<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		int const row = Blitter_Alpha_Row(alvl);
		RLE_Copy_Alpha_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, abuf, zadjust, false,
			[this, row, warp](T * out, unsigned index, unsigned short alpha) {
				unsigned const color = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, alpha) | index];
				unsigned const under = out[warp];
				*out = static_cast<T>(((color >> 2) & Mask) * 3 + ((under >> 2) & Mask));
			});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x4990A0 RLEBlitTransLucent25AlphaZReadWarp<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;                         // +0x04  the lit pixels, 256 to a level
	AlphaLightingRemapClass * AlphaRemapper; // +0x08  one reference held
	unsigned short Mask;                     // +0x0C
};

// Run-length, lit: the source byte, with the lighting level of its alpha word
// in the high byte, indexes PaletteData. A pixel is drawn only in front of the
// depth buffer, and its depth is stored when it is.
// Vtable: unsigned short at 0x7E53A0 (ConvertClass::RLEBlitters[34]).
template <typename T>
class RLEBlitTransXlatAlphaZReadWrite final : public RLEBlitter
{
public:
	RLEBlitTransXlatAlphaZReadWrite(T * data, AlphaLightingRemapClass * remapper) : PaletteData(data), AlphaRemapper(remapper) {}

	// The deleting destructor: gives the alpha table back and clears the
	// pointer, then restores the base vtable and frees on flag 1.
	// gamemd 0x49AD40 RLEBlitTransXlatAlphaZReadWrite<unsigned short>::~RLEBlitTransXlatAlphaZReadWrite() (deleting)
	~RLEBlitTransXlatAlphaZReadWrite() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// gamemd 0x4990E0 RLEBlitTransXlatAlphaZReadWrite<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)warp;
		int const row = Blitter_Alpha_Row(alvl);
		RLE_Copy_Alpha_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, abuf, zadjust, true,
			[this, row](T * out, unsigned index, unsigned short alpha) {
				*out = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, alpha) | index];
			});
	}

	// Slot 1 with the tint ORed into every pixel written (a body of its own,
	// not the forwarder of the other classes).
	// gamemd 0x499280 RLEBlitTransXlatAlphaZReadWrite<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)warp;
		int const row = Blitter_Alpha_Row(alvl);
		RLE_Copy_Alpha_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, abuf, zadjust, true,
			[this, row, tint](T * out, unsigned index, unsigned short alpha) {
				*out = static_cast<T>(PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, alpha) | index] | tint);
			});
	}

	T * PaletteData;                         // +0x04  the lit pixels, 256 to a level
	AlphaLightingRemapClass * AlphaRemapper; // +0x08  one reference held
};

// Run-length, lit: the source byte goes through the byte table Remap points at,
// and that byte with the lighting level of the alpha word indexes PaletteData;
// the table's address is fetched once, before anything else. A pixel is drawn
// only in front of the depth buffer, and its depth is stored when it is.
// Vtable: unsigned short at 0x7E5390 (ConvertClass::RLEBlitters[35]).
template <typename T>
class RLEBlitTransZRemapXlatAlphaZReadWrite final : public RLEBlitter
{
public:
	RLEBlitTransZRemapXlatAlphaZReadWrite(unsigned char ** remap, T * data, AlphaLightingRemapClass * remapper)
		: Remap(remap), PaletteData(data), AlphaRemapper(remapper) {}

	// The deleting destructor: gives the alpha table back and clears the
	// pointer, then restores the base vtable and frees on flag 1.
	// gamemd 0x49AD80 RLEBlitTransZRemapXlatAlphaZReadWrite<unsigned short>::~RLEBlitTransZRemapXlatAlphaZReadWrite() (deleting)
	~RLEBlitTransZRemapXlatAlphaZReadWrite() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// gamemd 0x499430 RLEBlitTransZRemapXlatAlphaZReadWrite<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)warp;
		unsigned char const * const remap = *Remap;
		int const row = Blitter_Alpha_Row(alvl);
		RLE_Copy_Alpha_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, abuf, zadjust, true,
			[this, row, remap](T * out, unsigned index, unsigned short alpha) {
				*out = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, alpha) | remap[index]];
			});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x499610 RLEBlitTransZRemapXlatAlphaZReadWrite<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	unsigned char ** Remap;                  // +0x04  where the byte table's address is kept
	T * PaletteData;                         // +0x08  the lit pixels, 256 to a level
	AlphaLightingRemapClass * AlphaRemapper; // +0x0C  one reference held
};

// Run-length, lit: a quarter of the lit palette colour plus three quarters of
// the pixel underneath. A pixel is drawn only in front of the depth buffer, and
// its depth is stored when it is.
// Vtable: unsigned short at 0x7E5380 (ConvertClass::RLEBlitters[36]).
template <typename T>
class RLEBlitTransLucent75AlphaZReadWrite final : public RLEBlitter
{
public:
	RLEBlitTransLucent75AlphaZReadWrite(T * data, AlphaLightingRemapClass * remapper, unsigned short mask)
		: PaletteData(data), AlphaRemapper(remapper), Mask(mask) {}

	// The deleting destructor: gives the alpha table back and clears the
	// pointer, then restores the base vtable and frees on flag 1.
	// gamemd 0x49ADC0 RLEBlitTransLucent75AlphaZReadWrite<unsigned short>::~RLEBlitTransLucent75AlphaZReadWrite() (deleting)
	~RLEBlitTransLucent75AlphaZReadWrite() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// gamemd 0x499650 RLEBlitTransLucent75AlphaZReadWrite<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)warp;
		int const row = Blitter_Alpha_Row(alvl);
		RLE_Copy_Alpha_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, abuf, zadjust, true,
			[this, row](T * out, unsigned index, unsigned short alpha) {
				unsigned const color = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, alpha) | index];
				unsigned const under = *out;
				*out = static_cast<T>(((color >> 2) & Mask) + ((under >> 2) & Mask) * 3);
			});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x499820 RLEBlitTransLucent75AlphaZReadWrite<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;                         // +0x04  the lit pixels, 256 to a level
	AlphaLightingRemapClass * AlphaRemapper; // +0x08  one reference held
	unsigned short Mask;                     // +0x0C
};

// Run-length, lit: half the lit palette colour plus half the pixel underneath.
// A pixel is drawn only in front of the depth buffer, and its depth is stored
// when it is.
// Vtable: unsigned short at 0x7E5370 (ConvertClass::RLEBlitters[37]).
template <typename T>
class RLEBlitTransLucent50AlphaZReadWrite final : public RLEBlitter
{
public:
	RLEBlitTransLucent50AlphaZReadWrite(T * data, AlphaLightingRemapClass * remapper, unsigned short mask)
		: PaletteData(data), AlphaRemapper(remapper), Mask(mask) {}

	// The deleting destructor: gives the alpha table back and clears the
	// pointer, then restores the base vtable and frees on flag 1.
	// gamemd 0x49AE00 RLEBlitTransLucent50AlphaZReadWrite<unsigned short>::~RLEBlitTransLucent50AlphaZReadWrite() (deleting)
	~RLEBlitTransLucent50AlphaZReadWrite() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// gamemd 0x499860 RLEBlitTransLucent50AlphaZReadWrite<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)warp;
		int const row = Blitter_Alpha_Row(alvl);
		RLE_Copy_Alpha_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, abuf, zadjust, true,
			[this, row](T * out, unsigned index, unsigned short alpha) {
				unsigned const color = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, alpha) | index];
				unsigned const under = *out;
				*out = static_cast<T>(((color >> 1) & Mask) + ((under >> 1) & Mask));
			});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x499A50 RLEBlitTransLucent50AlphaZReadWrite<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;                         // +0x04  the lit pixels, 256 to a level
	AlphaLightingRemapClass * AlphaRemapper; // +0x08  one reference held
	unsigned short Mask;                     // +0x0C
};

// Run-length, lit: three quarters of the lit palette colour plus a quarter of
// the pixel underneath. A pixel is drawn only in front of the depth buffer, and
// its depth is stored when it is.
// Vtable: unsigned short at 0x7E5360 (ConvertClass::RLEBlitters[38]).
template <typename T>
class RLEBlitTransLucent25AlphaZReadWrite final : public RLEBlitter
{
public:
	RLEBlitTransLucent25AlphaZReadWrite(T * data, AlphaLightingRemapClass * remapper, unsigned short mask)
		: PaletteData(data), AlphaRemapper(remapper), Mask(mask) {}

	// The deleting destructor: gives the alpha table back and clears the
	// pointer, then restores the base vtable and frees on flag 1.
	// gamemd 0x49AE40 RLEBlitTransLucent25AlphaZReadWrite<unsigned short>::~RLEBlitTransLucent25AlphaZReadWrite() (deleting)
	~RLEBlitTransLucent25AlphaZReadWrite() override
	{
		AlphaLightingRemapClass::Release(AlphaRemapper);
		AlphaRemapper = nullptr;
	}

	// gamemd 0x499A90 RLEBlitTransLucent25AlphaZReadWrite<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *)
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)warp;
		int const row = Blitter_Alpha_Row(alvl);
		RLE_Copy_Alpha_Depth(static_cast<T *>(dst), src, len, line, zbase, zbuf, abuf, zadjust, true,
			[this, row](T * out, unsigned index, unsigned short alpha) {
				unsigned const color = PaletteData[Blitter_Alpha_Level(AlphaRemapper, row, alpha) | index];
				unsigned const under = *out;
				*out = static_cast<T>(((color >> 2) & Mask) * 3 + ((under >> 2) & Mask));
			});
	}

	// Slot 1 again with the same ten words; the tint is dropped.
	// gamemd 0x499C60 RLEBlitTransLucent25AlphaZReadWrite<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int, unsigned char *, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	T * PaletteData;                         // +0x04  the lit pixels, 256 to a level
	AlphaLightingRemapClass * AlphaRemapper; // +0x08  one reference held
	unsigned short Mask;                     // +0x0C
};
