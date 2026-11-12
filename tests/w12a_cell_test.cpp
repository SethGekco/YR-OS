// A cell's starting values and its end (wave 12a).
// VERIFIES 0x47BBF0 (CellClass::CellClass)
// VERIFIES 0x47BB60 (CellClass::~CellClass)
// VERIFIES 0x487E80 (CellClass::~CellClass, deleting)
//
// Expected values by hand from the disassembly of 0x47BBF0 and the
// pseudocode of 0x47BB60. What the destructor clears in the cell itself is
// not observable once the cell has gone; its effects on the list and the
// palette are.
#include "cell/cellclass.h"
#include "game/globals.h"
#include "lighting/lightconvertclass.h"
#include "scenario/scenarioclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

int listsGone = 0;

// A fogged-objects list that says when it goes.
struct WatchedList : DynamicVectorClass<FoggedObjectClass *>
{
	~WatchedList() override { ++listsGone; }
};

// A cell that says when it goes.
int cellsGone = 0;

struct WatchedCell : CellClass
{
	~WatchedCell() override
	{
		// The derived destructor runs first: the cell's own body has not.
		++cellsGone;
	}
};

void Test_Constructor()
{
	static ScenarioClass scenario;
	ScenarioClass * const oldScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	scenario.UniqueID = 70;
	CellClass cell;
	Check("ctor: a unique id", cell.UniqueID == 71 && scenario.UniqueID == 71);
	Check("ctor: the zero cell, nothing kept", cell.MapCoords.X == 0 && cell.MapCoords.Y == 0
		&& cell.FoggedObjects == nullptr && cell.BridgeOwnerCell == nullptr && cell.unknown_30 == nullptr
		&& cell.LightConvert == nullptr && cell.AttachedTag == nullptr && cell.Rubble == nullptr);
	Check("ctor: no tile", cell.IsoTileTypeIndex == 0xFFFF);
	Check("ctor: no overlay, smudge or owners", cell.OverlayTypeIndex == -1 && cell.SmudgeTypeIndex == -1
		&& cell.Passability == 0 && cell.WallOwnerIndex == -1 && cell.InfantryOwnerIndex == -1
		&& cell.AltInfantryOwnerIndex == -1);
	Check("ctor: the frames", cell.VisibleFrame == -1 && cell.unknown_60 == -1 && cell.RedrawFrame == -1);
	Check("ctor: the viewport rectangle", cell.InViewportRect.X == 0 && cell.InViewportRect.Y == 0
		&& cell.InViewportRect.Width == 0 && cell.InViewportRect.Height == 0);
	bool sensors = true;
	for (int i = 0; i < 0x18; ++i) {
		sensors = sensors && cell.SensorsOfHouses[i] == 0 && cell.DisguiseSensorsOfHouses[i] == 0;
	}
	Check("ctor: no cloak, sensors or base spacing", cell.CloakedByHouses == 0 && sensors
		&& cell.BaseSpacerOfHouses == 0);
	Check("ctor: nothing standing here", cell.Jumpjet == nullptr && cell.FirstObject == nullptr
		&& cell.AltObject == nullptr && cell.Land == LandType::Clear);
	Check("ctor: no radiation", cell.RadLevel == 0.0 && cell.RadSite == nullptr && cell.PixelFX == nullptr
		&& cell.OccupyHeightsCoveringMe == 0);
	Check("ctor: full light", cell.Intensity == 0x10000u && cell.Ambient == 0 && cell.Intensity_Normal == 1000
		&& cell.Intensity_Terrain == 1000 && cell.Color1_Blue == 1000 && cell.Color2_Red == 1000
		&& cell.Color2_Green == 1000 && cell.Color2_Blue == 1000);
	Check("ctor: no tube", cell.TubeIndex == -1);
	Check("ctor: the bytes from +0x118", cell.unknown_118 == -1 && !cell.IsIceGrowthAllowed && cell.SubTileIndex == 0
		&& cell.Level == 0 && cell.SlopeIndex == 0 && cell.unknown_11D == 0 && cell.OverlayData == 0
		&& cell.SmudgeData == 0 && cell.BlockedNeighbours == 0);
	Check("ctor: shrouded and fogged", cell.Visibility == -2 && cell.Foggedness == -2);
	Check("ctor: nothing occupied", cell.OccupationFlags == 0 && cell.AltOccupationFlags == 0);
	Check("ctor: one shroud count", cell.ShroudCounter == 1 && cell.GapsCoveringThisCell == 0
		&& !cell.VisibilityChanged && cell.unknown_13C == 0);
	Check("ctor: no flags", cell.Flags == 0 && cell.AltFlags == 0);

	// Without a scenario the id is 0 (AbstractClass::Create_ID).
	ScenarioClass::Instance = nullptr;
	CellClass loose;
	Check("ctor: no scenario, id 0", loose.UniqueID == 0);
	ScenarioClass::Instance = oldScenario;
}

void Test_Destructor()
{
	// A made-up palette: only its count is touched.
	alignas(LightConvertClass) static unsigned char storage[sizeof(LightConvertClass)];
	LightConvertClass * const palette = reinterpret_cast<LightConvertClass *>(storage);
	ObjectClass * const someone = reinterpret_cast<ObjectClass *>(storage); // never followed

	// In a game: the list deleted, the palette's count lowered.
	Game::IsActive = true;
	palette->RefCount = 5;
	listsGone = 0;
	cellsGone = 0;
	CellClass * cell = new WatchedCell;
	cell->MapCoords = CellStruct{3, 4};
	cell->FoggedObjects = new WatchedList;
	cell->LightConvert = palette;
	cell->FirstObject = someone;
	delete cell; // slot 8, flag 1 (0x487E80)
	Check("dtor: the cell went", cellsGone == 1);
	Check("dtor: its fogged list deleted", listsGone == 1);
	Check("dtor: in a game the palette loses a reference", palette->RefCount == 4);

	// Outside a game the count stays. (What the body clears in the cell
	// itself cannot be seen once it has gone.)
	CellClass * const quiet = new CellClass;
	quiet->MapCoords = CellStruct{0, 7};
	quiet->FoggedObjects = new WatchedList;
	quiet->LightConvert = palette;
	quiet->FirstObject = someone;
	listsGone = 0;
	Game::IsActive = false;
	delete quiet;
	Check("dtor: list deleted outside a game too", listsGone == 1);
	Check("dtor: outside a game the count stays", palette->RefCount == 4);

	// At the zero cell the palette keeps its count (kept quirk); a cell
	// with only Y zero is not the zero cell.
	Game::IsActive = true;
	CellClass * const zero = new CellClass;
	zero->LightConvert = palette;
	delete zero;
	Check("dtor: at (0, 0) the palette keeps its count", palette->RefCount == 4);
	CellClass * const row = new CellClass;
	row->MapCoords = CellStruct{9, 0};
	row->LightConvert = palette;
	delete row;
	Check("dtor: at (9, 0) it loses one", palette->RefCount == 3);

	// Without a list or a palette nothing else happens.
	CellClass * const bare = new CellClass;
	bare->MapCoords = CellStruct{1, 1};
	listsGone = 0;
	delete bare;
	Check("dtor: nothing to delete", listsGone == 0 && palette->RefCount == 3);
	Game::IsActive = false;
}

} // namespace

int main()
{
	Test_Constructor();
	Test_Destructor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
