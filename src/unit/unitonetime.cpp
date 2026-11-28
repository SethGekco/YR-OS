// The vehicles' one-time loading (wave 23a, foundation): the drawing
// surface and palette of TerrainPalette vehicles and the visceroids'
// shapes.
#include "unit/unitclass.h"

#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "graphics/surface.h"
#include "mix/mixfileclass.h"
#include "runtime/fixes.h"

#include <new>

SHPStruct * UnitClass::SmallVisceroidShape = nullptr; // 0xB1D144
SHPStruct * UnitClass::LargeVisceroidShape = nullptr; // 0xB1D148

// gamemd 0x7473E0 UnitClass::One_Time() (?)
void UnitClass::One_Time()
{
	if (TerrainPaletteSurface == nullptr) { // 0xB1D13C
		// 0x20 bytes (0x7C8E17): XSurface(256, 256) in line with LockLevel
		// 0 and one byte a pixel, the buffer (null, 0x10000) allocated
		// (0x43AD00), the vtable BSurface's (0x7E2070).
		TerrainPaletteSurface = new (std::nothrow) BSurface(0x100, 0x100, 1, nullptr);
		bool fill = true;
		if constexpr (Fixes::Enabled) {
			// FIX UnitOneTimeNoSurface: the executable fills a surface it
			// could not allocate (a call through null) and hands the null
			// surface to the drawer's constructor (read through); this
			// skips both.
			fill = TerrainPaletteSurface != nullptr;
		}
		if (fill) {
			TerrainPaletteSurface->Fill(0); // slot 6 (+0x18)
		}
	}
	bool convert = TerrainPaletteConvert == nullptr; // 0xB1D140
	if constexpr (Fixes::Enabled) {
		convert = convert && TerrainPaletteSurface != nullptr; // FIX UnitOneTimeNoSurface (as above)
	}
	if (convert) {
		// 0x188 bytes (0x7C8E17); null when that fails.
		TerrainPaletteConvert = new (std::nothrow)
			ConvertClass(FileSystem::TEMPERAT_PAL, FileSystem::TEMPERAT_PAL, TerrainPaletteSurface, 1, false); // 0x48E740; 0x885780
	}
	SmallVisceroidShape = static_cast<SHPStruct *>(MixFileClass::Retrieve("VISC_SML.SHP", false)); // 0x5B40B0; 0x8459AC
	LargeVisceroidShape = static_cast<SHPStruct *>(MixFileClass::Retrieve("VISC_LRG.SHP", false)); // 0x84599C
}
