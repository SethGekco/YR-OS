// Library Gamma 6 (Ares 0.8): the EMPulse super weapon. Type=EMPulse (a
// new type: no gamemd kind, the AI does not fire it), its cannons
// (EMPulse.Cannons=, else every EMPulseCannon=yes type; a Primary
// needed), their range (SW.RangeMinimum= 0: off, below 0 the Primary's
// MinimumRange; SW.RangeMaximum= -1: the Primary's Range), EMPulse.Linked=,
// SW.MaxCount= (1), EMPulse.TargetSelf= (no range; a bullet detonated on
// each), the pulse cannon's EMPulse.PulseBall= and EMPulse.PulseDelay=,
// and the targeting cursor's range (Out_Of_Range). The pulse cannon's
// mission (BuildingClass::Mission_Missile) and a building firing its
// Primary are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "platform/com.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

ClassID const BulletClassId{0x0E272DC9, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};

int asked = 0;

long Count(ClassID const &, void ** out)
{
	++asked;
	*out = nullptr;
	return static_cast<long>(0x80004005u); // E_FAIL: none made
}

CellStruct Off(int x, int y)
{
	return CellStruct{static_cast<short>(x), static_cast<short>(y)};
}

CellStruct Cell_Of(ObjectClass const & object)
{
	CoordStruct where;
	object.GetCoords(&where);
	return CellStruct{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	BulletTypeClass & shell = *new BulletTypeClass; // kept
	std::strcpy(shell.ID, "G6PULSESHELL");
	WeaponTypeClass & pulse = *new WeaponTypeClass("G6PULSEGUN"); // kept
	pulse.Projectile = &shell;
	pulse.Range = 6 * 256;
	pulse.MinimumRange = 2 * 256;
	pulse.Damage = 50;
	BuildingTypeClass & cannonType = *new BuildingTypeClass("G6PULSECANNON"); // kept
	BuildingTypeClass & tower = *new BuildingTypeClass("G6PULSETOWER"); // kept
	BuildingTypeClass & unarmed = *new BuildingTypeClass("G6PULSEHUT"); // kept
	cannonType.EMPulseCannon = true;
	cannonType.Weapon[0].WeaponType = &pulse;
	tower.Weapon[0].WeaponType = &pulse;
	unarmed.EMPulseCannon = true;
	AnimTypeClass & ball = *new AnimTypeClass("G6PULSEBALL"); // kept
	SuperWeaponTypeClass & plain = *new SuperWeaponTypeClass("G6EMPPLAIN"); // kept
	SuperWeaponTypeClass & linked = *new SuperWeaponTypeClass("G6EMPLINK"); // kept
	SuperWeaponTypeClass & towers = *new SuperWeaponTypeClass("G6EMPTOWER"); // kept
	SuperWeaponTypeClass & self = *new SuperWeaponTypeClass("G6EMPSELF"); // kept
	CCINIClass rules;
	for (char const * id : {"G6EMPPLAIN", "G6EMPLINK", "G6EMPTOWER", "G6EMPSELF"}) {
		rules.WriteString(id, "Type", "EMPulse");
	}
	rules.WriteString("G6EMPLINK", "EMPulse.Linked", "yes");
	rules.WriteString("G6EMPLINK", "SW.MaxCount", "-1");
	rules.WriteString("G6EMPLINK", "SW.RangeMinimum", "-1");
	rules.WriteString("G6EMPLINK", "EMPulse.PulseBall", "G6PULSEBALL");
	rules.WriteString("G6EMPLINK", "EMPulse.PulseDelay", "12");
	rules.WriteString("G6EMPTOWER", "EMPulse.Cannons", "G6PULSETOWER");
	rules.WriteString("G6EMPTOWER", "SW.RangeMaximum", "3");
	rules.WriteString("G6EMPSELF", "EMPulse.TargetSelf", "yes");
	rules.WriteString("G6EMPSELF", "SW.MaxCount", "2");
	rules.WriteString("G6EMPSELF", "EMPulse.PulseBall", "none");
	auto const read = [&]() {
		for (SuperWeaponTypeClass * type : {&plain, &linked, &towers, &self}) {
			type->Type = 5;
			Library::Read_Super_Weapon_Type(type, &rules);
		}
	};

	HouseClass & mine = *new HouseClass; // kept
	HouseClass & foe = *new HouseClass; // kept
	mine.ArrayIndex = 0;
	foe.ArrayIndex = 1;
	FakeBuilding near;
	FakeBuilding far;
	FakeBuilding theirs;
	FakeBuilding hut;
	FakeBuilding guard;
	near.Type = &cannonType;
	far.Type = &cannonType;
	theirs.Type = &cannonType;
	hut.Type = &unarmed;
	guard.Type = &tower;
	near.Owner = far.Owner = hut.Owner = guard.Owner = &mine;
	theirs.Owner = &foe;
	Place(near, Centre(2, 2));
	Place(far, Centre(14, 2));
	Place(theirs, Centre(2, 4));
	Place(hut, Centre(3, 3));
	Place(guard, Centre(2, 12));
	for (FakeBuilding * building : {&near, &far, &hut, &guard}) {
		mine.Buildings.AddItem(building);
	}
	foe.Buildings.AddItem(&theirs);
	CellStruct const nearCell = Cell_Of(near);
	CellStruct const guardCell = Cell_Of(guard);
	CellStruct const target = Off(nearCell.X + 4, nearCell.Y); // 4 from near, 8 from far
	CellStruct const close = Off(nearCell.X + 1, nearCell.Y); // within the MinimumRange
	CellStruct const nowhere = Off(nearCell.X + 11, nearCell.Y + 11);

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	read();
	Check("gamma5: no such type", Library::Gamma1::New_Kind(&plain) == 0 && plain.Type == 5);
	Check("gamma5: no cannons", Library::Gamma6::Pulse_Cannons(&plain, &mine, target).empty());

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	Check("gamma6: a new type", Library::Gamma1::New_Kind(&plain) == 6 && Library::Gamma1::Is_New_Type(&plain)
		&& plain.Type == -1);
	Check("gamma6: the AI does not fire it", Library::Gamma2::AI_Targeting(&plain) == Library::Gamma2::Targeting_None);
	Check("gamma6: an EMPulseCannon with a Primary, the firer's",
		Library::Gamma6::Pulse_Cannon(&plain, &near, &mine) && !Library::Gamma6::Pulse_Cannon(&plain, &hut, &mine)
			&& !Library::Gamma6::Pulse_Cannon(&plain, &guard, &mine) && !Library::Gamma6::Pulse_Cannon(&plain, &theirs, &mine));
	auto cannons = Library::Gamma6::Pulse_Cannons(&plain, &mine, target);
	Check("gamma6: within the Primary's Range, one", cannons.size() == 1 && cannons[0] == &near);
	Check("gamma6: none beyond it", Library::Gamma6::Pulse_Cannons(&plain, &mine, nowhere).empty());
	Check("gamma6: SW.RangeMinimum= 0 is off", Library::Gamma6::Pulse_Cannons(&plain, &mine, close).size() == 1);
	Check("gamma6: below 0, the Primary's MinimumRange", Library::Gamma6::Pulse_Cannons(&linked, &mine, close).empty());
	cannons = Library::Gamma6::Pulse_Cannons(&linked, &mine, target);
	Check("gamma6: EMPulse.Linked=, every cannon", cannons.size() == 2);
	Check("gamma6: EMPulse.Cannons=", Library::Gamma6::Pulse_Cannon(&towers, &guard, &mine)
		&& !Library::Gamma6::Pulse_Cannon(&towers, &near, &mine));
	Check("gamma6: SW.RangeMaximum=", Library::Gamma6::Pulse_Cannons(&towers, &mine, Off(guardCell.X, guardCell.Y - 3)).size() == 1
		&& Library::Gamma6::Pulse_Cannons(&towers, &mine, Off(guardCell.X, guardCell.Y - 4)).empty());
	Check("gamma6: out of range for the cursor", Library::Gamma6::Out_Of_Range(&plain, &mine, nowhere)
		&& !Library::Gamma6::Out_Of_Range(&plain, &mine, target));
	Check("gamma6: EMPulse.TargetSelf=, anywhere, SW.MaxCount=",
		Library::Gamma6::Pulse_Cannons(&self, &mine, nowhere).size() == 2
			&& !Library::Gamma6::Out_Of_Range(&self, &mine, nowhere));
	Check("gamma6: PULSBALL and 32 by default", Library::Gamma6::Pulse_Delay(&near) == 32);

	SuperClass launcher;
	launcher.Type = &linked;
	launcher.Owner = &mine;
	Check("gamma6: two pulse cannons fired", Library::Gamma6::Launch_Pulse(&launcher, target) == 2);
	Check("gamma6: at the house's EMPTarget", mine.EMPTarget.X == target.X && mine.EMPTarget.Y == target.Y);
	Check("gamma6: on the missile mission", near.QueuedMission == Mission::Missile || near.CurrentMission == Mission::Missile);
	Check("gamma6: the weapon's ball and delay", Library::Gamma6::Pulse_Ball(&near) == &ball
		&& Library::Gamma6::Pulse_Delay(&far) == 12);
	Platform_RegisterComClass(BulletClassId, Count);
	launcher.Type = &self;
	asked = 0;
	Check("gamma6: two detonated on themselves", Library::Gamma6::Launch_Pulse(&launcher, nowhere) == 2 && asked == 2);
	Platform_ClearComClasses();

	Library::Clear();
	Check("cleared: PULSBALL again", Library::Gamma6::Pulse_Delay(&near) == 32);
	mine.Buildings.Clear();
	foe.Buildings.Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
