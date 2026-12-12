#include "map/mapclass.h"

#include "cell/cellclass.h"
#include "runtime/fixes.h"

#include <new>

// The loading constructor's MapClass part (map/mapclass.h).

namespace {

// A vector member made anew in place by its (0, null) constructor: no
// storage, no items, a step of 10. The constructor runs over the words the
// vector holds, so the storage it had before the read is dropped, not
// freed.
template<class T>
void RemakeEmpty(DynamicVectorClass<T> & vector)
{
	if constexpr (Fixes::Enabled) {
		// FIX MapLoadVectorLeak: the executable runs the vector's
		// constructor over the words it holds, so the storage it had
		// before the read is never freed (lost on each load); this frees
		// it first (Clear, slot 3).
		vector.Clear();
	}
	new (&vector) DynamicVectorClass<T>(0, nullptr);
}

} // namespace

// gamemd 0x565190 MapClass::MapClass(NoInitClass const &) (?)
void MapClass::ConstructNoInit()
{
	// The vtables (0x7EA6FC, then 0x7ED404) are the language's part.
	unknown_10 &= ~0xFFu;      // +0x10, a byte store
	unknown_pointer_14 = nullptr; // +0x14
	RemakeEmpty(ZoneConnections); // +0x50; 0x58ADB0, then the dynamic part in line
	for (DynamicVectorClass<SubzoneTrackingStruct> & tracking : SubzoneTracking) { // +0x8C, 0x18 each
		RemakeEmpty(tracking); // 0x58AE60, then the dynamic part in line
	}
	RemakeEmpty(CellStructs1); // +0xD4; 0x42FCB0, then the dynamic part in line
	// Cells (+0x138) takes its vtable only: its words stay as the image
	// left them (AllocateCells makes the vector anew).
	for (Crate & crate : Crates) { // +0x158, 0x100 of 0x10 bytes
		crate.Location = CellStruct{0, 0}; // +0x0C; the timer is not touched
	}
	RemakeEmpty(CellClass::TaggedCells); // +0x115C (0x880944), in line
	for (unsigned short *& zones : MovementZones) { // +0x18, rep stosd 13
		zones = nullptr;
	}
	for (HashTable<unsigned, SubzoneConnectionStruct> *& table : unknown_80) { // +0x80
		table = nullptr;
	}
	for (int level = 0; level < 3; ++level) {
		SubzoneTracking[level].Clear(); // slot 3
		unknown_80[level] = nullptr;
	}
	unknown_pointer_14 = nullptr; // +0x14 again
}

#include "abstract/abstractclass.h"
#include "anim/animclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "mapseed/rmgcells.h"
#include "object/objectclass.h"
#include "object/pointerexpirednotification.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "radar/radarclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "tube/tubeclass.h"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace {

