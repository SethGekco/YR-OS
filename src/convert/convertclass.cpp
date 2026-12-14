#include "convert/convertclass.h"

#include "color/colorstruct.h"
#include "drawing/drawing.h"
#include "file/ccfileclass.h"
#include "graphics/surface.h"
#include "graphics/rlealphablitters.h"
#include "graphics/rleblitters.h"
#include "graphics/xlatblitters.h"
#include "library/delta3.h"
#include "library/library.h"
#include "lighting/alphalightingremapclass.h"
#include "runtime/color.h"
#include "runtime/fixes.h"

#include <cstring>
#include <new>


namespace ScreenSurface {

Surface * Primary = nullptr;   // 0x887308
Surface * Alternate = nullptr; // 0x887310

} // namespace ScreenSurface

// Defined by value until the generator emits its initializer (0x48E6A0: the
// empty vector growing by 10).
// gamemd 0x48E6A0 ConvertClass::Array initializer (?)
// gamemd 0x48E6E0 ConvertClass::Array exit routine (?)
DynamicVectorClass<ConvertClass *> ConvertClass::Array; // 0x89ECF8

namespace {

// (?) The "test the depth buffer" bits as each selector reads them: two
// ints in the executable's data, both 0x3000, that only SelectPlainBlitter
// (the first) and SelectRLEBlitter (the second) read. Named by behavior.
unsigned ZReadMaskPlain = 0x3000; // 0x81DC24
unsigned ZReadMaskRLE = 0x3000;   // 0x81DC28

constexpr unsigned Darken = static_cast<unsigned>(BlitterFlags::Darken);
constexpr unsigned Warp = static_cast<unsigned>(BlitterFlags::Warp);
constexpr unsigned ZRemap = static_cast<unsigned>(BlitterFlags::ZRemap);
constexpr unsigned Plain = static_cast<unsigned>(BlitterFlags::Plain);
constexpr unsigned bf_040 = static_cast<unsigned>(BlitterFlags::bf_040);
constexpr unsigned MultiPass = static_cast<unsigned>(BlitterFlags::MultiPass);
constexpr unsigned Alpha = static_cast<unsigned>(BlitterFlags::Alpha);
constexpr unsigned ZReadWrite = static_cast<unsigned>(BlitterFlags::ZReadWrite);
constexpr unsigned bf_8000 = static_cast<unsigned>(BlitterFlags::bf_8000);
constexpr unsigned Zero = static_cast<unsigned>(BlitterFlags::Zero);
constexpr unsigned Nonzero = static_cast<unsigned>(BlitterFlags::Nonzero);

// `color` with its value replaced, as a colour again: ColorToHSV's three
// bytes with a new third one through HsvColor::ToRgb.
ColorStruct WithValue(HSVColor const & hsv, unsigned char value)
{
	HsvColor const changed{hsv.Hue, hsv.Saturation, value};
	ColorStruct rgb;
	changed.ToRgb(&rgb);
	return rgb;
}

// The x86's shifts on a 16-bit and an 8-bit register: the count is taken
// modulo 32, and a count of the register's width or more leaves 0.
unsigned Shr16(unsigned value, int count)
{
	count &= 0x1F;
	return count >= 16 ? 0u : (value & 0xFFFFu) >> count;
}
unsigned Shl8(unsigned value, int count)
{
	count &= 0x1F;
	return count >= 8 ? 0u : ((value & 0xFFu) << count) & 0xFFu;
}
unsigned Shr8(unsigned value, int count)
{
	count &= 0x1F;
	return count >= 8 ? 0u : (value & 0xFFu) >> count;
}

} // namespace

// The surface is asked for its pixel size unguarded: a null `surface`
// faults here as in the executable.
// gamemd 0x48E740 ConvertClass::ConvertClass(BytePalette const &, BytePalette const &, Surface *, int, bool)
ConvertClass::ConvertClass(BytePalette const & palette, BytePalette const & eightBitPalette, Surface * surface,
	int shadeCount, bool skipBlitters)
{
	BytesPerPixel = surface->GetBytesPerPixel(); // slot 28 (+0x70)
	// The 89 table entries, the two tables, ByteColorData and
	// CurrentZRemap start as zero (the member initializers).
	ShadeCount = shadeCount;
	if (shadeCount < 1) {
		ShadeCount = 1;
	}
	if (BytesPerPixel == 1) {
		// The table BlitTransRemapDest darkens with: each colour at half
		// its value, looked up in the same palette. (The executable keeps
		// the temporaries of these loops in the stack slots of its own
		// `surface` and `shadeCount` arguments, which it no longer needs.)
		ByteColorData = static_cast<unsigned char *>(::operator new(0x100));
		ByteColorData[0] = 0;
		for (int i = 1; i < 0x100; ++i) {
			HSVColor hsv;
			ColorToHSV(palette.Entries[i], &hsv);
			ColorStruct const half = WithValue(hsv, static_cast<unsigned char>(hsv.Value >> 1));
			ByteColorData[i] = static_cast<unsigned char>(ClosestPaletteIndex(palette.Entries, half));
		}
		unsigned char * out = static_cast<unsigned char *>(::operator new(static_cast<unsigned>(ShadeCount << 8)));
		FullColorData = out;
		PaletteData = out + ((ShadeCount - 1) >> 1) * 0x100;
		if (ShadeCount == 1) {
			// One row: the colours as they are.
			*out++ = 0;
			for (int i = 1; i < 0x100; ++i) {
				*out++ = static_cast<unsigned char>(ClosestPaletteIndex(eightBitPalette.Entries, palette.Entries[i]));
			}
		} else {
			for (int shade = 0; shade <= ShadeCount - 1; ++shade) {
				*out++ = 0;
				for (int i = 1; i < 0x100; ++i) {
					HSVColor hsv;
					ColorToHSV(palette.Entries[i], &hsv);
					// A signed division whose low byte is kept: past the
					// middle row a value above 127 wraps (kept).
					int const value = (static_cast<int>(hsv.Value) * shade * 2) / (ShadeCount - 1);
					ColorStruct const scaled = WithValue(hsv, static_cast<unsigned char>(value));
					*out++ = static_cast<unsigned char>(ClosestPaletteIndex(eightBitPalette.Entries, scaled));
				}
			}
		}
	} else {
		// The rows are whatever the block held when BuildShadedPalette is
		// skipped (the caller fills them); zero here.
		unsigned const bytes = static_cast<unsigned>(ShadeCount << 9);
		unsigned short * const table = static_cast<unsigned short *>(::operator new(bytes));
		std::memset(table, 0, bytes);
		FullColorData = table;
		PaletteData = table + ((ShadeCount - 1) >> 1) * 0x100;
		if (!skipBlitters) {
			Drawing::BuildShadedPalette(table, ShadeCount, palette.Entries);
		}
		HalfTranslucencyMask = Drawing::HalfbrightMask;
		QuatTranslucencyMask = Drawing::QuarterbrightMask;
	}
	if (!skipBlitters) {
		AllocateBlitters();
	}
	// DynamicVectorClass::AddItem, inline in the executable.
	Array.AddItem(this);
}

