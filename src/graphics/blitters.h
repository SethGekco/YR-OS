#pragma once

#include <cstring>

// The pixel-run blitters: one object per drawing mode and pixel size, each
// copying one run of `len` pixels from `src` to `dst`. Names from YRpp's
// Blitters/Blitter.h, BlitPlain.h and BlitTrans.h. The vtable (0x7E5B88 for
// the base) has five slots: the destructor and four copies.
//
// The parameter counts are the executable's (the `ret` of each slot): Copy
// takes eight words, Copy_Tinted nine, Move seven and Move_Tinted eight.
// YRpp gives Move and Move_Tinted a `warp` word the executable's slots do
// not have.
//
// Only the plain and the transparent blitters are declared; the others
// (translation tables, Z buffer, alpha, translucency) follow with their
// conversions.
class Blitter
{
public:
	// Slot 0 (+0x00). The deleting destructor: restores the base vtable,
	// frees on flag 1.
	// gamemd 0x499CC0 Blitter::~Blitter() (deleting)
	virtual ~Blitter() {}

	// Slot 1 (+0x04).
	virtual void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) = 0;

	// Slot 2 (+0x08).
	virtual void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) = 0;

	// Slot 3 (+0x0C).
	virtual void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) = 0;

	// Slot 4 (+0x10). The eighth word is taken to be the tint (?): no
	// converted slot reads it.
	virtual void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) = 0;
};

// Copies every pixel of the run. T is the pixel: unsigned char (vtable
// 0x7F7BDC) or unsigned short (vtable 0x7F7BC4).
template <typename T>
class BlitPlain final : public Blitter
{
public:
	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x7BC640 BlitPlain<unsigned char>::~BlitPlain() (deleting)
	// gamemd 0x7BC660 BlitPlain<unsigned short>::~BlitPlain() (deleting)
	~BlitPlain() override {}

	// The run as bytes, copied forward: whole dwords (`rep movsd`), then
	// the one to three bytes left over. The byte count is len * sizeof(T)
	// in 32 bits, so a negative len is a huge count in the executable (it
	// runs off the buffers); nothing is copied for one here.
	// gamemd 0x7BC750 BlitPlain<unsigned char>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	// gamemd 0x7BC7F0 BlitPlain<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)zval; (void)zbuf; (void)abuf; (void)alvl; (void)warp;
		ForwardCopy(dst, src, len);
	}

	// The same copy; the tint is not read.
	// gamemd 0x7BC7A0 BlitPlain<unsigned char>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	// gamemd 0x7BC840 BlitPlain<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)zval; (void)zbuf; (void)abuf; (void)alvl; (void)warp; (void)tint;
		ForwardCopy(dst, src, len);
	}

	// The overlap-safe copy (the C runtime's 0x7CA090) of len * sizeof(T)
	// bytes. A negative len is a huge count there too; nothing here.
	// gamemd 0x7BC780 BlitPlain<unsigned char>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	// gamemd 0x7BC820 BlitPlain<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		(void)zval; (void)zbuf; (void)abuf; (void)alvl;
		if (len > 0) {
			std::memmove(dst, src, static_cast<std::size_t>(len) * sizeof(T));
		}
	}

	// gamemd 0x7BC7D0 BlitPlain<unsigned char>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	// gamemd 0x7BC870 BlitPlain<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)zval; (void)zbuf; (void)abuf; (void)alvl; (void)tint;
		if (len > 0) {
			std::memmove(dst, src, static_cast<std::size_t>(len) * sizeof(T));
		}
	}

