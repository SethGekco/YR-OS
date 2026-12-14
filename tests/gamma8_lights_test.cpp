// Library Gamma 8 (Ares 0.C): the lights. A moving alpha light is off
// while its object is cloaked, disguised as a terrain object or below the
// surface; a spotlight's owner is kept through the cloak (the light is not
// lost), the light hidden while the owner is cloaked, deactivated, being
// warped out or burrowed; Spotlight.StartHeight= defaults to 430 (Gamma
// 1: 250) and is 0 or more; AttachedTo=barrel is no longer read. The draw
// hooks (AlphaShapeClass's DrawIntoCell and DrawIntoArea, Gamma 1's
// Move_Alpha_Lights, BuildingLightClass::DrawIt) are checked by the code
// review; BuildingLightClass::PointerExpired is run here.

#include "w10a_world.h"
#include "fakes.h"

#include "alphashape/alphashapeclass.h"
#include "buildinglight/buildinglightclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma8.h"
#include "library/library.h"
#include "terraintype/terraintypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

void TestAlpha()
{
	TerrainTypeClass & tree = *new TerrainTypeClass("G8LTREE"); // kept
	InfantryTypeClass & soldier = *new InfantryTypeClass("G8LGI"); // kept
	UnitTypeClass & tank = *new UnitTypeClass("G8LMIRAGE"); // kept
	FakeUnit unit;
	unit.Type = &tank;
	unit.Location = CoordStruct{6 * 256 + 128, 6 * 256 + 128, 0};
	unit.IsAlive = true;
	AlphaShapeClass shape;
	shape.AttachedTo = &unit;

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	unit.CloakState = 2;
	Check("gamma7: a cloaked unit's light shows", !Library::Gamma8::Alpha_Light_Hidden(&shape));
	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Check("gamma8: cloaked, off", Library::Gamma8::Alpha_Light_Hidden(&shape));
	unit.CloakState = 1;
	Check("gamma8: still cloaking, on", !Library::Gamma8::Alpha_Light_Hidden(&shape));
	unit.CloakState = 0;
	Check("gamma8: uncloaked, on", !Library::Gamma8::Alpha_Light_Hidden(&shape));
	unit.Disguised = true;
	unit.Disguise = &tree;
	Check("gamma8: a tree, off", Library::Gamma8::Alpha_Light_Hidden(&shape));
	unit.Disguise = &soldier;
	Check("gamma8: a soldier, on", !Library::Gamma8::Alpha_Light_Hidden(&shape));
	unit.Disguised = false;
	unit.Disguise = nullptr;
	unit.Height = -256; // the fakes' GetHeight (a tunneller dug in)
	Check("gamma8: below the surface, off", Library::Gamma8::Alpha_Light_Hidden(&shape));
	unit.Height = 0;
	shape.IsObjectGone = true;
	unit.CloakState = 2;
	Check("gamma8: a light whose object went", !Library::Gamma8::Alpha_Light_Hidden(&shape));
	unit.CloakState = 0;
	shape.AttachedTo = nullptr;
	Library::Clear();
}

void TestSpotlights()
{
	UnitTypeClass & jeep = *new UnitTypeClass("G8LJEEP"); // kept
	jeep.Turret = true;
	CCINIClass ini;
	ini.WriteString("G8LJEEP", "HasSpotlight", "yes");
	ini.WriteString("G8LJEEP", "Spotlight.AttachedTo", "barrel");
	FakeUnit unit;
	unit.Type = &jeep;
	unit.Location = CoordStruct{4 * 256 + 128, 4 * 256 + 128, 0};
	unit.IsAlive = true;
	unit.InLimbo = false;
	DirStruct north;
	north.Raw = 0;
	north.Padding = 0;
	DirStruct east;
	east.Raw = 0x4000;
	east.Padding = 0;
	unit.PrimaryFacing.SetCurrent(north);
	unit.SecondaryFacing.SetCurrent(north);
	unit.BarrelFacing.SetCurrent(east);
	BuildingLightClass light;
	light.OwnerObject = &unit;

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Library::Gamma1::Read_Techno_Type(&jeep, &ini);
	Check("gamma7: no StartHeight, 250", Library::Gamma1::Spotlight_Height(&unit, 0x1AE) == 250);
	Library::Gamma1::Aim_Spotlight(&light);
	Check("gamma7: along the barrel", light.Location.X - unit.Location.X > 1000);
	unit.CloakState = 2;
	Check("gamma7: a cloaked unit's light shows", !Library::Gamma8::Spotlight_Hidden(&unit));
	light.PointerExpired(&unit, false);
	Check("gamma7: the cloak loses the light", light.OwnerObject == nullptr);
	unit.CloakState = 0;
	light.OwnerObject = &unit;

	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Library::Gamma1::Read_Techno_Type(&jeep, &ini);
	Check("gamma8: no StartHeight, 430", Library::Gamma1::Spotlight_Height(&unit, 0x1AE) == 430);
	Library::Gamma1::Aim_Spotlight(&light);
	int const dy = light.Location.Y - unit.Location.Y;
	Check("gamma8: barrel not read, the body", dy < -1000 && light.Location.X - unit.Location.X < 10);
	CCINIClass low;
	low.WriteString("G8LJEEP", "Spotlight.StartHeight", "-40");
	Library::Gamma1::Read_Techno_Type(&jeep, &low);
	Check("gamma8: 0 or more", Library::Gamma1::Spotlight_Height(&unit, 0x1AE) == 0);

	unit.CloakState = 2;
	Check("gamma8: cloaked, hidden", Library::Gamma8::Spotlight_Hidden(&unit));
	light.PointerExpired(&unit, false);
	Check("gamma8: the cloak keeps the light", light.OwnerObject == &unit);
	light.PointerExpired(&unit, true);
	Check("gamma8: a removal still ends it", light.OwnerObject == nullptr);
	light.OwnerObject = &unit;
	unit.CloakState = 0;
	light.PointerExpired(&unit, false);
	Check("gamma8: not cloaked, gamemd's", light.OwnerObject == nullptr);
	light.OwnerObject = nullptr;
	Check("gamma8: uncloaked, shown", !Library::Gamma8::Spotlight_Hidden(&unit));
	unit.Deactivated = true;
	Check("gamma8: deactivated, hidden", Library::Gamma8::Spotlight_Hidden(&unit));
	unit.Deactivated = false;
	unit.BeingWarpedOut = true;
	Check("gamma8: warped out, hidden", Library::Gamma8::Spotlight_Hidden(&unit));
	unit.BeingWarpedOut = false;
	unit.Height = -256;
	Check("gamma8: burrowed, hidden", Library::Gamma8::Spotlight_Hidden(&unit));
	unit.Height = 0;
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestAlpha();
	TestSpotlights();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
