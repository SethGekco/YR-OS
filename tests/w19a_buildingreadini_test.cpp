// BuildingClass's [Structures] reader (wave 19a, foundation): real
// buildings made by the line's house and type and put down through the
// real Unlimbo on the wave 10a world.
//
// Expected values by hand from the disassembly: the health is the line's
// number (256 at most) / 256 x Strength, truncated, and within 3 of
// Strength counts as full; a line of the old format packs the cell as x +
// 128 y; the flags default to false, powered to true and the spotlight to
// 1. The buildings are the constructor's (0x43B740, real): HasPower and
// StuffEnabled start true, so "powered" changes nothing and "unpowered"
// takes the power away only from a type that uses it (GoOffline). The
// upgrades go through the real Unlimbo too: the building takes the level
// and the upgrade object is uninitialized (DestroyedObjects).
// VERIFIES 0x44F820
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "trigger/destroyedobjects.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W10a;

namespace {

World * world = nullptr;

CellStruct footprint[2] = {CellStruct{0, 0}, CellStruct{0x7FFF, 0x7FFF}};

BuildingTypeClass * Type(char const * id, int strength)
{
	// Never deleted: a type's destructor announces it to the rules.
	BuildingTypeClass * const type = new BuildingTypeClass;
	std::strcpy(type->ID, id);
	type->Strength = strength;
	type->Shape = Foundation::_1x1;
	type->FoundationData = footprint;
	type->AllowCellContent = true;
	return type;
}

bool At(BuildingClass const * building, int x, int y)
{
	return building->Location.X == x * 256 + 128 && building->Location.Y == y * 256 + 128 && building->Location.Z == 0;
}

// The buildings ReadINI added to Array (after `before`).
std::vector<BuildingClass *> Made(int before)
{
	std::vector<BuildingClass *> made;
	for (int i = before; i < BuildingClass::Array.Count; ++i) {
		made.push_back(BuildingClass::Array.Items[i]);
	}
	return made;
}

// Gone: the real destructor takes each off the map first (BuildingClass::
// Limbo: the cells, the display layer, the logic list, the owner's
// counts). The houses' building lists are emptied before, as the game's
// announcement of a deleted object would empty them: Limbo has the owner
// recount its center (RecalcCenter), which reads every building on its
// list, and a building deleted earlier in the loop would be read freed.
void Remove(std::vector<BuildingClass *> const & made)
{
	for (int i = 0; i < HouseClass::ArrayCount; ++i) {
		HouseClass::ArrayItems[i]->Buildings.Clear();
	}
	for (BuildingClass * building : made) {
		delete building;
	}
	world->Reset();
}

} // namespace