// The body the derived destructors call. The vtable's own entry (0x491210,
// the deleting destructor) is this body again followed by the free on
// flag 1.
// gamemd 0x490400 ConvertClass::~ConvertClass()
// gamemd 0x491210 ConvertClass::~ConvertClass() (deleting)
ConvertClass::~ConvertClass()
{
	DeleteBlitters();
	::operator delete(FullColorData);
	FullColorData = nullptr;
	::operator delete(ByteColorData);
	ByteColorData = nullptr;
	// FindItemIndex through the vector's vtable, then RemoveItem inline.
	ConvertClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1) {
		Array.RemoveItem(index);
	}
}

// Every object is a block from operator new with the constructor inline:
// the vtable and the arguments stored. A block that cannot be had leaves
// its entry null. The executable's order of allocation is kept.
// gamemd 0x48EBF0 ConvertClass::AllocateBlitters() (?)
void ConvertClass::AllocateBlitters()
{
	// The run-length entries (RLEBlitters, +0xD0 on) follow the plain ones
	// in each branch: 18 on an 8-bit surface, 39 on a 16-bit one, the last
	// 18 of them with the alpha buffer (graphics/rlealphablitters.h), each
	// with an alpha table reference of its own like the plain alpha ones.
	if (BytesPerPixel == 1) {
		unsigned char * const table = static_cast<unsigned char *>(PaletteData); // +0x174
		Blitters[0] = new (std::nothrow) BlitPlainXlat<unsigned char>(table); // +0x08  0x7E5B70
		Blitters[1] = new (std::nothrow) BlitTransXlat<unsigned char>(table); // +0x0C  0x7E5B58
		Blitters[3] = new (std::nothrow) BlitTransZRemapXlat<unsigned char>(&CurrentZRemap, table); // +0x14  0x7E5B40
		Blitters[2] = new (std::nothrow) BlitTransRemapDest<unsigned char>(ByteColorData); // +0x10  0x7E5B28
		Blitters[4] = new (std::nothrow) BlitTransRemapXlat<unsigned char>(ByteColorData, table); // +0x18  0x7E5B10
		Blitters[5] = new (std::nothrow) BlitTransRemapXlat<unsigned char>(ByteColorData, table); // +0x1C  0x7E5B10
		Blitters[6] = new (std::nothrow) BlitTransRemapXlat<unsigned char>(ByteColorData, table); // +0x20  0x7E5B10
		RLEBlitters[0] = new (std::nothrow) RLEBlitTransXlat<unsigned char>(table); // +0xD0  0x7E5B00
		RLEBlitters[2] = new (std::nothrow) RLEBlitTransZRemapXlat<unsigned char>(&CurrentZRemap, table); // +0xD8  0x7E5AF0
		RLEBlitters[1] = new (std::nothrow) RLEBlitTransRemapDest<unsigned char>(ByteColorData); // +0xD4  0x7E5AE0
		RLEBlitters[3] = new (std::nothrow) RLEBlitTransRemapXlat<unsigned char>(ByteColorData, table); // +0xDC  0x7E5AD0
		RLEBlitters[4] = new (std::nothrow) RLEBlitTransRemapXlat<unsigned char>(ByteColorData, table); // +0xE0  0x7E5AD0
		RLEBlitters[5] = new (std::nothrow) RLEBlitTransRemapXlat<unsigned char>(ByteColorData, table); // +0xE4  0x7E5AD0
		RLEBlitters[6] = new (std::nothrow) RLEBlitTransXlatZRead<unsigned char>(table); // +0xE8  0x7E5AC0
		RLEBlitters[7] = new (std::nothrow) RLEBlitTransZRemapXlatZRead<unsigned char>(&CurrentZRemap, table); // +0xEC  0x7E5AB0
		RLEBlitters[8] = new (std::nothrow) RLEBlitTransRemapDestZRead<unsigned char>(ByteColorData); // +0xF0  0x7E5AA0
		RLEBlitters[9] = new (std::nothrow) RLEBlitTransRemapXlatZRead<unsigned char>(ByteColorData, table); // +0xF4  0x7E5A90
		RLEBlitters[10] = new (std::nothrow) RLEBlitTransRemapXlatZRead<unsigned char>(ByteColorData, table); // +0xF8  0x7E5A90
		RLEBlitters[11] = new (std::nothrow) RLEBlitTransRemapXlatZRead<unsigned char>(ByteColorData, table); // +0xFC  0x7E5A90
		RLEBlitters[15] = new (std::nothrow) RLEBlitTransXlatZReadWrite<unsigned char>(table); // +0x10C  0x7E5A80
		RLEBlitters[16] = new (std::nothrow) RLEBlitTransZRemapXlatZReadWrite<unsigned char>(&CurrentZRemap, table); // +0x110  0x7E5A70
		RLEBlitters[17] = new (std::nothrow) RLEBlitTransRemapDestZReadWrite<unsigned char>(ByteColorData); // +0x114  0x7E5A60
		RLEBlitters[18] = new (std::nothrow) RLEBlitTransRemapXlatZReadWrite<unsigned char>(ByteColorData, table); // +0x118  0x7E5A50
		RLEBlitters[19] = new (std::nothrow) RLEBlitTransRemapXlatZReadWrite<unsigned char>(ByteColorData, table); // +0x11C  0x7E5A50
		RLEBlitters[20] = new (std::nothrow) RLEBlitTransRemapXlatZReadWrite<unsigned char>(ByteColorData, table); // +0x120  0x7E5A50
		return;
	}
	unsigned short * const table = static_cast<unsigned short *>(PaletteData);   // +0x174
	unsigned short * const whole = static_cast<unsigned short *>(FullColorData); // +0x170
	// The masks' low words.
	unsigned short const half = static_cast<unsigned short>(HalfTranslucencyMask);    // +0x180
	unsigned short const quarter = static_cast<unsigned short>(QuatTranslucencyMask); // +0x184
	// Each alpha blitter takes a reference of its own to the lighting
	// table of ShadeCount levels (+0x16C).
	auto alpha = [this]() { return AlphaLightingRemapClass::FindOrAllocate(ShadeCount); };
	Blitters[0] = new (std::nothrow) BlitPlainXlat<unsigned short>(table); // +0x08  0x7E5A38
	Blitters[1] = new (std::nothrow) BlitTransXlat<unsigned short>(table); // +0x0C  0x7E5A20
	Blitters[3] = new (std::nothrow) BlitTransZRemapXlat<unsigned short>(&CurrentZRemap, table); // +0x14  0x7E5A08
	Blitters[2] = new (std::nothrow) BlitTransDarken<unsigned short>(half); // +0x10  0x7E59F0
	Blitters[4] = new (std::nothrow) BlitTransLucent75<unsigned short>(table, quarter); // +0x18  0x7E59D8
	Blitters[5] = new (std::nothrow) BlitTransLucent50<unsigned short>(table, half); // +0x1C  0x7E59C0
	Blitters[6] = new (std::nothrow) BlitTransLucent25<unsigned short>(table, quarter); // +0x20  0x7E59A8
	Blitters[7] = new (std::nothrow) BlitPlainXlatZRead<unsigned short>(table); // +0x24  0x7E5990
	Blitters[8] = new (std::nothrow) BlitTransXlatZRead<unsigned short>(table); // +0x28  0x7E5978
	Blitters[10] = new (std::nothrow) BlitTransZRemapXlatZRead<unsigned short>(&CurrentZRemap, table); // +0x30  0x7E5960
	Blitters[9] = new (std::nothrow) BlitTransDarkenZRead<unsigned short>(half); // +0x2C  0x7E5948
	Blitters[11] = new (std::nothrow) BlitTransLucent75ZRead<unsigned short>(table, quarter); // +0x34  0x7E5930
	Blitters[12] = new (std::nothrow) BlitTransLucent50ZRead<unsigned short>(table, half); // +0x38  0x7E5918
	Blitters[13] = new (std::nothrow) BlitTransLucent25ZRead<unsigned short>(table, quarter); // +0x3C  0x7E5900
	Blitters[14] = new (std::nothrow) BlitTransLucent75ZReadWarp<unsigned short>(table, quarter); // +0x40  0x7E58E8
	Blitters[15] = new (std::nothrow) BlitTransLucent50ZReadWarp<unsigned short>(table, half); // +0x44  0x7E58D0
	Blitters[16] = new (std::nothrow) BlitTransLucent25ZReadWarp<unsigned short>(table, quarter); // +0x48  0x7E58B8
	Blitters[17] = new (std::nothrow) BlitPlainXlatZReadWrite<unsigned short>(table); // +0x4C  0x7E58A0
	Blitters[18] = new (std::nothrow) BlitTransXlatZReadWrite<unsigned short>(table); // +0x50  0x7E5888
	Blitters[20] = new (std::nothrow) BlitTransZRemapXlatZReadWrite<unsigned short>(&CurrentZRemap, table); // +0x58  0x7E5870
	Blitters[19] = new (std::nothrow) BlitTransDarkenZReadWrite<unsigned short>(half); // +0x54  0x7E5858
	Blitters[21] = new (std::nothrow) BlitTransLucent75ZReadWrite<unsigned short>(table, quarter); // +0x5C  0x7E5840
	Blitters[22] = new (std::nothrow) BlitTransLucent50ZReadWrite<unsigned short>(table, half); // +0x60  0x7E5828
	Blitters[23] = new (std::nothrow) BlitTransLucent25ZReadWrite<unsigned short>(table, quarter); // +0x64  0x7E5810
	Blitters[24] = new (std::nothrow) BlitPlainXlatAlpha<unsigned short>(whole, alpha()); // +0x68  0x7E57F8
	Blitters[25] = new (std::nothrow) BlitTransXlatAlpha<unsigned short>(whole, alpha()); // +0x6C  0x7E57E0
	Blitters[26] = new (std::nothrow) BlitTransZRemapXlatAlpha<unsigned short>(&CurrentZRemap, whole, alpha()); // +0x70  0x7E57C8
	Blitters[27] = new (std::nothrow) BlitTransLucent75Alpha<unsigned short>(whole, alpha(), quarter); // +0x74  0x7E57B0
	Blitters[28] = new (std::nothrow) BlitTransLucent50Alpha<unsigned short>(whole, alpha(), half); // +0x78  0x7E5798
	Blitters[29] = new (std::nothrow) BlitTransLucent25Alpha<unsigned short>(whole, alpha(), quarter); // +0x7C  0x7E5780
	Blitters[30] = new (std::nothrow) BlitTransXlatWriteAlpha<unsigned short>(); // +0x80  0x7E5768
	Blitters[31] = new (std::nothrow) BlitTransXlatMultWriteAlpha<unsigned short>(); // +0x84  0x7E5750
	Blitters[32] = new (std::nothrow) BlitTranslucentWriteAlpha<unsigned short>(whole); // +0x88  0x7E5738
	Blitters[33] = new (std::nothrow) BlitTranslucent50NonzeroAlpha<unsigned short>(table, half); // +0x8C  0x7E5720
	Blitters[34] = new (std::nothrow) BlitTranslucent50ZeroAlpha<unsigned short>(table, half); // +0x90  0x7E5708
	Blitters[35] = new (std::nothrow) BlitPlainXlatAlpha<unsigned short>(whole, alpha()); // +0x94  0x7E57F8
	Blitters[36] = new (std::nothrow) BlitTransXlatAlphaZRead<unsigned short>(whole, alpha()); // +0x98  0x7E56F0
	Blitters[37] = new (std::nothrow) BlitTransZRemapXlatAlphaZRead<unsigned short>(&CurrentZRemap, whole, alpha()); // +0x9C  0x7E56D8
	Blitters[38] = new (std::nothrow) BlitTransLucent75AlphaZRead<unsigned short>(whole, alpha(), quarter); // +0xA0  0x7E56C0
	Blitters[39] = new (std::nothrow) BlitTransLucent50AlphaZRead<unsigned short>(whole, alpha(), half); // +0xA4  0x7E56A8
	Blitters[40] = new (std::nothrow) BlitTransLucent25AlphaZRead<unsigned short>(whole, alpha(), quarter); // +0xA8  0x7E5690
	Blitters[41] = new (std::nothrow) BlitTransLucent75AlphaZReadWarp<unsigned short>(whole, alpha(), quarter); // +0xAC  0x7E5678
	Blitters[42] = new (std::nothrow) BlitTransLucent50AlphaZReadWarp<unsigned short>(whole, alpha(), half); // +0xB0  0x7E5660
	Blitters[43] = new (std::nothrow) BlitTransLucent25AlphaZReadWarp<unsigned short>(whole, alpha(), quarter); // +0xB4  0x7E5648
	Blitters[44] = new (std::nothrow) BlitPlainXlatAlpha<unsigned short>(whole, alpha()); // +0xB8  0x7E57F8
	Blitters[45] = new (std::nothrow) BlitTransXlatAlphaZReadWrite<unsigned short>(whole, alpha()); // +0xBC  0x7E5630
	Blitters[46] = new (std::nothrow) BlitTransZRemapXlatAlphaZReadWrite<unsigned short>(&CurrentZRemap, whole, alpha()); // +0xC0  0x7E5618
	Blitters[47] = new (std::nothrow) BlitTransLucent75AlphaZReadWrite<unsigned short>(whole, alpha(), quarter); // +0xC4  0x7E5600
	Blitters[48] = new (std::nothrow) BlitTransLucent50AlphaZReadWrite<unsigned short>(whole, alpha(), half); // +0xC8  0x7E55E8
	Blitters[49] = new (std::nothrow) BlitTransLucent25AlphaZReadWrite<unsigned short>(whole, alpha(), quarter); // +0xCC  0x7E55D0
	RLEBlitters[0] = new (std::nothrow) RLEBlitTransXlat<unsigned short>(table); // +0xD0  0x7E55C0
	RLEBlitters[2] = new (std::nothrow) RLEBlitTransZRemapXlat<unsigned short>(&CurrentZRemap, table); // +0xD8  0x7E55B0
	RLEBlitters[1] = new (std::nothrow) RLEBlitTransDarken<unsigned short>(half); // +0xD4  0x7E55A0
	RLEBlitters[3] = new (std::nothrow) RLEBlitTransLucent75<unsigned short>(table, quarter); // +0xDC  0x7E5590
	RLEBlitters[4] = new (std::nothrow) RLEBlitTransLucent50<unsigned short>(table, half); // +0xE0  0x7E5580
	RLEBlitters[5] = new (std::nothrow) RLEBlitTransLucent25<unsigned short>(table, quarter); // +0xE4  0x7E5570
	RLEBlitters[6] = new (std::nothrow) RLEBlitTransXlatZRead<unsigned short>(table); // +0xE8  0x7E5560
	RLEBlitters[7] = new (std::nothrow) RLEBlitTransZRemapXlatZRead<unsigned short>(&CurrentZRemap, table); // +0xEC  0x7E5550
	RLEBlitters[8] = new (std::nothrow) RLEBlitTransDarkenZRead<unsigned short>(half); // +0xF0  0x7E5540
	RLEBlitters[9] = new (std::nothrow) RLEBlitTransLucent75ZRead<unsigned short>(table, quarter); // +0xF4  0x7E5530
	RLEBlitters[10] = new (std::nothrow) RLEBlitTransLucent50ZRead<unsigned short>(table, half); // +0xF8  0x7E5520
	RLEBlitters[11] = new (std::nothrow) RLEBlitTransLucent25ZRead<unsigned short>(table, quarter); // +0xFC  0x7E5510
	RLEBlitters[12] = new (std::nothrow) RLEBlitTransLucent75ZReadWarp<unsigned short>(table, quarter); // +0x100  0x7E5500
	RLEBlitters[13] = new (std::nothrow) RLEBlitTransLucent50ZReadWarp<unsigned short>(table, half); // +0x104  0x7E54F0
	RLEBlitters[14] = new (std::nothrow) RLEBlitTransLucent25ZReadWarp<unsigned short>(table, quarter); // +0x108  0x7E54E0
	RLEBlitters[15] = new (std::nothrow) RLEBlitTransXlatZReadWrite<unsigned short>(table); // +0x10C  0x7E54D0
	RLEBlitters[16] = new (std::nothrow) RLEBlitTransZRemapXlatZReadWrite<unsigned short>(&CurrentZRemap, table); // +0x110  0x7E54C0
	RLEBlitters[17] = new (std::nothrow) RLEBlitTransDarkenZReadWrite<unsigned short>(half); // +0x114  0x7E54B0
	RLEBlitters[18] = new (std::nothrow) RLEBlitTransLucent75ZReadWrite<unsigned short>(table, quarter); // +0x118  0x7E54A0
	RLEBlitters[19] = new (std::nothrow) RLEBlitTransLucent50ZReadWrite<unsigned short>(table, half); // +0x11C  0x7E5490
	RLEBlitters[20] = new (std::nothrow) RLEBlitTransLucent25ZReadWrite<unsigned short>(table, quarter); // +0x120  0x7E5480
	RLEBlitters[21] = new (std::nothrow) RLEBlitTransXlatAlpha<unsigned short>(whole, alpha()); // +0x124  0x7E5470
	RLEBlitters[22] = new (std::nothrow) RLEBlitTransZRemapXlatAlpha<unsigned short>(&CurrentZRemap, whole, alpha()); // +0x128  0x7E5460
	RLEBlitters[23] = new (std::nothrow) RLEBlitTransLucent75Alpha<unsigned short>(whole, alpha(), quarter); // +0x12C  0x7E5450
	RLEBlitters[24] = new (std::nothrow) RLEBlitTransLucent50Alpha<unsigned short>(whole, alpha(), half); // +0x130  0x7E5440
	RLEBlitters[25] = new (std::nothrow) RLEBlitTransLucent25Alpha<unsigned short>(whole, alpha(), quarter); // +0x134  0x7E5430
	RLEBlitters[26] = new (std::nothrow) RLEBlitTransXlatAlphaZRead<unsigned short>(whole, alpha()); // +0x138  0x7E5420
	RLEBlitters[27] = new (std::nothrow) RLEBlitTransZRemapXlatAlphaZRead<unsigned short>(&CurrentZRemap, whole, alpha()); // +0x13C  0x7E5410
	RLEBlitters[28] = new (std::nothrow) RLEBlitTransLucent75AlphaZRead<unsigned short>(whole, alpha(), quarter); // +0x140  0x7E5400
	RLEBlitters[29] = new (std::nothrow) RLEBlitTransLucent50AlphaZRead<unsigned short>(whole, alpha(), half); // +0x144  0x7E53F0
	RLEBlitters[30] = new (std::nothrow) RLEBlitTransLucent25AlphaZRead<unsigned short>(whole, alpha(), quarter); // +0x148  0x7E53E0
	RLEBlitters[31] = new (std::nothrow) RLEBlitTransLucent75AlphaZReadWarp<unsigned short>(whole, alpha(), quarter); // +0x14C  0x7E53D0
	RLEBlitters[32] = new (std::nothrow) RLEBlitTransLucent50AlphaZReadWarp<unsigned short>(whole, alpha(), half); // +0x150  0x7E53C0
	RLEBlitters[33] = new (std::nothrow) RLEBlitTransLucent25AlphaZReadWarp<unsigned short>(whole, alpha(), quarter); // +0x154  0x7E53B0
	RLEBlitters[34] = new (std::nothrow) RLEBlitTransXlatAlphaZReadWrite<unsigned short>(whole, alpha()); // +0x158  0x7E53A0
	RLEBlitters[35] = new (std::nothrow) RLEBlitTransZRemapXlatAlphaZReadWrite<unsigned short>(&CurrentZRemap, whole, alpha()); // +0x15C  0x7E5390
	RLEBlitters[36] = new (std::nothrow) RLEBlitTransLucent75AlphaZReadWrite<unsigned short>(whole, alpha(), quarter); // +0x160  0x7E5380
	RLEBlitters[37] = new (std::nothrow) RLEBlitTransLucent50AlphaZReadWrite<unsigned short>(whole, alpha(), half); // +0x164  0x7E5370
	RLEBlitters[38] = new (std::nothrow) RLEBlitTransLucent25AlphaZReadWrite<unsigned short>(whole, alpha(), quarter); // +0x168  0x7E5360
}