// The words of a cell CreateEmptyMap keeps while the map is remade: the
// executable's buffer holds 0x148 bytes per cell, the cell from +0x10 on
// (the four vtables are not copied). Here the fields are kept by name
// (CellClass::Pack_Image would keep only the low 32 bits of each pointer,
// and nothing swizzles them back here).
struct CellImage
{
	decltype(AbstractClass::UniqueID) UniqueID{};                  // +0x10
	decltype(AbstractClass::AbstractFlags) AbstractFlags{};        // +0x14
	decltype(AbstractClass::Unknown18) Unknown18{};                // +0x18
	decltype(AbstractClass::RefCount) RefCount{};                  // +0x1C
	decltype(AbstractClass::Dirty) Dirty{};                        // +0x20
	decltype(CellClass::MapCoords) MapCoords{};                    // +0x24
	decltype(CellClass::FoggedObjects) FoggedObjects{};            // +0x28
	decltype(CellClass::BridgeOwnerCell) BridgeOwnerCell{};        // +0x2C
	decltype(CellClass::unknown_30) unknown_30{};                  // +0x30
	decltype(CellClass::LightConvert) LightConvert{};              // +0x34
	decltype(CellClass::IsoTileTypeIndex) IsoTileTypeIndex{};      // +0x38
	decltype(CellClass::AttachedTag) AttachedTag{};                // +0x3C
	decltype(CellClass::Rubble) Rubble{};                          // +0x40
	decltype(CellClass::OverlayTypeIndex) OverlayTypeIndex{};      // +0x44
	decltype(CellClass::SmudgeTypeIndex) SmudgeTypeIndex{};        // +0x48
	decltype(CellClass::Passability) Passability{};                // +0x4C
	decltype(CellClass::WallOwnerIndex) WallOwnerIndex{};          // +0x50
	decltype(CellClass::InfantryOwnerIndex) InfantryOwnerIndex{};  // +0x54
	decltype(CellClass::AltInfantryOwnerIndex) AltInfantryOwnerIndex{}; // +0x58
	decltype(CellClass::VisibleFrame) VisibleFrame{};              // +0x5C
	decltype(CellClass::unknown_60) unknown_60{};                  // +0x60
	decltype(CellClass::RedrawFrame) RedrawFrame{};                // +0x64
	decltype(CellClass::InViewportRect) InViewportRect{};          // +0x68
	decltype(CellClass::CloakedByHouses) CloakedByHouses{};        // +0x78
	unsigned short SensorsOfHouses[0x18]{};                        // +0x7C
	unsigned short DisguiseSensorsOfHouses[0x18]{};                // +0xAC
	decltype(CellClass::BaseSpacerOfHouses) BaseSpacerOfHouses{};  // +0xDC
	decltype(CellClass::Jumpjet) Jumpjet{};                        // +0xE0
	decltype(CellClass::FirstObject) FirstObject{};                // +0xE4
	decltype(CellClass::AltObject) AltObject{};                    // +0xE8
	decltype(CellClass::Land) Land{};                              // +0xEC
	decltype(CellClass::RadLevel) RadLevel{};                      // +0xF0
	decltype(CellClass::RadSite) RadSite{};                        // +0xF8
	decltype(CellClass::PixelFX) PixelFX{};                        // +0xFC
	decltype(CellClass::OccupyHeightsCoveringMe) OccupyHeightsCoveringMe{}; // +0x100
	decltype(CellClass::Intensity) Intensity{};                    // +0x104
	decltype(CellClass::Ambient) Ambient{};                        // +0x108
	decltype(CellClass::Intensity_Normal) Intensity_Normal{};      // +0x10A
	decltype(CellClass::Intensity_Terrain) Intensity_Terrain{};    // +0x10C
	decltype(CellClass::Color1_Blue) Color1_Blue{};                // +0x10E
	decltype(CellClass::Color2_Red) Color2_Red{};                  // +0x110
	decltype(CellClass::Color2_Green) Color2_Green{};              // +0x112
	decltype(CellClass::Color2_Blue) Color2_Blue{};                // +0x114
	decltype(CellClass::TubeIndex) TubeIndex{};                    // +0x116
	decltype(CellClass::unknown_118) unknown_118{};                // +0x118
	decltype(CellClass::IsIceGrowthAllowed) IsIceGrowthAllowed{};  // +0x119
	decltype(CellClass::SubTileIndex) SubTileIndex{};              // +0x11A
	decltype(CellClass::Level) Level{};                            // +0x11B
	decltype(CellClass::SlopeIndex) SlopeIndex{};                  // +0x11C
	decltype(CellClass::unknown_11D) unknown_11D{};                // +0x11D
	decltype(CellClass::OverlayData) OverlayData{};                // +0x11E
	decltype(CellClass::SmudgeData) SmudgeData{};                  // +0x11F
	decltype(CellClass::Visibility) Visibility{};                  // +0x120
	decltype(CellClass::Foggedness) Foggedness{};                  // +0x121
	decltype(CellClass::BlockedNeighbours) BlockedNeighbours{};    // +0x122
	decltype(CellClass::OccupationFlags) OccupationFlags{};        // +0x124
	decltype(CellClass::AltOccupationFlags) AltOccupationFlags{};  // +0x128
	decltype(CellClass::AltFlags) AltFlags{};                      // +0x12C
	decltype(CellClass::ShroudCounter) ShroudCounter{};            // +0x130
	decltype(CellClass::GapsCoveringThisCell) GapsCoveringThisCell{}; // +0x134
	decltype(CellClass::VisibilityChanged) VisibilityChanged{};    // +0x138
	decltype(CellClass::unknown_13C) unknown_13C{};                // +0x13C
	decltype(CellClass::Flags) Flags{};                            // +0x140
};