int main()
{
	RulesToTheEnd();
	world = new World; // never deleted
	static HouseTypeClass country;
	static HouseClass house;
	house.Type = &country;
	house.ArrayIndex = 0;
	std::strcpy(house.PlainName, "Russians");
	static HouseClass other;
	other.Type = &country;
	other.ArrayIndex = 1;
	std::strcpy(other.PlainName, "Americans");
	HouseClass * houses[2] = {&house, &other};
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;

	BuildingTypeClass * const power = Type("GAPOWR", 400);
	BuildingTypeClass * const plant = Type("NAPOWR", 400);
	plant->Powered = true;
	BuildingTypeClass * const lab = Type("GALAB", 100);
	lab->NeedsEngineer = true;
	BuildingTypeClass * const plug = Type("GAPLUG", 100);
	std::strcpy(plug->PowersUpBuilding, "GAPOWR");
	std::strcpy(plug->ImageFile, "GAPLUG");
	plug->PowersUpToLevel = 1;
	power->Upgrades = 1;
	BuildingTypeClass * types[4] = {power, plant, lab, plug};
	LentArray<BuildingTypeClass *> lentTypes(BuildingTypeClass::Array, types, 4);
	for (int i = 0; i < 4; ++i) {
		types[i]->ArrayIndex = i;
	}

	TagTypeClass * const tagType = new TagTypeClass; // never deleted, as the types
	std::strcpy(tagType->ID, "01000007");
	TagTypeClass * tagTypes[1] = {tagType};
	LentArray<TagTypeClass *> lentTags(TagTypeClass::Array, tagTypes, 1);

	// A scenario being read: the game running, ScenarioInit counting.
	Game::IsActive = true;
	Unsorted::ScenarioInit = 1;

	// The new format: cells as two numbers.
	{
		ScenarioClass::NewINIFormat = 4;
		SessionClass::Instance.GameMode = 0;
		CCINIClass ini;
		ini.WriteString("Structures", "0", "Russians,GAPOWR,128,5,5,64,None,1,0,1,0,2,None,None,None,1,1");
		ini.WriteString("Structures", "1", "Nobody,GAPOWR,256,6,6,0,None");
		ini.WriteString("Structures", "2", "Russians,UNKNOWN,256,6,6,0,None");
		// Line 3 stops after the cell: the facing's atoi gets the null of
		// the missing token in the executable (a fault); FIX
		// BuildingINIMissingToken reads it as 0, the facing given below.
		ini.WriteString("Structures", "3", Fixes::Enabled ? "Americans,NAPOWR,300,7,6" : "Americans,NAPOWR,300,7,6,0");
		ini.WriteString("Structures", "4", "Russians,NAPOWR,255,6,8,0,None,0,1,0");
		ini.WriteString("Structures", "5", "Russians,GAPOWR,254,8,6,0,None,0,0,0");
		ini.WriteString("Structures", "6", "Russians,GALAB,0,6,6,0,None");
		int const before = BuildingClass::Array.Count;
		BuildingClass::ReadINI(&ini);
		std::vector<BuildingClass *> const made = Made(before);
		Check("new format: five buildings made", made.size() == 5);
		if (made.size() == 5) {
			BuildingClass const & a = *made[0];
			Check("line 0: type, house, cell", a.Type == power && a.Owner == &house && At(&a, 5, 5) && !a.InLimbo);
			Check("line 0: health 128 / 256 of 400", a.Health == 200 && a.EstimatedHealth == 200);
			Check("line 0: the flags", a.AI_Sellable && !a.BeingProduced && a.ShouldRebuild && a.ShowRealName);
			Check("line 0: powered, enabled", a.HasPower && a.StuffEnabled && !a.unknown_bool_41D);
			Check("line 0: no tag (\"None\")", a.AttachedTag == nullptr);

			BuildingClass const & b = *made[1];
			Check("line 3: another house's, the rest defaults", b.Type == plant && b.Owner == &other && At(&b, 7, 6)
				&& !b.AI_Sellable && !b.BeingProduced && !b.ShouldRebuild && !b.ShowRealName && b.HasPower);
			Check("line 3: 300 counts as 256: full", b.Health == 400);

			BuildingClass const & c = *made[2];
			Check("line 4: 255 / 256 of 400 is within 3: full", c.Health == 400);
			Check("line 4: rebuildable; a powered type unpowered goes offline", c.BeingProduced && !c.HasPower
				&& !c.StuffEnabled);

			BuildingClass const & d = *made[3];
			Check("line 5: 254 / 256 of 400 = 396.875: 396", d.Health == 396 && d.EstimatedHealth == 396);
			Check("line 5: unpowered without a drain stays online", d.HasPower && d.StuffEnabled);

			BuildingClass const & e = *made[4];
			Check("line 6: health 0 stays 0", e.Health == 0);
			Check("line 6: needing an engineer, disabled", e.Type == lab && e.HasPower && !e.StuffEnabled);
		}
		Remove(made);
	}

	// The old format: one packed number; a multiplayer game leaves out the
	// player's own buildings.
	{
		ScenarioClass::NewINIFormat = 3;
		SessionClass::Instance.GameMode = 1;
		HouseClass::CurrentPlayer = &other;
		CCINIClass ini;
		ini.WriteString("Structures", "0", "Russians,GAPOWR,256,1029,32,None"); // 5 + 8 * 128
		ini.WriteString("Structures", "1", "Americans,GAPOWR,256,1030,0,None");
		int const before = BuildingClass::Array.Count;
		BuildingClass::ReadINI(&ini);
		std::vector<BuildingClass *> const made = Made(before);
		Check("old format: one building", made.size() == 1);
		if (made.size() == 1) {
			Check("old format: cell (5, 8)", made[0]->Owner == &house && At(made[0], 5, 8) && made[0]->Health == 400);
		}
		Remove(made);
		HouseClass::CurrentPlayer = nullptr;
		SessionClass::Instance.GameMode = 0;
		ScenarioClass::NewINIFormat = 4;
	}

	// Upgrades: as many as the count asks for, of the names on the line or,
	// for an absent name, the line before's (the quirk: the indices are
	// not reset per line). An upgrade with nothing to upgrade does not go
	// down and is deleted.
	{
		CCINIClass ini;
		ini.WriteString("Structures", "0", "Russians,GAPOWR,256,5,5,0,None,0,0,1,1,1,GAPLUG");
		ini.WriteString("Structures", "1", "Russians,GAPOWR,256,7,6,0,None,0,0,1,1,1");
		ini.WriteString("Structures", "2", "Russians,GAPOWR,256,6,8,0,None,0,0,1,0,1");
		ini.WriteString("Structures", "3", "Russians,GAPLUG,256,8,8,0,None");
		int const before = BuildingClass::Array.Count;
		int const destroyed = DestroyedObjects.Count;
		BuildingClass::ReadINI(&ini);
		std::vector<BuildingClass *> const made = Made(before);
		Check("upgrades: three buildings and two upgrade objects", made.size() == 5);
		if (made.size() == 5) {
			Check("upgrades: line 0 upgraded", made[0]->Type == power && made[0]->UpgradeLevel == 1
				&& made[0]->Upgrades[0] == plug);
			Check("upgrades: its upgrade object went (UnInit)", made[1]->Type == plug && !made[1]->IsAlive
				&& made[1]->InLimbo);
			Check("upgrades: line 1 takes line 0's upgrade", made[2]->Type == power && At(made[2], 7, 6)
				&& made[2]->UpgradeLevel == 1 && made[2]->Upgrades[0] == plug && made[3]->Type == plug);
			Check("upgrades: a count of 0 takes none", made[4]->Type == power && At(made[4], 6, 8)
				&& made[4]->UpgradeLevel == 0);
		}
		Check("upgrades: the two upgrade objects destroyed", DestroyedObjects.Count == destroyed + 2);
		DestroyedObjects.Count = destroyed;
		Remove(made);
	}

	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	Game::IsActive = false;
	Unsorted::ScenarioInit = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w19a_buildingreadini: all passed\n");
	return 0;
}