// Each entry through its slot 0 with flag 1, in the executable's order:
// the plain table front to back but for entries 33 and 34, which go before
// 30 to 32; then the run-length table.
// gamemd 0x490490 ConvertClass::DeleteBlitters() (?)
void ConvertClass::DeleteBlitters()
{
	if constexpr (Library::Points) {
		// LIBRARY Delta3 FixTransparencyBlitters= (Phobos 0.3): its copies too.
		Library::Delta3::Forget_Convert(this);
	}
	static constexpr unsigned char Order[50] = {
		0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24,
		25, 26, 27, 28, 29, 33, 34, 30, 31, 32, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49,
	};
	for (unsigned char const index : Order) {
		delete Blitters[index];
		Blitters[index] = nullptr;
	}
	for (RLEBlitter *& blitter : RLEBlitters) {
		delete blitter;
		blitter = nullptr;
	}
}

// gamemd 0x490B90 ConvertClass::SelectPlainBlitter(BlitterFlags)
Blitter * ConvertClass::SelectPlainBlitter(BlitterFlags flags)
{
	unsigned const bits = static_cast<unsigned>(flags);
	if (Blitters[0] == nullptr) {
		AllocateBlitters();
	}
	if ((bits & ZRemap) != 0) {
		if ((bits & ZReadWrite) != 0) {
			if ((bits & Alpha) != 0) {
				return Blitters[46]; // +0xC0 BlitTransZRemapXlatAlphaZReadWrite
			}
			return Blitters[20]; // +0x58 BlitTransZRemapXlatZReadWrite
		}
		if ((ZReadMaskPlain & bits) == 0) {
			if ((bits & Alpha) != 0) {
				return Blitters[26]; // +0x70 BlitTransZRemapXlatAlpha
			}
			return Blitters[3]; // +0x14 BlitTransZRemapXlat
		}
		if ((bits & Alpha) != 0) {
			return Blitters[37]; // +0x9C BlitTransZRemapXlatAlphaZRead
		}
		return Blitters[10]; // +0x30 BlitTransZRemapXlatZRead
	}
	unsigned const lucent = bits & 6;
	if (lucent == 2) {
		if ((bits & ZReadWrite) != 0) {
			if ((bits & Alpha) != 0) {
				return Blitters[49]; // +0xCC BlitTransLucent25AlphaZReadWrite
			}
			return Blitters[23]; // +0x64 BlitTransLucent25ZReadWrite
		}
		if ((ZReadMaskPlain & bits) == 0) {
			if ((bits & Alpha) != 0) {
				return Blitters[29]; // +0x7C BlitTransLucent25Alpha
			}
			return Blitters[6]; // +0x20 BlitTransLucent25
		}
		if ((bits & Warp) != 0) {
			if ((bits & Alpha) != 0) {
				return Blitters[43]; // +0xB4 BlitTransLucent25AlphaZReadWarp
			}
			return Blitters[16]; // +0x48 BlitTransLucent25ZReadWarp
		}
		if ((bits & Alpha) != 0) {
			return Blitters[40]; // +0xA8 BlitTransLucent25AlphaZRead
		}
		return Blitters[13]; // +0x3C BlitTransLucent25ZRead
	}
	if (lucent == 4) {
		if ((bits & ZReadWrite) != 0) {
			if ((bits & Alpha) != 0) {
				return Blitters[48]; // +0xC8 BlitTransLucent50AlphaZReadWrite
			}
			return Blitters[22]; // +0x60 BlitTransLucent50ZReadWrite
		}
		if ((ZReadMaskPlain & bits) != 0) {
			if ((bits & Warp) == 0) {
				if ((bits & Alpha) != 0) {
					return Blitters[39]; // +0xA4 BlitTransLucent50AlphaZRead
				}
				return Blitters[12]; // +0x38 BlitTransLucent50ZRead
			}
			if ((bits & Alpha) != 0) {
				return Blitters[42]; // +0xB0 BlitTransLucent50AlphaZReadWarp
			}
			return Blitters[15]; // +0x44 BlitTransLucent50ZReadWarp
		}
		if ((bits & Alpha) != 0) {
			return Blitters[28]; // +0x78 BlitTransLucent50Alpha
		}
		if ((bits & Zero) != 0) {
			return Blitters[34]; // +0x90 BlitTranslucent50ZeroAlpha
		}
		if ((bits & Nonzero) != 0) {
			return Blitters[33]; // +0x8C BlitTranslucent50NonzeroAlpha
		}
		return Blitters[5]; // +0x1C BlitTransLucent50
	}
	if (lucent == 6) {
		if ((bits & ZReadWrite) != 0) {
			if ((bits & Alpha) != 0) {
				return Blitters[47]; // +0xC4 BlitTransLucent75AlphaZReadWrite
			}
			return Blitters[21]; // +0x5C BlitTransLucent75ZReadWrite
		}
		if ((ZReadMaskPlain & bits) == 0) {
			if ((bits & Alpha) != 0) {
				return Blitters[27]; // +0x74 BlitTransLucent75Alpha
			}
			return Blitters[4]; // +0x18 BlitTransLucent75
		}
		if ((bits & Warp) != 0) {
			if ((bits & Alpha) != 0) {
				return Blitters[41]; // +0xAC BlitTransLucent75AlphaZReadWarp
			}
			return Blitters[14]; // +0x40 BlitTransLucent75ZReadWarp
		}
		if ((bits & Alpha) != 0) {
			return Blitters[38]; // +0xA0 BlitTransLucent75AlphaZRead
		}
		return Blitters[11]; // +0x34 BlitTransLucent75ZRead
	}
	if ((bits & Darken) != 0) {
		if ((bits & ZReadWrite) != 0) {
			return Blitters[19]; // +0x54 BlitTransDarkenZReadWrite
		}
		if ((ZReadMaskPlain & bits) != 0) {
			return Blitters[9]; // +0x2C BlitTransDarkenZRead
		}
		return Blitters[2]; // +0x10 BlitTransDarken
	}
	if ((bits & Plain) == 0) {
		if ((bits & ZReadWrite) == 0) {
			if ((ZReadMaskPlain & bits) == 0) {
				if ((bits & bf_8000) != 0) {
					return Blitters[30]; // +0x80 BlitTransXlatWriteAlpha
				}
				if ((bits & MultiPass) != 0) {
					return Blitters[31]; // +0x84 BlitTransXlatMultWriteAlpha
				}
				if ((bits & bf_040) != 0) {
					return Blitters[32]; // +0x88 BlitTranslucentWriteAlpha
				}
				if ((bits & Alpha) != 0) {
					return Blitters[25]; // +0x6C BlitTransXlatAlpha
				}
				return Blitters[1]; // +0x0C BlitTransXlat
			}
			if ((bits & Alpha) != 0) {
				return Blitters[36]; // +0x98 BlitTransXlatAlphaZRead
			}
			return Blitters[8]; // +0x28 BlitTransXlatZRead
		}
		if ((bits & Alpha) != 0) {
			return Blitters[45]; // +0xBC BlitTransXlatAlphaZReadWrite
		}
	} else {
		if ((bits & ZReadWrite) == 0) {
			if ((ZReadMaskPlain & bits) == 0) {
				if ((bits & Alpha) != 0) {
					return Blitters[24]; // +0x68 BlitPlainXlatAlpha
				}
				return Blitters[0]; // +0x08 BlitPlainXlat
			}
			if ((bits & Alpha) != 0) {
				return Blitters[36]; // +0x98 BlitTransXlatAlphaZRead
			}
			return Blitters[8]; // +0x28 BlitTransXlatZRead
		}
		if ((bits & Alpha) != 0) {
			return Blitters[45]; // +0xBC BlitTransXlatAlphaZReadWrite
		}
	}
	return Blitters[18]; // +0x50 BlitTransXlatZReadWrite
}