// The compiler-made assignment of AbstractClass's words (+0x10 .. +0x20;
// the vtables are not copied). CreateEmptyMap calls it on a cell and its
// image both ways; a template here, as the image is not an AbstractClass.
// gamemd 0x588C10 AbstractClass::operator=(AbstractClass const &) (?)
template<class To, class From>
void Assign_Abstract(To & to, From const & from)
{
	to.UniqueID = from.UniqueID;           // +0x10
	to.AbstractFlags = from.AbstractFlags; // +0x14
	to.Unknown18 = from.Unknown18;         // +0x18
	to.RefCount = from.RefCount;           // +0x1C
	to.Dirty = from.Dirty;                 // +0x20
}

// The rest of the compiler-made CellClass assignment, written out in line
// in CreateEmptyMap, both ways (cell to image and image to cell): every
// field from +0x24 to +0x140, the bit fields at +0x12C (five bits) and
// +0x140 (23 bits) a bit at a time, so the bits above them are the
// destination's own.
template<class To, class From>
void Assign_Cell(To & to, From const & from)
{
	Assign_Abstract(to, from); // 0x588C10
	to.MapCoords = from.MapCoords;                 // +0x24
	to.FoggedObjects = from.FoggedObjects;         // +0x28
	to.BridgeOwnerCell = from.BridgeOwnerCell;     // +0x2C
	to.unknown_30 = from.unknown_30;               // +0x30
	to.LightConvert = from.LightConvert;           // +0x34
	to.IsoTileTypeIndex = from.IsoTileTypeIndex;   // +0x38
	to.AttachedTag = from.AttachedTag;             // +0x3C
	to.Rubble = from.Rubble;                       // +0x40
	to.OverlayTypeIndex = from.OverlayTypeIndex;   // +0x44
	to.SmudgeTypeIndex = from.SmudgeTypeIndex;     // +0x48
	to.Passability = from.Passability;             // +0x4C
	to.WallOwnerIndex = from.WallOwnerIndex;       // +0x50
	to.InfantryOwnerIndex = from.InfantryOwnerIndex; // +0x54
	to.AltInfantryOwnerIndex = from.AltInfantryOwnerIndex; // +0x58
	to.VisibleFrame = from.VisibleFrame;           // +0x5C
	to.unknown_60 = from.unknown_60;               // +0x60
	to.RedrawFrame = from.RedrawFrame;             // +0x64
	to.InViewportRect = from.InViewportRect;       // +0x68
	to.CloakedByHouses = from.CloakedByHouses;     // +0x78
	for (int i = 0; i < 0x18; ++i) { // 24 words each, one at a time
		to.SensorsOfHouses[i] = from.SensorsOfHouses[i];                 // +0x7C
	}
	for (int i = 0; i < 0x18; ++i) {
		to.DisguiseSensorsOfHouses[i] = from.DisguiseSensorsOfHouses[i]; // +0xAC
	}
	to.BaseSpacerOfHouses = from.BaseSpacerOfHouses; // +0xDC
	to.Jumpjet = from.Jumpjet;                     // +0xE0
	to.FirstObject = from.FirstObject;             // +0xE4
	to.AltObject = from.AltObject;                 // +0xE8
	to.Land = from.Land;                           // +0xEC
	to.RadLevel = from.RadLevel;                   // +0xF0, as two words
	to.RadSite = from.RadSite;                     // +0xF8
	to.PixelFX = from.PixelFX;                     // +0xFC
	to.OccupyHeightsCoveringMe = from.OccupyHeightsCoveringMe; // +0x100
	to.Intensity = from.Intensity;                 // +0x104
	to.Ambient = from.Ambient;                     // +0x108
	to.Intensity_Normal = from.Intensity_Normal;   // +0x10A
	to.Intensity_Terrain = from.Intensity_Terrain; // +0x10C
	to.Color1_Blue = from.Color1_Blue;             // +0x10E
	to.Color2_Red = from.Color2_Red;               // +0x110
	to.Color2_Green = from.Color2_Green;           // +0x112
	to.Color2_Blue = from.Color2_Blue;             // +0x114
	to.TubeIndex = from.TubeIndex;                 // +0x116
	to.unknown_118 = from.unknown_118;             // +0x118
	to.IsIceGrowthAllowed = from.IsIceGrowthAllowed; // +0x119
	to.SubTileIndex = from.SubTileIndex;           // +0x11A
	to.Level = from.Level;                         // +0x11B
	to.SlopeIndex = from.SlopeIndex;               // +0x11C
	to.unknown_11D = from.unknown_11D;             // +0x11D
	to.OverlayData = from.OverlayData;             // +0x11E
	to.SmudgeData = from.SmudgeData;               // +0x11F
	to.Visibility = from.Visibility;               // +0x120
	to.Foggedness = from.Foggedness;               // +0x121
	to.BlockedNeighbours = from.BlockedNeighbours; // +0x122
	to.OccupationFlags = from.OccupationFlags;     // +0x124, the whole word
	to.AltOccupationFlags = from.AltOccupationFlags; // +0x128, the whole word
	to.AltFlags = (to.AltFlags & ~0x1Fu) | (from.AltFlags & 0x1Fu); // +0x12C
	to.ShroudCounter = from.ShroudCounter;         // +0x130
	to.GapsCoveringThisCell = from.GapsCoveringThisCell; // +0x134
	to.VisibilityChanged = from.VisibilityChanged; // +0x138
	to.unknown_13C = from.unknown_13C;             // +0x13C
	to.Flags = (to.Flags & 0xFF800000u) | (from.Flags & 0x7FFFFFu); // +0x140
}

