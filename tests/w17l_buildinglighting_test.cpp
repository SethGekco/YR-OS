// VERIFIES 0x452000
// BuildingClass::UpdateAnimLighting (wave 17b, lower range), run by its
// qualified name on the wave 10a ground with a building whose look (slot
// 26) and iron curtain (slot 88) are scripted. Expected values by hand
// from the disassembly; the tint is TechnoClass's stage 2 (scale 0x200:
// twice the light).
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "airstrike/airstrikeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "map/mapclass.h"

#include <cstdio>

using namespace W12n;

namespace {

struct Lit : FakeBuilding
{
	int VisualCharacter(short specificOwner, HouseClass * whoIsAsking) const override
	{
		++LooksAsked;
		LastLookOwner = specificOwner;
		LastLookHouse = whoIsAsking;
		return Look;
	}
	bool IsIronCurtained() const override { return Curtained; }
	LightConvertClass * GetRemapColour() const override { return Remap; }
	int Look = 0;
	bool Curtained = false;
	LightConvertClass * Remap = nullptr;
	mutable int LooksAsked = 0;
	mutable short LastLookOwner = -1;
	mutable HouseClass * LastLookHouse = reinterpret_cast<HouseClass *>(1);
};

CellClass * CellAt(int x, int y)
{
	return MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
}

void Run()
{
	static BuildingTypeClass type;
	static Lit building;
	building.Type = &type;
	building.Location = CoordStruct{6 * 256 + 128, 6 * 256 + 128, 0};
	LightConvertClass * const palette = reinterpret_cast<LightConvertClass *>(0x1000);
	building.Remap = palette;
	AnimTypeClass lit;
	lit.ShouldUseCellDrawer = true;
	AnimTypeClass plain;
	AnimClass first;
	first.Type = &lit;
	AnimClass second;
	second.Type = &plain;
	AnimClass untyped;
	AnimClass last;
	last.Type = &lit;

	auto ready = [&]() {
		for (AnimClass *& slot : building.Anims) {
			slot = nullptr;
		}
		for (AnimClass * anim : {&first, &second, &untyped, &last}) {
			anim->LightConvert = nullptr;
			anim->TintColor = 1000;
			anim->TranslucencyLevel = 99;
		}
		building.Translucency = 0;
		building.Look = 0;
		building.LooksAsked = 0;
		building.Curtained = false;
		building.Airstrike = nullptr;
		building.Flashing.DurationRemaining = 0;
		building.IronTintStage = 2;
		building.AirstrikeTintStage = 0;
		building.LightDrawn = 0;
		CellAt(6, 6)->Intensity_Normal = 600;
	};

	// The cell's light; cell-drawn animations take it and the palette.
	ready();
	building.Anims[0] = &first;
	building.Anims[3] = &second;
	building.Anims[7] = &untyped;
	building.Anims[20] = &last;
	building.Translucency = 3;
	building.BuildingClass::UpdateAnimLighting();
	Check("light: the cell's", building.LightDrawn == 600);
	Check("light: cell-drawn animations take palette and light", first.LightConvert == palette
		&& first.TintColor == 600 && last.LightConvert == palette && last.TintColor == 600);
	Check("light: the others keep theirs", second.LightConvert == nullptr && second.TintColor == 1000
		&& untyped.LightConvert == nullptr && untyped.TintColor == 1000);
	Check("light: every animation's translucency", first.TranslucencyLevel == 3 && second.TranslucencyLevel == 3
		&& untyped.TranslucencyLevel == 3 && last.TranslucencyLevel == 3);
	Check("light: the look not asked below 15", building.LooksAsked == 0);

	// Translucency 15: asked once per animation present and once more.
	ready();
	building.Anims[0] = &first;
	building.Anims[3] = &second;
	building.Translucency = 15;
	building.Look = 5;
	building.BuildingClass::UpdateAnimLighting();
	Check("15, look 5: 16", first.TranslucencyLevel == 16 && second.TranslucencyLevel == 16);
	Check("15: the look asked three times, with 0 and no house", building.LooksAsked == 3
		&& building.LastLookOwner == 0 && building.LastLookHouse == nullptr);
	ready();
	building.Anims[0] = &first;
	building.Translucency = 15;
	building.Look = 4;
	building.BuildingClass::UpdateAnimLighting();
	Check("15, another look: 15", first.TranslucencyLevel == 15);
	ready();
	building.Translucency = 15;
	building.BuildingClass::UpdateAnimLighting();
	Check("no animations: the last pass only", building.LooksAsked == 1);

	// The light is a signed word: 0xFF00 is -256 (flashing and tint see
	// the negative value).
	ready();
	building.Anims[0] = &first;
	CellAt(6, 6)->Intensity_Normal = 0xFF00;
	building.BuildingClass::UpdateAnimLighting();
	Check("signed light", building.LightDrawn == -256 && first.TintColor == 0xFF00);

	// Flashing (slot 281): 500 more.
	ready();
	building.Anims[0] = &first;
	building.Flashing.DurationRemaining = 2;
	building.BuildingClass::UpdateAnimLighting();
	Check("flashing: 1100", building.LightDrawn == 1100 && first.TintColor == 1100);

	// The effect tint: iron curtained, or the target of its own airstrike.
	ready();
	building.Anims[0] = &first;
	building.Curtained = true;
	building.BuildingClass::UpdateAnimLighting();
	Check("iron curtain: tinted", building.LightDrawn == 1200 && first.TintColor == 1200);
	AirstrikeClass strike;
	ready();
	building.Airstrike = &strike;
	strike.Target = &building;
	building.BuildingClass::UpdateAnimLighting();
	Check("its airstrike on it: tinted", building.LightDrawn == 1200);
	ready();
	building.Airstrike = &strike;
	strike.Target = nullptr;
	building.BuildingClass::UpdateAnimLighting();
	Check("its airstrike elsewhere: not", building.LightDrawn == 600);

	ready();
}

} // namespace

int main()
{
	RulesToTheEnd(); // the types die announcing themselves to the rules
	static World w;
	Run();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