// gamemd 0x490E50 ConvertClass::SelectRLEBlitter(BlitterFlags)
RLEBlitter * ConvertClass::SelectRLEBlitter(BlitterFlags flags)
{
	unsigned const bits = static_cast<unsigned>(flags);
	// The plain table's first entry decides here too.
	if (Blitters[0] == nullptr) {
		AllocateBlitters();
	}
	if ((bits & ZRemap) != 0) {
		if ((bits & ZReadWrite) != 0) {
			if ((bits & Alpha) != 0) {
				return RLEBlitters[35]; // +0x15C RLEBlitTransZRemapXlatAlphaZReadWrite
			}
			return RLEBlitters[16]; // +0x110 RLEBlitTransZRemapXlatZReadWrite
		}
		if ((ZReadMaskRLE & bits) == 0) {
			if ((bits & Alpha) != 0) {
				return RLEBlitters[22]; // +0x128 RLEBlitTransZRemapXlatAlpha
			}
			return RLEBlitters[2]; // +0xD8 RLEBlitTransZRemapXlat
		}
		if ((bits & Alpha) != 0) {
			return RLEBlitters[27]; // +0x13C RLEBlitTransZRemapXlatAlphaZRead
		}
		return RLEBlitters[7]; // +0xEC RLEBlitTransZRemapXlatZRead
	}
	unsigned const lucent = bits & 6;
	if (lucent == 2) {
		if ((bits & ZReadWrite) != 0) {
			if ((bits & Alpha) != 0) {
				return RLEBlitters[38]; // +0x168 RLEBlitTransLucent25AlphaZReadWrite
			}
			return RLEBlitters[20]; // +0x120 RLEBlitTransLucent25ZReadWrite
		}
		if ((ZReadMaskRLE & bits) == 0) {
			if ((bits & Alpha) != 0) {
				return RLEBlitters[25]; // +0x134 RLEBlitTransLucent25Alpha
			}
			return RLEBlitters[5]; // +0xE4 RLEBlitTransLucent25
		}
		if ((bits & Warp) != 0) {
			if ((bits & Alpha) != 0) {
				return RLEBlitters[33]; // +0x154 RLEBlitTransLucent25AlphaZReadWarp
			}
			return RLEBlitters[14]; // +0x108 RLEBlitTransLucent25ZReadWarp
		}
		if ((bits & Alpha) != 0) {
			return RLEBlitters[30]; // +0x148 RLEBlitTransLucent25AlphaZRead
		}
		// LIBRARY Delta3 FixTransparencyBlitters= (Phobos 0.3).
		return Library::Points ? Library::Delta3::Lucent_RLE(this, 25, RLEBlitters[11])
			: RLEBlitters[11]; // +0xFC RLEBlitTransLucent25ZRead
	}
	if (lucent == 4) {
		if ((bits & ZReadWrite) != 0) {
			if ((bits & Alpha) != 0) {
				return RLEBlitters[37]; // +0x164 RLEBlitTransLucent50AlphaZReadWrite
			}
			return RLEBlitters[19]; // +0x11C RLEBlitTransLucent50ZReadWrite
		}
		if ((ZReadMaskRLE & bits) == 0) {
			if ((bits & Alpha) != 0) {
				return RLEBlitters[24]; // +0x130 RLEBlitTransLucent50Alpha
			}
			return RLEBlitters[4]; // +0xE0 RLEBlitTransLucent50
		}
		if ((bits & Warp) != 0) {
			if ((bits & Alpha) != 0) {
				return RLEBlitters[32]; // +0x150 RLEBlitTransLucent50AlphaZReadWarp
			}
			return RLEBlitters[13]; // +0x104 RLEBlitTransLucent50ZReadWarp
		}
		if ((bits & Alpha) != 0) {
			return RLEBlitters[29]; // +0x144 RLEBlitTransLucent50AlphaZRead
		}
		// LIBRARY Delta3 FixTransparencyBlitters= (Phobos 0.3).
		return Library::Points ? Library::Delta3::Lucent_RLE(this, 50, RLEBlitters[10])
			: RLEBlitters[10]; // +0xF8 RLEBlitTransLucent50ZRead
	}
	if (lucent == 6) {
		if ((bits & ZReadWrite) != 0) {
			if ((bits & Alpha) != 0) {
				return RLEBlitters[36]; // +0x160 RLEBlitTransLucent75AlphaZReadWrite
			}
			return RLEBlitters[18]; // +0x118 RLEBlitTransLucent75ZReadWrite
		}
		if ((ZReadMaskRLE & bits) == 0) {
			if ((bits & Alpha) != 0) {
				return RLEBlitters[23]; // +0x12C RLEBlitTransLucent75Alpha
			}
			return RLEBlitters[3]; // +0xDC RLEBlitTransLucent75
		}
		if ((bits & Warp) != 0) {
			if ((bits & Alpha) != 0) {
				return RLEBlitters[31]; // +0x14C RLEBlitTransLucent75AlphaZReadWarp
			}
			return RLEBlitters[12]; // +0x100 RLEBlitTransLucent75ZReadWarp
		}
		if ((bits & Alpha) != 0) {
			return RLEBlitters[28]; // +0x140 RLEBlitTransLucent75AlphaZRead
		}
		// LIBRARY Delta3 FixTransparencyBlitters= (Phobos 0.3).
		return Library::Points ? Library::Delta3::Lucent_RLE(this, 75, RLEBlitters[9])
			: RLEBlitters[9]; // +0xF4 RLEBlitTransLucent75ZRead
	}
	if ((bits & Darken) != 0) {
		if ((bits & ZReadWrite) != 0) {
			return RLEBlitters[17]; // +0x114 RLEBlitTransDarkenZReadWrite
		}
		if ((ZReadMaskRLE & bits) != 0) {
			return RLEBlitters[8]; // +0xF0 RLEBlitTransDarkenZRead
		}
		return RLEBlitters[1]; // +0xD4 RLEBlitTransDarken
	}
	if ((bits & Plain) == 0) {
		if ((bits & ZReadWrite) == 0) {
			if ((ZReadMaskRLE & bits) == 0) {
				if ((bits & Alpha) != 0) {
					return RLEBlitters[21]; // +0x124 RLEBlitTransXlatAlpha
				}
				return RLEBlitters[0]; // +0xD0 RLEBlitTransXlat
			}
			if ((bits & Alpha) != 0) {
				return RLEBlitters[26]; // +0x138 RLEBlitTransXlatAlphaZRead
			}
			return RLEBlitters[6]; // +0xE8 RLEBlitTransXlatZRead
		}
		if ((bits & Alpha) != 0) {
			return RLEBlitters[34]; // +0x158 RLEBlitTransXlatAlphaZReadWrite
		}
	} else {
		if ((bits & ZReadWrite) == 0) {
			if ((ZReadMaskRLE & bits) == 0) {
				if ((bits & Alpha) != 0) {
					return RLEBlitters[21]; // +0x124 RLEBlitTransXlatAlpha
				}
				return RLEBlitters[0]; // +0xD0 RLEBlitTransXlat
			}
			if ((bits & Alpha) != 0) {
				return RLEBlitters[26]; // +0x138 RLEBlitTransXlatAlphaZRead
			}
			return RLEBlitters[6]; // +0xE8 RLEBlitTransXlatZRead
		}
		if ((bits & Alpha) != 0) {
			return RLEBlitters[34]; // +0x158 RLEBlitTransXlatAlphaZReadWrite
		}
	}
	return RLEBlitters[15]; // +0x10C RLEBlitTransXlatZReadWrite
}

