// The scenario's lighting under the super weapons, and the voxel camera
// (wave 12a).
// VERIFIES 0x53C280 (ScenarioClass::UpdateLighting)
// VERIFIES 0x754BE0 (GetVoxelDefaultMatrix)
//
// Expected values by hand from the disassembly. UpdateLighting picks the
// nuke flash's lighting (also while the chronosphere's screen effect
// runs), else the lightning storm's, else the dominator's (status 1 to 4
// and above 5), else the map's own; the ambient light heads for the
// matching ambient and RecalcLighting (0x53AD00, converted, verified by
// w11u_schemetable_test) hands each tint component times ten, as
// value * 1000 / 100 in 32-bit arithmetic, to every light converter. A
// light converter of the list records what slot 1 is given; the cells'
// lighting RecalcLighting then asks for (0x4AE4C0, a walk over the map's
// cells) is counted through a probe cell of the walk (tests/w12u_relit.h).
// The tint 2147484 wraps: 2147484 * 1000 = 2147484000 is -2147483296 as
// an int, / 100 toward zero -21474832.
#include "w10a_world.h"
#include "ini/cciniclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "super/superweapontypeclass.h"
#include "w12u_relit.h"

#include "convert/bytepalette.h"
#include "drawing/drawing.h"
#include "graphics/matrix3d.h"
#include "graphics/surface.h"
#include "lighting/lightconvertclass.h"
#include "super/chronoscreeneffect.h"
#include "super/lightningstorm.h"
#include "super/nukeflash.h"
#include "super/psydom.h"

#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

struct Relight
{
	int Red, Green, Blue;
	bool Tint;
};

class PlainSurface : public Surface
{
public:
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
};

// A light converter that records what slot 1 is given.
class RecordingLight : public LightConvertClass
{
public:
	RecordingLight(BytePalette const * palette, Surface * surface)
		: LightConvertClass(palette, palette, surface, 1000, 1000, 1000, true, nullptr, 1)
	{
	}
	void UpdateColors(int red, int green, int blue, bool tinted) override
	{
		Relights.push_back(Relight{red, green, blue, tinted});
	}
	std::vector<Relight> Relights;
};

void Quiet()
{
	NukeFlash::Status = 0;
	ChronoScreenEffect::Status = 0;
	LightningStorm::Active = false;
	PsyDom::Status = 0;
}