private:
	// Low addresses first, four bytes at a time, as `rep movsd` followed by
	// `rep movsb` does: with dst inside the source run and ahead of it the
	// copy repeats what it has just written (kept).
	static void ForwardCopy(void * dst, unsigned char const * src, int len)
	{
		if (len <= 0) {
			return;
		}
		unsigned char * out = static_cast<unsigned char *>(dst);
		unsigned const bytes = static_cast<unsigned>(len) * static_cast<unsigned>(sizeof(T));
		for (unsigned dwords = bytes >> 2; dwords != 0; --dwords) {
			unsigned char chunk[4];
			std::memcpy(chunk, src, 4);
			std::memcpy(out, chunk, 4);
			src += 4;
			out += 4;
		}
		for (unsigned rest = bytes & 3; rest != 0; --rest) {
			*out++ = *src++;
		}
	}
};

// Copies the pixels of the run that are not zero (zero is transparent). T
// is the pixel: unsigned char (vtable 0x7F7C0C) or unsigned short (vtable
// 0x7F7BF4).
template <typename T>
class BlitTrans final : public Blitter
{
public:
	// The deleting destructor: restores the base vtable, frees on flag 1.
	// gamemd 0x7BC680 BlitTrans<unsigned char>::~BlitTrans() (deleting)
	// gamemd 0x7BC6A0 BlitTrans<unsigned short>::~BlitTrans() (deleting)
	~BlitTrans() override {}

	// The unsigned short loop runs for len > 0. The unsigned char loop
	// counts len down to zero without that test, so a negative len walks
	// four gigabytes there; nothing is copied for one here.
	// gamemd 0x7BC610 BlitTrans<unsigned char>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	// gamemd 0x7BC890 BlitTrans<unsigned short>::Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int)
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp) override
	{
		(void)zval; (void)zbuf; (void)abuf; (void)alvl; (void)warp;
		unsigned char * out = static_cast<unsigned char *>(dst);
		for (int i = 0; i < len; ++i) {
			T pixel;
			std::memcpy(&pixel, src, sizeof(T));
			if (pixel != 0) {
				std::memcpy(out, &pixel, sizeof(T));
			}
			src += sizeof(T);
			out += sizeof(T);
		}
	}

	// The three others call slot 1 with the first seven words and a zero
	// warp; the caller's warp and tint are dropped.
	// gamemd 0x7BC6F0 BlitTrans<unsigned char>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	// gamemd 0x7BC8F0 BlitTrans<unsigned short>::Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int, unsigned short)
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		(void)warp; (void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x7BC6C0 BlitTrans<unsigned char>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	// gamemd 0x7BC8C0 BlitTrans<unsigned short>::Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int)
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl) override
	{
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}

	// gamemd 0x7BC720 BlitTrans<unsigned char>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	// gamemd 0x7BC920 BlitTrans<unsigned short>::Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, unsigned short)
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		(void)tint;
		Blit_Copy(dst, src, len, zval, zbuf, abuf, alvl, 0);
	}
};

// The base of the run-length blitters, which draw one line of a compressed
// shape (YRpp Blitters/Blitter.h gives the name and the parameters). Its
// vtable (0x7E5BA0) has three slots: the destructor and two copies. The
// parameter counts are the executable's (the `ret` of each slot): Copy takes
// ten words, Copy_Tinted eleven.
//
// ConvertClass (convert/convertclass.h) keeps a table of these and frees
// them through slot 0. Of the 45 class templates that derive from it (the
// 51 RLEBlit... vtables 0x7E5360 to 0x7E5B00) graphics/rleblitters.h has
// the 27 without the alpha buffer (33 vtables); the 18 with it are not
// converted yet.
class RLEBlitter
{
public:
	// Slot 0 (+0x00). The deleting destructor: restores the base vtable,
	// frees on flag 1.
	// gamemd 0x499DA0 RLEBlitter::~RLEBlitter() (deleting)
	virtual ~RLEBlitter() {}

	// Slot 1 (+0x04).
	virtual void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) = 0;

	// Slot 2 (+0x08).
	virtual void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase,
		unsigned short * zbuf, unsigned short * abuf, int alvl, int warp, unsigned char * zadjust,
		unsigned short tint) = 0;
};