// gamemd 0x491100 ConvertClass::RepackAll(int, int, int, int, int, int) (?)
void ConvertClass::RepackAll(int oldRedRight, int oldRedLeft, int oldGreenRight, int oldGreenLeft, int oldBlueRight,
	int oldBlueLeft)
{
	// The count is read again after every object.
	for (int i = 0; i < Array.Count; ++i) {
		ConvertClass * const convert = Array.Items[i];
		if (convert->BytesPerPixel != 2) {
			continue;
		}
		// 256 pixels: the first row only, whatever ShadeCount is (kept).
		unsigned short * const pixels = static_cast<unsigned short *>(convert->FullColorData);
		for (int n = 0; n < 0x100; ++n) {
			unsigned const pixel = pixels[n];
			// Each component as a byte again (16-bit shift right, 8-bit
			// shift left), then packed with the display's shifts: an 8-bit
			// shift right and a shift left of which 16 bits are kept.
			unsigned const red = Shl8(Shr16(pixel, oldRedLeft), oldRedRight);
			unsigned const green = Shl8(Shr16(pixel, oldGreenLeft), oldGreenRight);
			unsigned const blue = Shl8(Shr16(pixel, oldBlueLeft), oldBlueRight);
			pixels[n] = static_cast<unsigned short>(
				(Shr8(blue, Drawing::BlueShiftRight) << (Drawing::BlueShiftLeft & 0x1F))
				| (Shr8(red, Drawing::RedShiftRight) << (Drawing::RedShiftLeft & 0x1F))
				| (Shr8(green, Drawing::GreenShiftRight) << (Drawing::GreenShiftLeft & 0x1F)));
		}
		convert->HalfTranslucencyMask = Drawing::HalfbrightMask;
		convert->QuatTranslucencyMask = Drawing::QuarterbrightMask;
		convert->DeleteBlitters();
		convert->AllocateBlitters();
	}
}

