// Library Delta 2 (Phobos 0.2 to 0.2.2.2), batch a: the series (Delta 1's
// keys go on, Deployed.RememberTarget always on), Move to cell's 1000,
// the bridge tile 255, one pass of DebrisMaximums=, InfiniteMindControl=
// with one node, a dead unit, a failed placement's tab building, the
// rally point sound of an undeploying building, typed characters through
// the layout, the empty preview and the in-process DLL. The hooks (the
// techno's damage and death, CaptureUnit, Guard_Deployer, the team's
// Move to cell, trigger action 125, UnitClass::Mission_Unload, the
// building's click, the Place event, the bridge flag, the aircraft's
// attack, the chat and edit boxes, the preview, WinMain) are checked by
// the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "library/delta1.h"
#include "ini/cciniclass.h"
#include "library/delta2.h"
#include "library/delta6.h"
#include "library/library.h"
#include "platform/com.h"
#include "platform/ime.h"
#include "techno/technoclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <string>

using namespace W12n;

namespace {

WideChar Cyrillic(unsigned char byte)
{
	// Windows-1251's 0xC0 to 0xFF are U+0410 to U+044F.
	return byte >= 0xC0 ? static_cast<WideChar>(0x0410 + (byte - 0xC0)) : static_cast<WideChar>(byte);
}

std::string dllAsked;

bool Dll_Registered(char const * dll, ClassID const &)
{
	dllAsked = dll != nullptr ? dll : "";
	return true;
}

void TestSeries()
{
	UnitTypeClass & tank = *new UnitTypeClass("D2TANK"); // kept
	Library::Clear();
	Check("none: series 0", Library::Delta_Series() == 0 && !Library::Delta2::In_Series());
	Check("none: 128 * Y + X", Library::Delta2::Move_Cell_Scale() == 128);
	Check("none: tile 255 is none", Library::Delta2::No_Bridge_Tile(0xFF) && Library::Delta2::No_Bridge_Tile(0xFFFF));
	Library::Select(Library::Id::Delta1);
	Check("Delta1: series 1, not 2", Library::Delta_Series() == 1 && !Library::Delta2::In_Series());
	Check("Delta1: no target remembered without the key", !Library::Delta1::Remember_Target(&tank));
	Library::Clear();
	Library::Select(Library::Id::Delta2);
	Check("Delta2: series 2, Delta 1 on", Library::Delta_Series() == 2 && Library::Delta2::In_Series()
		&& Library::Delta1::In_Series());
	Check("Delta2: the name", std::string(Library::Name(Library::Id::Delta2)) == "Delta2"
		&& Library::Find("Delta2") == Library::Id::Delta2);
	Check("Delta2: the target always remembered", Library::Delta1::Remember_Target(&tank));
	Check("Delta2: 1000 * Y + X", Library::Delta2::Move_Cell_Scale() == 1000);
	Check("Delta2: tile 255 is a tile", !Library::Delta2::No_Bridge_Tile(0xFF) && Library::Delta2::No_Bridge_Tile(0xFFFF));
	Library::Clear();
}

void TestTypes()
{
	UnitTypeClass & debris = *new UnitTypeClass("D2DEBRIS"); // kept
	debris.DebrisMaximums.AddItem(2);
	Library::Clear();
	Library::Select(Library::Id::Delta2);
	Check("one maximum: gamemd's rounds", !Library::Delta2::Debris_One_Pass(&debris));
	debris.DebrisMaximums.AddItem(1);
	Check("two maximums: one pass", Library::Delta2::Debris_One_Pass(&debris));
	Check("infinite control keeps its victims", Library::Delta2::Keep_Victims(true) && !Library::Delta2::Keep_Victims(false));
	Library::Clear();
	Check("not chosen: rounds, victims freed", !Library::Delta2::Debris_One_Pass(&debris) && !Library::Delta2::Keep_Victims(true));

	// LIBRARY Delta6 DebrisMinimums= and DebrisTypes.Limit= (Phobos 0.5):
	// the one draw within minimum..maximum (`magnitude` gamemd's positive
	// random number); a minimum above the maximum stands for both; past the
	// list gamemd's 0..maximum.
	CCINIClass ini;
	ini.WriteString("D2DEBRIS", "DebrisMinimums", "1,5");
	ini.WriteString("D2DEBRIS", "DebrisTypes.Limit", "no");
	Library::Select(Library::Id::Delta5);
	Library::Read_Techno_Type(&debris, &ini);
	Check("delta5 DebrisMinimums: gamemd's draw", Library::Delta6::Debris_Count(&debris, 0, 2, 7) == 1
		&& Library::Delta6::Debris_Count(&debris, 1, 1, 7) == 1);
	Check("delta5 DebrisTypes.Limit=no: Delta 2's one pass", Library::Delta6::Debris_Limited(&debris));
	Library::Clear();
	Library::Select(Library::Id::Delta6);
	Library::Read_Techno_Type(&debris, &ini);
	Check("delta6 minimum 1, maximum 2: 1 + 7 % 2", Library::Delta6::Debris_Count(&debris, 0, 2, 7) == 2);
	Check("delta6 minimum 1, maximum 2: 1 + 6 % 2", Library::Delta6::Debris_Count(&debris, 0, 2, 6) == 1);
	Check("delta6 minimum 5 over maximum 1: 5", Library::Delta6::Debris_Count(&debris, 1, 1, 7) == 5);
	Check("delta6 past the list: 7 % 4", Library::Delta6::Debris_Count(&debris, 2, 3, 7) == 3);
	Check("delta6 DebrisTypes.Limit=no: rounds", !Library::Delta6::Debris_Limited(&debris));
	Library::Clear();
	Library::Select(Library::Id::Delta6);
	Check("delta6 unset: Delta 2's one pass", Library::Delta6::Debris_Limited(&debris)
		&& Library::Delta6::Debris_Count(&debris, 0, 2, 7) == 1);
	Library::Clear();
}

void TestObjects()
{
	UnitTypeClass & tank = *new UnitTypeClass("D2DEAD"); // kept
	FakeUnit unit;
	unit.Type = &tank;
	unit.Health = 0;
	Library::Clear();
	Check("not chosen: a dead unit is not special", !Library::Delta2::Dead_Already(&unit));
	Library::Select(Library::Id::Delta2);
	Check("a dead unit", Library::Delta2::Dead_Already(&unit));
	unit.Health = 5;
	Check("a living unit", !Library::Delta2::Dead_Already(&unit));

	// An undeploying building: no rally point sound; a factory has it.
	BuildingTypeClass & artillery = *new BuildingTypeClass("D2ARTY"); // kept
	artillery.UndeploysInto = &tank;
	BuildingTypeClass & factory = *new BuildingTypeClass("D2FACT"); // kept
	factory.UndeploysInto = &tank;
	factory.Factory = AbstractType::UnitType;
	FakeBuilding & deployed = *new FakeBuilding; // kept
	deployed.Type = &artillery;
	FakeBuilding & plant = *new FakeBuilding; // kept
	plant.Type = &factory;
	Check("undeploying: no sound", !Library::Delta2::Rally_Sound(&deployed));
	Check("a factory: the sound", Library::Delta2::Rally_Sound(&plant));

	// A failed placement: the building is the tab's again.
	BuildingTypeClass & power = *new BuildingTypeClass("D2POWR"); // kept
	FakeBuilding & placed = *new FakeBuilding; // kept
	placed.Type = &power;
	TechnoClass::ClearSidebarTabObject(nullptr);
	Library::Delta2::Placement_Failed(&placed);
	Check("failed placement: the tab's building", TechnoClass::GetStructureTabObject() == &placed);
	TechnoClass::ClearSidebarTabObject(nullptr);
	Library::Clear();
	Library::Delta2::Placement_Failed(&placed);
	Check("not chosen: the tab stays empty", TechnoClass::GetStructureTabObject() == nullptr);
	Check("not chosen: the sound", Library::Delta2::Rally_Sound(&deployed));
}

void TestPlatform()
{
	Platform::TypedCharHandler = &Cyrillic;
	Platform_RegisterDllClassHandler = &Dll_Registered;
	ClassID const id{0x1440AD10u, 0x6AA8, 0x11D1, {0xB6, 0xF9, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};

	Library::Clear();
	Check("not chosen: the byte", Library::Delta2::Typed_Char(0xC0) == 0xC0);
	Check("not chosen: no empty preview guard", !Library::Delta2::Preview_Empty(0, 10));
	Check("not chosen: no DLL in process", !Library::Delta2::Dll_In_Process("blowfish.dll", id) && dllAsked.empty());

	Library::Select(Library::Id::Delta2);
	Check("the layout's character", Library::Delta2::Typed_Char(0xC0) == 0x0410 && Library::Delta2::Typed_Char(0xFF) == 0x044F);
	Check("Latin unchanged", Library::Delta2::Typed_Char('a') == 'a');
	Check("a wide key unchanged", Library::Delta2::Typed_Char(0x1234) == 0x1234);
	Check("an empty preview", Library::Delta2::Preview_Empty(0, 10) && Library::Delta2::Preview_Empty(10, 0)
		&& !Library::Delta2::Preview_Empty(10, 10));
	Check("the DLL in process", Library::Delta2::Dll_In_Process("blowfish.dll", id) && dllAsked == "blowfish.dll");

	Platform::TypedCharHandler = nullptr;
	Platform_RegisterDllClassHandler = nullptr;
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestSeries();
	TestTypes();
	TestObjects();
	TestPlatform();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