void TestUpdateLighting()
{
	world.Reset();
	Quiet();
	int const savedDrawingMode = Drawing::ColorMode;
	int const savedLightMode = LightConvertClass::ColorMode;
	Drawing::ColorMode = -1;
	LightConvertClass::ColorMode = -1;
	static BytePalette const palette(ColorStruct{1, 2, 3});
	PlainSurface surface;
	RecordingLight light(&palette, &surface);
	LightConvertClass::Array.AddItem(&light);
	std::vector<Relight> & relights = light.Relights;
	CellsRelit cellsRelit(world.At(5, 5)); // the cells' lighting, 0x4AE4C0

	ScenarioClass & scenario = world.Scenario;
	scenario.AmbientOriginal = 11;
	scenario.NukeAmbient = 22;
	scenario.NukeLighting.Tint = LightingTint{5000000, 2147484, -3};
	scenario.IonAmbient = 33;
	scenario.IonLighting.Tint = LightingTint{12, 34, 56};
	scenario.DominatorAmbient = 44;
	scenario.DominatorLighting.Tint = LightingTint{-7, 0, 1000};
	auto const last = [&](int red, int green, int blue, bool tint) {
		Relight const & relight = relights.back();
		return relight.Red == red && relight.Green == green && relight.Blue == blue && relight.Tint == tint;
	};

	// Nothing under way: the map's own light, no tint.
	scenario.AmbientTarget = 0;
	ScenarioClass::UpdateLighting();
	cellsRelit.Count();
	Check("plain: the map's ambient", scenario.AmbientTarget == 11);
	Check("plain: relit once, -1 each, no tint", relights.size() == 1 && last(-1, -1, -1, false) && cellsRelit.Count() == 1);

	// The nuke flash fading in (status 1): its light, ten times its tint
	// (5000000 * 1000 wraps to 705032704; -3 gives -30).
	NukeFlash::Status = 1;
	ScenarioClass::UpdateLighting();
	cellsRelit.Count();
	Check("nuke: its ambient", scenario.AmbientTarget == 22);
	Check("nuke: ten times the tint, wrapping", relights.size() == 2 && last(7050327, -21474832, -30, true)
		&& cellsRelit.Count() == 2);
	// Fading out (status 2) is not the flash: the storm's light below.
	NukeFlash::Status = 2;
	LightningStorm::Active = true;
	ScenarioClass::UpdateLighting();
	cellsRelit.Count();
	Check("nuke fading out, storm: the storm's ambient", scenario.AmbientTarget == 33);
	Check("storm: ten times its tint", last(120, 340, 560, true) && cellsRelit.Count() == 3);
	// The chronosphere's screen effect takes the nuke's light, even over a
	// storm.
	ChronoScreenEffect::Status = 3;
	ScenarioClass::UpdateLighting();
	cellsRelit.Count();
	Check("chrono effect: the nuke's light over the storm", scenario.AmbientTarget == 22
		&& last(7050327, -21474832, -30, true));
	ChronoScreenEffect::Status = 0;
	NukeFlash::Status = 0;

	// The storm over the dominator.
	PsyDom::Status = 2;
	ScenarioClass::UpdateLighting();
	cellsRelit.Count();
	Check("storm over the dominator", scenario.AmbientTarget == 33);
	LightningStorm::Active = false;
	// The dominator: statuses 1 to 4 and 6 (anything but 0 and 5).
	unsigned const lit[5] = {1, 2, 3, 4, 6};
	for (unsigned status : lit) {
		PsyDom::Status = status;
		scenario.AmbientTarget = 0;
		ScenarioClass::UpdateLighting();
		cellsRelit.Count();
		Check("dominator: its ambient and ten times its tint", scenario.AmbientTarget == 44
			&& last(-70, 0, 10000, true));
	}
	PsyDom::Status = 5;
	ScenarioClass::UpdateLighting();
	cellsRelit.Count();
	Check("dominator at 5: the map's own light", scenario.AmbientTarget == 11 && last(-1, -1, -1, false));
	Check("one cell relighting per call", cellsRelit.Count() == 11 && relights.size() == 11);

	// Library Alpha 2 (RockPatch 1.05): a Psychic Dominator clone's run
	// takes its own ambient and tint, the map's where a key is missing.
	{
		SuperWeaponTypeClass * const type = new SuperWeaponTypeClass("W12ADOM");
		CCINIClass ini;
		ini.WriteString("W12ADOM", "Type", "NewDominator");
		ini.WriteString("W12ADOM", "DomAmbient", "120");
		ini.WriteString("W12ADOM", "DomRed", "85");
		Library::Select(Library::Id::Alpha2);
		Library::Alpha2::Read_Super_Weapon_Type(type, &ini);
		Library::Alpha2::Start_Dominator(type);
		PsyDom::Status = 2;
		ScenarioClass::UpdateLighting();
		Check("alpha2 dominator clone: its ambient and tint", scenario.AmbientTarget == 120 && last(850, 0, 10000, true));
		Library::Clear();
		ScenarioClass::UpdateLighting();
		Check("without the library: the map's", scenario.AmbientTarget == 44 && last(-70, 0, 10000, true));
		PsyDom::Status = 5;
	}
	// Library Alpha 3 (RockPatch 1.06): DomLight=no keeps a clone's run
	// from lighting the map; Alpha 2 does not read the key.
	{
		SuperWeaponTypeClass * const type = new SuperWeaponTypeClass("W12ADOML");
		CCINIClass ini;
		ini.WriteString("W12ADOML", "Type", "NewDominator");
		ini.WriteString("W12ADOML", "DomAmbient", "120");
		ini.WriteString("W12ADOML", "DomRed", "85");
		ini.WriteString("W12ADOML", "DomLight", "no");
		Library::Select(Library::Id::Alpha3);
		Library::Alpha2::Read_Super_Weapon_Type(type, &ini);
		Library::Alpha2::Start_Dominator(type);
		PsyDom::Status = 2;
		scenario.AmbientTarget = 0;
		ScenarioClass::UpdateLighting();
		Check("alpha3 DomLight=no: the map's own light", scenario.AmbientTarget == 11 && last(-1, -1, -1, false));
		Library::Clear();
		Library::Select(Library::Id::Alpha2);
		Library::Alpha2::Read_Super_Weapon_Type(type, &ini);
		Library::Alpha2::Start_Dominator(type);
		ScenarioClass::UpdateLighting();
		Check("alpha2 does not read DomLight: its own light", scenario.AmbientTarget == 120
			&& last(850, 0, 10000, true));
		Library::Clear();
		PsyDom::Status = 5;
	}

	LightConvertClass::Array.RemoveItem(LightConvertClass::Array.FindItemIndex(&light));
	Drawing::ColorMode = savedDrawingMode;
	LightConvertClass::ColorMode = savedLightMode;
	Quiet();
	world.Reset();
}

void TestVoxelDefaultMatrix()
{
	Matrix3D const saved = VoxelDefaultMatrix;
	for (int row = 0; row < 3; ++row) {
		for (int column = 0; column < 4; ++column) {
			VoxelDefaultMatrix.row[row][column] = static_cast<float>(row * 10 + column) + 0.5f;
		}
	}
	Matrix3D result{};
	Matrix3D * const answered = GetVoxelDefaultMatrix(&result);
	bool same = true;
	for (int row = 0; row < 3; ++row) {
		for (int column = 0; column < 4; ++column) {
			same = same && result.row[row][column] == static_cast<float>(row * 10 + column) + 0.5f;
		}
	}
	Check("voxel matrix: answers its buffer", answered == &result);
	Check("voxel matrix: all twelve copied", same);
	VoxelDefaultMatrix = saved;
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	TestUpdateLighting();
	TestVoxelDefaultMatrix();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