// gamemd 0x72ADE0 ConvertClass::CreateFromFile(char const *, BytePalette *&, ConvertClass *&)
void ConvertClass::CreateFromFile(char const * fileName, BytePalette *& palette, ConvertClass *& convert)
{
	CCFileClass file(fileName);
	unsigned char * const data = static_cast<unsigned char *>(file.ReadWholeFile());
	if (data != nullptr) {
		// The executable reads 768 bytes whatever the file's size (past
		// the end of a shorter file's block) and stores the new palette
		// and writes through it unchecked (a fault when it cannot be had).
		int readable = 0x300;
		if constexpr (Fixes::Enabled) {
			// FIX PaletteFileShort: the executable reads 768 bytes
			// whatever the file's size, past the end of a shorter file's
			// block; this leaves the entries past the file's end black.
			readable = file.GetFileSize();
		}
		BytePalette * const made = new (std::nothrow) BytePalette;
		if constexpr (Fixes::Enabled) {
			// FIX PaletteFileNoMemory: the executable stores the null
			// answer of a failed palette allocation and writes the colours
			// through it (a fault); this leaves both results alone.
			if (made == nullptr) {
				::operator delete(data);
				return;
			}
		}
		palette = made;
		for (int i = 0; i < 0x100; ++i) {
			// Six bits a component in the file; the shifted byte keeps
			// its low eight bits.
			unsigned char component[3] = {0, 0, 0};
			for (int c = 0; c < 3; ++c) {
				if (i * 3 + c < readable) {
					component[c] = static_cast<unsigned char>(data[i * 3 + c] << 2);
				}
			}
			made->Entries[i].R = component[0];
			made->Entries[i].G = component[1];
			made->Entries[i].B = component[2];
		}
		::operator delete(data);
		// One shade, blitters made; null when the block cannot be had.
		convert = new (std::nothrow) ConvertClass(*made, *made, ScreenSurface::Alternate, 1, false);
	}
	// The file object goes away here (the Buffer and BufferIOFileClass
	// destructors, inline in the executable).
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for ConvertClass *: each is a template
// body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x49B0E0 VectorClass<ConvertClass *>::~VectorClass() (deleting)
// gamemd 0x49B130 DynamicVectorClass<ConvertClass *>::~DynamicVectorClass() (deleting)
template VectorClass<ConvertClass *>::~VectorClass();
// gamemd 0x49AE80 VectorClass<ConvertClass *>::operator==(VectorClass<ConvertClass *> const &) const
template bool VectorClass<ConvertClass *>::operator==(VectorClass<ConvertClass *> const &) const;
// gamemd 0x49AEC0 VectorClass<ConvertClass *>::SetCapacity(int, ConvertClass * *)
template bool VectorClass<ConvertClass *>::SetCapacity(int, ConvertClass * *);
// gamemd 0x49B000 DynamicVectorClass<ConvertClass *>::SetCapacity(int, ConvertClass * *)
template bool DynamicVectorClass<ConvertClass *>::SetCapacity(int, ConvertClass * *);
// gamemd 0x49AF70 VectorClass<ConvertClass *>::Clear()
template void VectorClass<ConvertClass *>::Clear();
// gamemd 0x491390 DynamicVectorClass<ConvertClass *>::Clear()
template void DynamicVectorClass<ConvertClass *>::Clear();
// gamemd 0x49AFA0 VectorClass<ConvertClass *>::FindItemIndex(ConvertClass * const &) const
template int VectorClass<ConvertClass *>::FindItemIndex(ConvertClass * const &) const;
// gamemd 0x49B0B0 DynamicVectorClass<ConvertClass *>::FindItemIndex(ConvertClass * const &) const
template int DynamicVectorClass<ConvertClass *>::FindItemIndex(ConvertClass * const &) const;
// gamemd 0x49AFE0 VectorClass<ConvertClass *>::GetItemIndex(ConvertClass * const *) const
// gamemd 0x4913C0 VectorClass<ConvertClass *>::GetItemIndex(ConvertClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ConvertClass *>::GetItemIndex(ConvertClass * const *) const;
// gamemd 0x4913E0 VectorClass<ConvertClass *>::GetItem(int) const
template ConvertClass * VectorClass<ConvertClass *>::GetItem(int) const;
