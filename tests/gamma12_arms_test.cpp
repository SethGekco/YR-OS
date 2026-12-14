// Library Gamma 12 (Ares 3.0), the fifth batch: IsDetachedRailgun=
// (Detached_Railgun), Shift + left click queuing five (Shift_Queue) and
// the Ivan Bomb overlay as gamemd's (Gamma 1's Bomb_Frame through
// BombClass::GetCurrentFlickerFrame). The other hooks
// (TechnoClass::Fire's railgun, SidebarClass's cameo click) are checked by
// the code review.

#include "w12n_common.h"

#include "bomb/bombclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "graphics/shpstruct.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma12.h"
#include "library/library.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

World * world = nullptr;

void TestRailgun()
{
	WeaponTypeClass & detached = *new WeaponTypeClass("G12RDETACH"); // kept
	WeaponTypeClass & off = *new WeaponTypeClass("G12ROFF");         // kept
	WeaponTypeClass & plain = *new WeaponTypeClass("G12RPLAIN");     // kept
	CCINIClass ini;
	ini.WriteString("G12RDETACH", "IsDetachedRailgun", "yes");
	ini.WriteString("G12ROFF", "IsDetachedRailgun", "no");

	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	for (WeaponTypeClass * weapon : {&detached, &off, &plain}) {
		Library::Read_Weapon_Type(weapon, &ini);
	}
	Check("gamma11: no detached railgun", !Library::Gamma12::Detached_Railgun(&detached));
	Library::Select(Library::Id::Gamma12);
	for (WeaponTypeClass * weapon : {&detached, &off, &plain}) {
		Library::Read_Weapon_Type(weapon, &ini);
	}
	Check("IsDetachedRailgun=yes", Library::Gamma12::Detached_Railgun(&detached));
	Check("=no and none", !Library::Gamma12::Detached_Railgun(&off) && !Library::Gamma12::Detached_Railgun(&plain)
		&& !Library::Gamma12::Detached_Railgun(nullptr));
	CCINIClass later;
	later.WriteString("G12RDETACH", "IsDetachedRailgun", "no");
	Library::Read_Weapon_Type(&detached, &later);
	Check("a later =no takes it back", !Library::Gamma12::Detached_Railgun(&detached));
	Library::Clear();
}

void TestShift()
{
	InfantryTypeClass & gi = *new InfantryTypeClass("G12RGI");   // kept
	UnitTypeClass & tank = *new UnitTypeClass("G12RTANK");       // kept
	BuildingTypeClass & yard = *new BuildingTypeClass("G12RYARD"); // kept
	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	Check("gamma11: one", Library::Gamma12::Shift_Queue(&tank, true) == 1);
	Library::Select(Library::Id::Gamma12);
	Check("Shift: five infantry or vehicles", Library::Gamma12::Shift_Queue(&gi, true) == 5
		&& Library::Gamma12::Shift_Queue(&tank, true) == 5);
	Check("no Shift: one", Library::Gamma12::Shift_Queue(&tank, false) == 1);
	Check("a building: one", Library::Gamma12::Shift_Queue(&yard, true) == 1);
	Library::Clear();
}

void TestBombs()
{
	world->Reset();
	world->Rules.IvanTimedDelay = 450;
	world->Rules.IvanIconFlickerRate = 8;
	alignas(SHPStruct) unsigned char raw[sizeof(SHPStruct)] = {};
	SHPStruct * const shape = reinterpret_cast<SHPStruct *>(raw);
	shape->Frames = 13;
	world->Rules.BOMBCURS_SHP = shape;
	WeaponTypeClass & still = *new WeaponTypeClass("G12RSTILL"); // kept
	CCINIClass ini;
	ini.WriteString("G12RSTILL", "IvanBomb.Delay", "120");
	ini.WriteString("G12RSTILL", "IvanBomb.FlickerRate", "0");

	BombClass * const plain = new BombClass;
	plain->PlantingFrame = 1000;
	plain->DetonationFrame = 1450;
	BombClass * const steady = new BombClass;
	steady->PlantingFrame = 1000;
	steady->DetonationFrame = 1450;

	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	Unsorted::CurrentFrame = 1440;
	Check("gamma11: the whole shape", plain->GetCurrentFlickerFrame() == 11);

	Library::Select(Library::Id::Gamma12);
	Library::Read_Weapon_Type(&still, &ini);
	Library::Gamma1::Note_Bomb_Weapon(&still);
	Library::Gamma1::Arm_Bomb(steady);
	Library::Gamma1::Note_Bomb_Weapon(nullptr);
	// bombcurs.shp's 13: six blocks over 450 frames (75 a block), gamemd's.
	Check("gamemd's pairs again", plain->GetCurrentFlickerFrame() == 10);
	Unsorted::CurrentFrame = 1448;
	Check("the flicker's second half", plain->GetCurrentFlickerFrame() == 11);
	Unsorted::CurrentFrame = 1600;
	Check("at most the last block's second frame", plain->GetCurrentFlickerFrame() == 11);
	Unsorted::CurrentFrame = 1074;
	Check("the first block", plain->GetCurrentFlickerFrame() == 0);
	plain->DeathBomb = 1;
	Check("a death bomb: the last frame (12)", plain->GetCurrentFlickerFrame() == 12);
	shape->Frames = 12;
	Check("a death bomb in an even shape: its last", plain->GetCurrentFlickerFrame() == 11);
	plain->DeathBomb = 0;
	// Seven frames: three blocks (150 frames each), the seventh left out.
	shape->Frames = 7;
	Unsorted::CurrentFrame = 1440;
	Check("three blocks: the third", plain->GetCurrentFlickerFrame() == 4);
	Unsorted::CurrentFrame = 1448;
	Check("three blocks: its second frame", plain->GetCurrentFlickerFrame() == 5);
	shape->Frames = 1;
	Check("no whole block: the first frame", plain->GetCurrentFlickerFrame() == 0);
	// A rate of 0: twelve frames over the 120 frames' delay, one each 10.
	shape->Frames = 13;
	Check("rate 0: the delay armed", steady->DetonationFrame == 1120);
	Unsorted::CurrentFrame = 1035;
	Check("rate 0: frame by frame", steady->GetCurrentFlickerFrame() == 3);
	Unsorted::CurrentFrame = 1037;
	Check("rate 0: no flicker", steady->GetCurrentFlickerFrame() == 3);
	Unsorted::CurrentFrame = 1119;
	Check("rate 0: the last block's second frame", steady->GetCurrentFlickerFrame() == 11);
	world->Rules.BOMBCURS_SHP = nullptr;
	delete plain;
	delete steady;
	Library::Clear();
}

} // namespace

int main()
{
	world = new World;
	TestRailgun();
	TestShift();
	TestBombs();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
