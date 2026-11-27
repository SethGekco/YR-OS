// The map into a scenario file: DisplayClass's writer (wave 23b, lower
// range). The reader is display/displayini.cpp. See display/displayclass.h.
#include "display/displayclass.h"

#include "cell/cellclass.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "runtime/bufferpipe.h"
#include "scenario/scenarioclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"

#include <cstdio>

// gamemd 0x4AD7E0 DisplayClass::WriteToINI(CCINIClass &) (?)
void DisplayClass::WriteToINI(CCINIClass & ini)
{
	ini.Clear("Map", nullptr); // 0x5257C0; the name through 0x7E603C (0x81FFF0)
	ini.WriteTheater("Map", "Theater", ScenarioClass::Instance->Theater); // 0x4758C0; 0x818658; +0x1258
	// The rectangles are handed over as their four words.
	int const size[4] = {MapRect.X, MapRect.Y, MapRect.Width, MapRect.Height}; // +0xEC
	ini.Write4Integers("Map", "Size", size); // 0x527C10; 0x820178
	int const local[4] = {VisibleRect.X, VisibleRect.Y, VisibleRect.Width, VisibleRect.Height}; // +0xFC
	ini.Write4Integers("Map", "LocalSize", local); // 0x820164
	ScenarioClass::Instance->WriteWaypoints(ini);           // 0x68BE90

	ini.Clear("CellTags", nullptr); // 0x7E6040 (0x81FFE4)
	for (int y = 0; y * 1000 < 0x7D000; ++y) {
		for (int x = 0; x < 0x200; ++x) {
			CellStruct const cell{static_cast<short>(x), static_cast<short>(y)};
			// The executable asks for the cell twice (0x5657A0) before it
			// reads the tag; the lookup has no effect, once here.
			TagClass const * const tag = GetCellAt(cell)->AttachedTag; // +0x3C
			if (tag != nullptr && tag->Type != nullptr) { // +0x24
				char key[12];
				std::snprintf(key, sizeof(key), "%d", y * 1000 + x); // wsprintfA (0x7E14B0); 0x817F6C
				ini.WriteString("CellTags", key, tag->Type->ID); // 0x528660; +0x24
			}
		}
	}

	// The tiles, packed into the alternate surface's block (0x887310).
	Surface * const surface = DSurface::Alternate;
	int bytes = surface->GetHeight();     // slot 32 (+0x80)
	bytes *= surface->GetWidth();         // slot 31 (+0x7C)
	bytes *= surface->GetBytesPerPixel(); // slot 28 (+0x70)
	int written;
	{
		BufferPipe pipe(surface->Lock(0, 0), bytes); // slot 23 (+0x5C); built in line (0x43AD00)
		written = Instance.Write_IsoMapPack5(&pipe); // 0x56B3F0 on 0x87F7E8
		ini.Clear("IsoMapPack", nullptr);  // 0x7E6044 (0x820024)
		ini.Clear("IsoMapPack2", nullptr); // 0x7E6048 (0x820018)
		ini.Clear("IsoMapPack3", nullptr); // 0x7E604C (0x82000C)
		ini.Clear("IsoMapPack4", nullptr); // 0x7E6050 (0x820000)
		ini.Clear("IsoMapPack5", nullptr); // 0x7E6054 (0x81FFF4)
		if (written > 0) {
			void * const block = DSurface::Alternate->Lock(0, 0); // asked again
			ini.WriteUUBlock("IsoMapPack5", block, written); // 0x526E80
			DSurface::Alternate->Unlock(); // slot 24 (+0x60)
		}
		DSurface::Alternate->Unlock(); // the first lock's
	} // ~Buffer (0x43AE50), ~Pipe (0x631C80)
}