// CellClass::SetMapCoords (0x485240) as the executable calls it: with the
// address of a CellStruct, whose one dword the callee reads as the X of a
// CoordStruct.
void Set_Map_Coords(CellClass * cell, CellStruct const & at)
{
	unsigned const word = static_cast<unsigned short>(at.X)
		| static_cast<unsigned>(static_cast<unsigned short>(at.Y)) << 16;
	cell->SetMapCoords(CoordStruct{static_cast<int>(word), 0, 0});
}

} // namespace

// The cells of the map made for `rect` (its X and Y zeroed). Named
// parameters as YRpp's (mapRect, reuse, nLevel, bUnk2); `reuse` set skips
// what an unset one does to keep the map's content:
//  - every object (the list at 0xA8E360, which every ObjectClass joins) is
//    taken off the map's cells (Mark Up, slot 73);
//  - every cell outside the old map's diamond gets `level`;
//  - reuse unset: every cell of the old map's walk is copied out (with no
//    bridge owner or +0x30 pointer in the copy);
//  - MapRect is `rect` with X and Y 0; RadarClass +0x148C is 2 for a map
//    over 63 cells either way; the generator's MapWidth and MapLimit
//    (0xABED04, 0xABED08) are the map's Width and Width + 2 Height;
//    MapCoordBounds {1, 1, W + H - 1, W + H - 1};
//  - every cell of the new map's diamond is made: a new cell where there
//    was none, the constructor run again over the old one where there was
//    (without its destructor), its position set and `level` given;
//  - reuse unset: the copies are put back, each on the cell moved by the
//    difference between the walks' first cells less (rect.X + rect.Y,
//    rect.Y - rect.X), keeping that cell's position (GetCellAt: a copy
//    off the cells goes to InvalidCell); the cells of the new walk in a
//    band at the edges (see the conditions) are deleted and made anew,
//    blank, with `level`; the waypoints, the tubes' two cells and every
//    house's base nodes are moved by that difference, every object but
//    animations and every free animation by it in leptons; with
//    ScenarioInit raised, each object (but a particle system behaving
//    like gas) with a cell of its foundation outside the diamond is taken
//    off the map (Limbo, slot 53) and deleted; every cell outside the
//    diamond is deleted; every bridge owner cell of the walk without an
//    owner of its own lays its bridge again; with `unknown` the path
//    finder's tables are made (InitPathfinding); every object is put
//    back on its cells (Mark Down) and the map's screen redrawn (2);
//  - reuse set: with `unknown` the path finder's tables are made;
//  - the constructor is run again over InvalidCell.
// gamemd 0x565C10 MapClass::CreateEmptyMap(RectangleStruct const &, bool, char, bool)
void MapClass::CreateEmptyMap(RectangleStruct const & rect, bool reuse, char level, bool unknown)
{
	// The old map's width (this map's) and rows (the one map's, by its
	// address 0x87F8E0), read first.
	int const oldWidth = MapRect.Width; // +0xF4
	int const oldRows = Instance.MapRect.Height * 2 + 8;
	// The first cell of the old walk: the zero cell (0xABD480) until the
	// copy reads it.
	CellStruct oldFirst{InitialValues::g_abd480, InitialValues::g_abd482};
	DynamicVectorClass<AbstractClass *> & objects = PointerExpiredNotification::NotifyInvalid_A8E360.Array; // 0xA8E360

	// Whether a cell lies in the map's diamond (MapRect as it is now; the
	// test is written out four times in the executable).
	auto const within = [this](int x, int y) {
		int const width = MapRect.Width;   // +0xF4
		int const height = MapRect.Height; // +0xF8
		return x + y > width && x - y < width && y - x < width && x + y <= width + height * 2;
	};

	for (int i = 0; i < objects.Count; ++i) { // the count read on every step
		static_cast<ObjectClass *>(objects.Items[i])->Mark(MarkType::Up); // slot 73
	}

	for (int i = 0; i < Cells.Capacity; ++i) { // +0x140
		// The executable's signed remainder and quotient by 512.
		int const x = static_cast<short>(i % 0x200);
		int const y = static_cast<short>(i / 0x200);
		if (!within(x, y) && Cells.Items[i] != nullptr) { // +0x13C
			Cells.Items[i]->Level = level; // +0x11B
		}
	}

	// The copies of the old walk's cells. The executable allocates oldRows
	// x oldWidth of them (0x148 bytes each) and fills them without a bound.
	std::vector<CellImage> images;
	if (!reuse) {
		images.reserve(static_cast<std::size_t>(std::max(0, oldRows * oldWidth))); // 0x7C8E17
		CellIteratorReset(); // 0x578350 in line
		CellClass * cell = CellIteratorNext(); // 0x578290
		if constexpr (Fixes::Enabled) {
			// FIX MapEmptyMapNoCells: the executable reads the old walk's
			// first cell's position before its test for none (a fault on a
			// map without cells); this reads it only when there is one, and
			// takes the zero cell for the new walk's first cell below.
			if (cell != nullptr) {
				oldFirst = cell->MapCoords; // +0x24
			}
		} else {
			oldFirst = cell->MapCoords; // +0x24, before the test for none
		}
		while (cell != nullptr) {
			CellImage & image = images.emplace_back();
			Assign_Cell(image, *cell);
			image.BridgeOwnerCell = nullptr; // +0x2C in the copy
			image.unknown_30 = nullptr;      // +0x30 in the copy
			if constexpr (Fixes::Enabled) {
				// FIX MapEmptyMapCellLists: the executable leaves the old
				// cell holding its fogged-objects list and glint after the
				// copy, so two cells hold them (an old cell later deleted
				// frees what the cell its copy went to then holds: a stale
				// pointer, and a second free); this moves them over to the
				// copy. An old cell made anew in place drops both unfreed.
				cell->FoggedObjects = nullptr; // +0x28
				cell->PixelFX = nullptr;       // +0xFC
			}
			cell = CellIteratorNext();
		}
	}

	// The new rectangle. `rect` may be MapRect itself (MouseClass::Load
	// passes it): it is read again below, after X and Y are zeroed, as the
	// executable reads it.
	MapRect = rect;
	MapRect.X = 0;
	MapRect.Y = 0;
	if (MapRect.Width > 0x3F || MapRect.Height > 0x3F) {
		RadarClass::Instance.unknown_int_148C = 2; // 0x880C74 +0x148C
	}
	RMG::MapWidth = Instance.MapRect.Width; // 0xABED04; 0x87F8DC
	RMG::MapLimit = Instance.MapRect.Width + Instance.MapRect.Height * 2; // 0xABED08; 0x87F8E0
	MapCoordBounds.Left = 1; // +0x124
	MapCoordBounds.Top = 1;  // +0x128
	int const extent = rect.Height - 1 + rect.Width;
	MapCoordBounds.Right = extent;  // +0x12C
	MapCoordBounds.Bottom = extent; // +0x130

	for (int y = 0; y < MapCoordBounds.Bottom * 2 + 2; ++y) { // both bounds read on every step
		for (int x = 0; x < MapCoordBounds.Right + 2; ++x) {
			CellStruct const at{static_cast<short>(x), static_cast<short>(y)};
			if (!within(at.X, at.Y)) {
				continue;
			}
			CellClass *& slot = Cells.Items[y * 0x200 + x];
			if (slot == nullptr) {
				// operator new (0x7C8E17) and the constructor (0x47BBF0);
				// the executable stores null when the allocation fails.
				CellClass * const made = new CellClass();
				Set_Map_Coords(made, at); // 0x485240
				slot = made;
			} else {
				Reconstruct_Cell(slot); // 0x47BBF0 over the live cell
				Set_Map_Coords(slot, at);
			}
			slot->Level = level; // +0x11B
		}
	}

	if (!reuse) {
		// The difference between the walks: the new walk's first cell
		// (read without a test for none) less the old one's, less (rect.X +
		// rect.Y, rect.Y - rect.X), in 16 bits.
		CellIteratorReset();
		CellClass * const first = CellIteratorNext();
		CellStruct newFirst{InitialValues::g_abd480, InitialValues::g_abd482};
		if constexpr (Fixes::Enabled) {
			// FIX MapEmptyMapNoCells (a map of no height has no first cell:
			// the zero cell).
			if (first != nullptr) {
				newFirst = first->MapCoords; // +0x24
			}
		} else {
			newFirst = first->MapCoords; // +0x24, read without a test for none
		}
		short const across = static_cast<short>(rect.X + rect.Y);
		short const down = static_cast<short>(rect.Y - rect.X);
		CellStruct const delta{static_cast<short>(static_cast<short>(newFirst.X - oldFirst.X) - across),
			static_cast<short>(static_cast<short>(newFirst.Y - oldFirst.Y) - down)};

		// Each copy back on its cell moved by the difference (GetCellAt,
		// 0x5657A0, in line), keeping that cell's position.
		for (CellImage const & image : images) {
			CellStruct const target{static_cast<short>(image.MapCoords.X + delta.X),
				static_cast<short>(image.MapCoords.Y + delta.Y)};
			CellClass * const cell = GetCellAt(target);
			CellStruct const at = cell->MapCoords; // +0x24, read before the copy
			Assign_Cell(*cell, image);
			Set_Map_Coords(cell, at);
		}

		// The cells of the new walk in a band at the edges: deleted and
		// made anew, blank (the conditions as the executable has them: W
		// and H this map's new size, the one map's read by address).
		CellIteratorReset();
		for (CellClass * cell = CellIteratorNext(); cell != nullptr; cell = CellIteratorNext()) {
			CellStruct const at = cell->MapCoords;
			int const x = at.X;
			int const y = at.Y;
			int const width = MapRect.Width;
			bool const edge = x + y < width - rect.Y * 2 + 1
				|| y - x > width - 1 + rect.X * 2
				|| x + y > width + (MapRect.Height - rect.Y - Instance.MapRect.Height + oldRows) * 2
				|| x - y > width - 1 + (oldWidth - rect.X - Instance.MapRect.Width) * 2;
			if (!edge) {
				continue;
			}
			CellClass *& slot = Cells.Items[y * 0x200 + x];
			if (slot != nullptr) {
				delete slot; // slot 8 with 1
			}
			slot = new CellClass(); // 0x7C8E17, 0x47BBF0
			Set_Map_Coords(slot, at);
			slot->IsoTileTypeIndex = 0xFFFF; // +0x38
			slot->SubTileIndex = 0;          // +0x11A
			slot->SlopeIndex = 0;            // +0x11C
			slot->OverlayTypeIndex = -1;     // +0x44
			slot->Level = level;             // +0x11B
		}

		ScenarioClass * const scenario = ScenarioClass::Instance; // 0xA8B230
		for (int index = 0; index < 0x2BE; ++index) {
			if (scenario->IsDefinedWaypoint(index)) { // 0x68BD80
				CellStruct waypoint;
				scenario->GetWaypointCoords(&waypoint, index); // 0x68BCC0
				scenario->SetWaypoint(index, waypoint + delta); // 0x42D510, 0x68BF50
			}
		}
		for (int i = 0; i < TubeClass::ArrayCount; ++i) { // 0x8B4148
			TubeClass * const tube = TubeClass::ArrayItems[i]; // 0x8B413C
			tube->EnterCell += delta; // +0x24; 0x588C40
			tube->ExitCell += delta;  // +0x28
		}

		// The difference in leptons: (delta * 256 + 128) less (128, 128, 0),
		// through three Vector3D constructions (0x41C230).
		CoordStruct const centre{0x80, 0x80, 0};
		CoordStruct const moved{delta.X * 0x100 + 0x80, delta.Y * 0x100 + 0x80, 0};
		CoordStruct const shift{moved.X - centre.X, moved.Y - centre.Y, moved.Z - centre.Z};
		for (int i = 0; i < objects.Count; ++i) {
			ObjectClass * const object = static_cast<ObjectClass *>(objects.Items[i]);
			if (object->WhatAmI() == AbstractType::Anim) { // slot 11
				continue;
			}
			CoordStruct const & from = object->Location; // +0x9C
			object->SetLocation(CoordStruct{from.X + shift.X, from.Y + shift.Y, from.Z + shift.Z}); // slot 109
		}
		// The count read once, from the last house down.
		for (int i = HouseClass::ArrayCount - 1; i >= 0; --i) { // 0xA80238
			HouseClass::ArrayItems[i]->ShiftBaseNodes(delta); // 0xA8022C; 0x50D250
		}
		DynamicVectorClass<AnimClass *> & anims = AnimClass::Array; // 0xA8E9A8
		for (int i = 0; i < anims.Count; ++i) {
			AnimClass * const anim = anims.Items[i];
			if (anim->OwnerObject == nullptr) { // +0xCC
				CoordStruct const & from = anim->Location;
				anim->SetLocation(CoordStruct{from.X + shift.X, from.Y + shift.Y, from.Z + shift.Z}); // slot 109
			}
		}

		// Every object with a cell of its foundation outside the diamond
		// leaves the map and is deleted (the list shrinks as it goes, so
		// the same place is looked at again).
		++Unsorted::ScenarioInit; // 0xA8E7AC
		for (int i = 0; i < objects.Count; ++i) {
			ObjectClass * const object = static_cast<ObjectClass *>(objects.Items[i]);
			if (object->WhatAmI() == AbstractType::ParticleSystem
				&& static_cast<ParticleSystemClass *>(object)->Type->BehavesLike == 1) { // +0xAC, +0x2B4
				continue;
			}
			CellStruct cell;
			cell = *object->GetMapCoords(&cell); // slot 110
			CellStruct const * offset = object->GetFoundationData(false); // slot 66
			bool inside = true;
			for (; offset->X != 0x7FFF || offset->Y != 0x7FFF; ++offset) {
				if (!within(static_cast<short>(cell.X + offset->X), static_cast<short>(cell.Y + offset->Y))) {
					inside = false;
					break;
				}
			}
			if (inside) {
				continue;
			}
			// The list read again for each call.
			static_cast<ObjectClass *>(objects.Items[i])->Limbo(); // slot 53
			if (ObjectClass * const gone = static_cast<ObjectClass *>(objects.Items[i])) {
				delete gone; // slot 8 with 1
			}
			--i;
		}
		--Unsorted::ScenarioInit;

		for (int i = 0; i < Cells.Capacity; ++i) {
			CellClass *& slot = Cells.Items[i];
			CellClass * const cell = slot;
			if (cell == nullptr) {
				continue;
			}
			int const x = static_cast<short>(i % 0x200);
			int const y = static_cast<short>(i / 0x200);
			if (!within(x, y)) {
				slot = nullptr;
				delete cell; // slot 8 with 1
			}
		}

		// Bridges laid again from their owner cells (YRpp BridgeOwner,
		// 0x80) that have no owner of their own: BridgeDir (0x800) set
		// lays it in direction 0, else 2; overlays 24 and 25 are laid by
		// 0x47E040, the others by 0x47E470.
		CellIteratorReset();
		for (CellClass * cell = CellIteratorNext(); cell != nullptr; cell = CellIteratorNext()) {
			if ((cell->Flags & 0x80u) == 0 || cell->BridgeOwnerCell != nullptr) { // +0x140, +0x2C
				continue;
			}
			int const direction = static_cast<int>((~cell->Flags >> 11 & 1u) << 1);
			if (cell->OverlayTypeIndex == 0x18 || cell->OverlayTypeIndex == 0x19) { // +0x44
				cell->LayBridge(direction, true);
			} else {
				cell->LayWoodBridge(direction, true);
			}
		}

		if (unknown) {
			InitPathfinding(); // 0x567110
		}
		for (int i = 0; i < objects.Count; ++i) {
			static_cast<ObjectClass *>(objects.Items[i])->Mark(MarkType::Down); // slot 73
		}
		Instance.RedrawSidebar(2); // 0x4F42F0 on 0x87F7E8
	} else if (unknown) {
		InitPathfinding();
	}

	Reconstruct_Cell(&InvalidCell); // 0x47BBF0 over 0xABDC50
	// The copies' buffer freed (0x7C8B3D; null when reuse is set).
}
