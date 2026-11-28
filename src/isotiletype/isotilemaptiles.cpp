// IsometricTileTypeClass's tile files for a map (wave 18b, lower range):
// the use counts and the files read or freed before a map is shown.
#include "isotiletype/isometrictiletypeclass.h"

#include "cell/cellclass.h"
#include "game/game.h"
#include "map/mapclass.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"

// gamemd 0x546DA0 IsometricTileTypeClass::LoadMapTiles(bool, bool) (?)
void IsometricTileTypeClass::LoadMapTiles(bool all, bool rmg)
{
	// A countdown on the system clock (the CDTimerClass arithmetic
	// inlined over a stack copy): started with nothing left, unused until
	// it is started again below.
	CDTimerClass poll;
	poll.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	poll.TimeLeft = 0;
	if (!all) {
		MapClass & map = MapClass::Instance; // 0x87F7E8
		map.CellIteratorReset(); // 0x578350
		for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
			int const index = cell->IsoTileTypeIndex; // +0x38
			IsometricTileTypeClass * tile = nullptr;
			int variant = 0;
			bool clear = index == 0xFFFF || index >= Array.Count; // 0xA8ED38, a signed compare
			if constexpr (Fixes::Enabled) {
				// FIX IsoTileMapTileNegative: the executable reads the entry
				// before the array for a negative tile index (garbage as the
				// type); this takes the clear tile, like one past the end.
				clear = clear || index < 0;
			}
			if (clear) {
				tile = Array.Items[ClearTile]; // 0xA8ED2C, 0xAA10B0
				variant = cell->GetTileVariant(ClearTile, tile->VariantCount); // 0x4814F0; +0x2F0
			} else {
				tile = Array.Items[index];
				if (tile->VariantCount > 1) {
					// GetCellFlag4 inlined (slot 39 for the file).
					if (tile->GetCellFlag4(static_cast<unsigned char>(cell->SubTileIndex))) { // +0x11A
						variant = static_cast<int>((cell->Flags >> 13) & 1); // +0x140
					} else {
						variant = cell->GetTileVariant(index, tile->VariantCount);
					}
				}
			}
			++tile->GetVariant(variant)->unknown_308; // GetVariant inlined; +0x2BC, +0x308
		}
	}

	int loaded = 0;
	int bytes = 0;
	poll.StartTime = static_cast<int>(SystemTimer::GetTime());
	poll.TimeLeft = 1;
	for (int i = 0; i < Array.Count; ++i) { // the count re-read each pass
		if (poll.GetSystemTimeLeft() == 0) {
			Game::CallBack(); // 0x48D080
			poll.StartTime = static_cast<int>(SystemTimer::GetTime());
			poll.TimeLeft = 4;
		}
		for (IsometricTileTypeClass * tile = Array.Items[i]; tile != nullptr; tile = tile->NextVariant) {
			// The name's length is asked (strlen); only its being empty
			// matters.
			if (!tile->DemandLoad || tile->FileName[0] == '\0') { // +0x2F4, +0x2F5
				continue;
			}
			if (!all && tile->unknown_308 == 0 && (!rmg || !tile->RequiredByRMG)) { // +0x2E3
				if (tile->Image != nullptr) { // +0xA4
					::operator delete(tile->Image); // 0x7C8B3D; ImageAllocated is not asked
					tile->Image = nullptr;
					tile->ImageAllocated = false; // +0xA8
				}
			} else if (tile->Image == nullptr) {
				bytes += tile->LoadTileFile(); // 0x547020
				++loaded;
			}
		}
	}
	Debug::Log("Loaded %d isometric tiles consuming %d Kb\n", loaded, bytes / 1024); // 0x82961C; 0x4068E0
}

// gamemd 0x547110 IsometricTileTypeClass::ClearUseCounts() (?)
void IsometricTileTypeClass::ClearUseCounts()
{
	for (int i = 0; i < Array.Count; ++i) {
		for (IsometricTileTypeClass * tile = Array.Items[i]; tile != nullptr; tile = tile->NextVariant) { // +0x2BC
			tile->unknown_308 = 0; // +0x308
		}
	}
}
