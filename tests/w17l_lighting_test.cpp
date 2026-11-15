// VERIFIES 0x4AE450
// The whole map's lighting made again (wave 17b, lower range):
// DisplayClass::ResetAllLighting on the wave 10a ground, called on a map
// object of its own (the cells are the global map's), with the plain
// light of a stand-in screen surface. Expected values by hand from the
// disassembly.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "cell/cellclass.h"
#include "convert/convertclass.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "lighting/lightconvertclass.h"
#include "tactical/tacticalclass.h"

#include <cstdio>

using namespace W10a;

namespace {

class FakeSurface : public Surface
{
public:
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
};

void Run(World & world)
{
	world.Reset();
	FakeSurface surface;
	Surface * const savedPrimary = ScreenSurface::Primary;
	ScreenSurface::Primary = &surface;
	Drawing::ColorMode = -1;
	LightConvertClass::ColorMode = -1;
	static TacticalClass tactical{};
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = &tactical;
	static DisplayClass * const map = new DisplayClass;

	// A light to throw away, held by a cell and the stand-in cell.
	LightConvertClass::Array.Clear();
	LightConvertClass * const old = LightConvertClass::InitLightConvert(600, 600, 600);
	world.At(3, 4).LightConvert = old;
	world.At(3, 4).Intensity = 5;
	MapClass::InvalidCell.LightConvert = old;
	MapClass::InvalidCell.MapCoords = CellStruct{-1, -1};
	int visited = 0;
	MapClass::Instance.CellIteratorReset();
	while (MapClass::Instance.CellIteratorNext() != nullptr) {
		++visited;
	}
	map->RedrawBitfield = 0;
	map->Redraws = 0;
	tactical.Redrawing = false;

	map->ResetAllLighting();
	Check("one light left", LightConvertClass::Array.Count == 1);
	if (LightConvertClass::Array.Count == 1) {
		LightConvertClass * const made = LightConvertClass::Array.Items[0];
		CellClass const & cell = world.At(3, 4);
		Check("the cells take the plain light", made != nullptr && cell.LightConvert == made
			&& world.At(9, 9).LightConvert == made);
		Check("the cells' numbers worked out again (the scale given)", cell.Intensity == 0x10000u);
		Check("the stand-in cell forgets its own, its reference kept", MapClass::InvalidCell.LightConvert == nullptr
			&& made != nullptr && made->RefCount == 1 + visited);
		MapClass::Instance.CellIteratorReset();
		while (CellClass * const each = MapClass::Instance.CellIteratorNext()) {
			each->LightConvert = nullptr;
		}
		delete made;
	}
	Check("the sidebar redrawn", map->RedrawBitfield == 1 && map->Redraws == 1 && tactical.Redrawing);

	// A redraw of everything already asked for stays.
	LightConvertClass::Array.Clear();
	map->RedrawBitfield = 2;
	map->ResetAllLighting();
	Check("a full redraw stays asked for", map->RedrawBitfield == 2 && map->Redraws == 2);
	if (LightConvertClass::Array.Count == 1) {
		MapClass::Instance.CellIteratorReset();
		while (CellClass * const each = MapClass::Instance.CellIteratorNext()) {
			each->LightConvert = nullptr;
		}
		delete LightConvertClass::Array.Items[0];
	}

	LightConvertClass::Array.Clear();
	MapClass::InvalidCell.LightConvert = nullptr;
	TacticalClass::Instance = savedTactical;
	ScreenSurface::Primary = savedPrimary;
	Drawing::ColorMode = -1;
	LightConvertClass::ColorMode = -1;
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World w;
	Run(w);
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
