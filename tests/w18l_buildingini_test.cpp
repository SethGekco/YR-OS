// BuildingClass's [Structures] writer (wave 18, lower range): the section
// emptied and one line per building on the map.
//
// Expected values by hand from the disassembly. The buildings are fakes.h
// buildings with real types and a real owner; the line's tag is a tag
// without a trigger list, its spotlight a BuildingLightClass standing by
// itself. The key is the building's id (UniqueID through Fetch_ID); the
// health is the fraction of the type's strength times 256 plus a half,
// chopped; the cell is the location's cell; the facing is the current
// facing in 256 steps, rounded.
// VERIFIES 0x44FE60
// VERIFIES 0x44FEC0
#include "w12n_common.h"

#include "building/buildingclass.h"
#include "buildinglight/buildinglightclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace W12n;

namespace {

std::string Read(INIClass & ini, char const * section, char const * key)
{
	char buffer[0x200] = {};
	ini.ReadString(section, key, "", buffer, sizeof(buffer));
	return buffer;
}

BuildingTypeClass * Type(char const * id, int strength)
{
	// Never deleted: a type's destructor announces it to the rules.
	BuildingTypeClass * const type = new BuildingTypeClass;
	std::strcpy(type->ID, id);
	type->Strength = strength;
	return type;
}

void TestLine()
{
	HouseTypeClass country;
	HouseClass house;
	house.Type = &country;
	std::strcpy(house.PlainName, "Russians");
	BuildingTypeClass * const barracks = Type("NAHAND", 400);
	BuildingTypeClass * const wall = Type("GAPILL", 100);

	FakeBuilding plain;
	plain.Type = barracks;
	plain.Owner = &house;
	Place(plain, CoordStruct{7 * 256 + 20, 9 * 256 + 250, 0});
	plain.UniqueID = 42;
	plain.Health = 201; // 201/400 * 256 = 128.64, +0.5: 129
	plain.PrimaryFacing.SetCurrent(Dir(0x40C0)); // (0x40C0 >> 7) = 129, +1, >> 1: 65

	TagTypeClass * const tagType = new TagTypeClass; // never deleted, as the types
	std::strcpy(tagType->ID, "01000007");
	TagClass * const tag = new TagClass;
	tag->Type = tagType;
	BuildingLightClass * const light = new FakeBuildingLight;
	light->BehaviourMode = SpotlightBehaviour::Circle;

	FakeBuilding full;
	full.Type = barracks;
	full.Owner = &house;
	Place(full, CoordStruct{3 * 256, 4 * 256 + 255, 0});
	full.UniqueID = 7;
	full.Health = 400; // 256.5: 256
	full.PrimaryFacing.SetCurrent(Dir(0xFFC0)); // 511 + 1 = 512, >> 1 = 256, & 0xFF: 0
	full.AttachedTag = tag;
	full.Spotlight = light;
	full.AI_Sellable = true;
	full.BeingProduced = true;
	full.HasPower = true;
	full.UpgradeLevel = 2;
	full.Upgrades[0] = wall;
	full.Upgrades[2] = barracks;
	full.ShouldRebuild = true;
	full.ShowRealName = true;

	{
		CCINIClass ini;
		plain.WriteINILine(&ini);
		Check("plain: the line",
			Read(ini, "Structures", "42") == "Russians,NAHAND,129,7,9,65,None,0,0,0,0,0,None,None,None,0,0");
		full.WriteINILine(&ini);
		Check("full: the line",
			Read(ini, "Structures", "7") == "Russians,NAHAND,256,3,4,0,01000007,1,1,1,2,2,GAPILL,None,NAHAND,1,1");
		CheckIs("two keys", ini.GetKeyCount("Structures"), 2);
	}
	// A tag without a type writes "None"; an upgrade level is a signed
	// byte.
	tag->Type = nullptr;
	full.UpgradeLevel = 0xFF;
	full.Spotlight = nullptr;
	{
		CCINIClass ini;
		full.WriteINILine(&ini);
		Check("tag without a type, level -1, no spotlight",
			Read(ini, "Structures", "7") == "Russians,NAHAND,256,3,4,0,None,1,1,1,-1,0,GAPILL,None,NAHAND,1,1");
	}
	// A line longer than the 128-byte buffer is cut at its end (the
	// original's unbounded sprintf would run past it): the longest owner
	// name, type and tag ids make a 150-character line.
	{
		std::memset(house.PlainName, 'R', 20);
		house.PlainName[20] = '\0';
		std::memset(barracks->ID, 'B', 24);
		barracks->ID[24] = '\0';
		std::memset(wall->ID, 'W', 24);
		wall->ID[24] = '\0';
		std::memset(tagType->ID, 'T', 24);
		tagType->ID[24] = '\0';
		tag->Type = tagType;
		CCINIClass ini;
		full.WriteINILine(&ini);
		std::string const whole = std::string(20, 'R') + "," + std::string(24, 'B') + ",256,3,4,0," + std::string(24, 'T')
			+ ",1,1,1,-1,0," + std::string(24, 'W') + ",None," + std::string(24, 'B') + ",1,1";
		CheckIs("long: the whole line would be 150", static_cast<long long>(whole.size()), 150);
		Check("long: cut at 127 characters", Read(ini, "Structures", "7") == whole.substr(0, 127));
		std::strcpy(barracks->ID, "NAHAND");
		std::strcpy(wall->ID, "GAPILL");
	}
	full.AttachedTag = nullptr;
	Retire(plain);
	Retire(full);
}

void TestSection()
{
	HouseTypeClass country;
	HouseClass house;
	house.Type = &country;
	std::strcpy(house.PlainName, "Americans");
	BuildingTypeClass * const power = Type("GAPOWR", 750);
	BuildingTypeClass * const fence = Type("GAFWLL", 300);
	fence->LaserFence = true;

	FakeBuilding first;
	first.Type = power;
	first.Owner = &house;
	Place(first, Centre(2, 3));
	first.UniqueID = 11;
	first.Health = 750;
	first.PrimaryFacing.SetCurrent(Dir(0x4000)); // 64
	FakeBuilding limbo;
	limbo.Type = power;
	limbo.Owner = &house;
	Place(limbo, Centre(4, 4));
	limbo.UniqueID = 12;
	limbo.InLimbo = true;
	FakeBuilding post;
	post.Type = fence;
	post.Owner = &house;
	Place(post, Centre(5, 5));
	post.UniqueID = 13;
	FakeBuilding last;
	last.Type = power;
	last.Owner = &house;
	Place(last, Centre(6, 1));
	last.UniqueID = 14;
	last.Health = 375; // 0.5 * 256 = 128, +0.5: 128
	last.PrimaryFacing.SetCurrent(Dir(0x8000)); // 128
	{
		BuildingClass * items[4] = {&first, &limbo, &post, &last};
		LentArray<BuildingClass *> lent(BuildingClass::Array, items, 4);
		CCINIClass ini;
		ini.WriteString("Structures", "99", "stale");
		ini.WriteString("Units", "1", "kept");
		BuildingClass::WriteINI(&ini);
		CheckIs("section: two lines", ini.GetKeyCount("Structures"), 2);
		Check("section: the old line went", Read(ini, "Structures", "99").empty());
		Check("section: another section kept", Read(ini, "Units", "1") == "kept");
		Check("section: the first", Read(ini, "Structures", "11") == "Americans,GAPOWR,256,2,3,64,None,0,0,0,0,0,None,None,None,0,0");
		Check("section: limbo and the laser fence skipped",
			Read(ini, "Structures", "12").empty() && Read(ini, "Structures", "13").empty());
		Check("section: the last", Read(ini, "Structures", "14") == "Americans,GAPOWR,128,6,1,128,None,0,0,0,0,0,None,None,None,0,0");
	}
	{
		// No buildings: the section is emptied all the same.
		LentArray<BuildingClass *> lent(BuildingClass::Array, nullptr, 0);
		CCINIClass ini;
		ini.WriteString("Structures", "3", "stale");
		BuildingClass::WriteINI(&ini);
		CheckIs("empty: no lines", ini.GetKeyCount("Structures"), 0);
	}
	Retire(first);
	Retire(limbo);
	Retire(post);
	Retire(last);
}

} // namespace

int main()
{
	World world;
	TestLine();
	TestSection();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_buildingini: all passed\n");
	return 0;
}
