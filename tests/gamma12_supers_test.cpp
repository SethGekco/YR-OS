// Library Gamma 12 (Ares 3.0), the eighth batch: the super weapons'
// availability and charging keys (SW.AllowPlayer=, SW.AllowAI=, SW.Shots=,
// SW.AlwaysGranted=, SW.InitialReady=, SW.VirtualCharge=) and the Super
// animation of a restricted weapon, as the library reads and answers them,
// with gamemd's SuperClass::Grant, Lose and SetCharged between. The hooks
// (HouseClass::AISupers and UpdateSuperWeaponsUnavailable,
// SuperClass::ClickFire) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma12.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

SuperClass & Super_For(HouseClass & house, SuperWeaponTypeClass & type)
{
	SuperClass & super = *new SuperClass(&type, &house); // kept
	house.Supers.AddItem(&super);
	return super;
}

void Regrant(SuperClass & super)
{
	Library::Gamma12::Before_Grant(&super);
	super.Grant(false, false, false);
	Library::Gamma12::Granted(&super, false);
}

void TestSupers()
{
	SuperWeaponTypeClass & player = *new SuperWeaponTypeClass("G12SPLAYER"); // kept
	SuperWeaponTypeClass & ai = *new SuperWeaponTypeClass("G12SAI");         // kept
	SuperWeaponTypeClass & shots = *new SuperWeaponTypeClass("G12SSHOTS");   // kept
	SuperWeaponTypeClass & always = *new SuperWeaponTypeClass("G12SALWAYS"); // kept
	SuperWeaponTypeClass & ready = *new SuperWeaponTypeClass("G12SREADY");   // kept
	SuperWeaponTypeClass & virt = *new SuperWeaponTypeClass("G12SVIRT");     // kept
	SuperWeaponTypeClass & neg = *new SuperWeaponTypeClass("G12SNEG");       // kept
	for (SuperWeaponTypeClass * type : {&player, &ai, &shots, &always, &ready, &virt, &neg}) {
		type->RechargeTime = 900;
	}
	BuildingTypeClass & hut = *new BuildingTypeClass("G12SHUT");  // kept
	BuildingTypeClass & stop = *new BuildingTypeClass("G12SSTOP"); // kept
	HouseClass & human = *new HouseClass; // kept
	HouseClass & computer = *new HouseClass; // kept
	HouseClass & neutral = *new HouseClass; // kept
	human.ArrayIndex = 0;
	computer.ArrayIndex = 1;
	neutral.ArrayIndex = 2;
	human.IsHumanPlayer = true;
	human.Type = new HouseTypeClass("G12SGOOD");
	computer.Type = new HouseTypeClass("G12SBAD");
	neutral.Type = new HouseTypeClass("G12SNEUTRAL");
	neutral.Type->MultiplayPassive = true;
	for (HouseClass * house : {&human, &computer, &neutral}) {
		for (SuperWeaponTypeClass * type : {&player, &ai, &shots, &always, &ready, &virt, &neg}) {
			Super_For(*house, *type);
		}
	}

	CCINIClass ini;
	ini.WriteString("G12SPLAYER", "SW.AllowPlayer", "no");
	ini.WriteString("G12SAI", "SW.AllowAI", "no");
	ini.WriteString("G12SSHOTS", "SW.Shots", "2");
	ini.WriteString("G12SALWAYS", "SW.AlwaysGranted", "yes");
	ini.WriteString("G12SREADY", "SW.InitialReady", "yes");
	ini.WriteString("G12SVIRT", "SW.VirtualCharge", "yes");
	ini.WriteString("G12SNEG", "SW.NegBuildings", "G12SSTOP");
	ini.WriteString("G12SHUT", "SuperWeapons", "G12SNEG");
	auto const read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		for (SuperWeaponTypeClass * type : {&player, &ai, &shots, &always, &ready, &virt, &neg}) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
		for (TechnoTypeClass * type : {static_cast<TechnoTypeClass *>(&hut), static_cast<TechnoTypeClass *>(&stop)}) {
			Library::Read_Techno_Type(type, &ini);
		}
	};

	// The Super animation of a restricted listed weapon.
	FakeBuilding & ours = *new FakeBuilding; // kept
	ours.Type = &hut;
	ours.Owner = &human;
	ours.IsAlive = true;
	ours.InLimbo = false;
	FakeBuilding & blocker = *new FakeBuilding; // kept
	blocker.Type = &stop;
	blocker.Owner = &human;
	blocker.IsAlive = true;
	blocker.InLimbo = false;
	BuildingClass * buildings[2] = {&ours, &blocker};
	LentArray<BuildingClass *> lent(BuildingClass::Array, buildings, 2);
	human.Buildings.AddItem(&ours);
	human.Buildings.AddItem(&blocker);
	human.ActiveBuildingTypes.Increment(stop.ArrayIndex);

	read(Library::Id::Gamma11);
	Check("gamma11: the player may", Library::Gamma7::Super_Allowed(&human, player.ArrayIndex));
	Check("gamma11: no building, none", !Library::Gamma7::Super_Given(&computer, always.ArrayIndex, false, nullptr));
	CheckIs("gamma11: a decided weapon shows no animation", Library::Gamma7::Anim_Super(&ours), -1);

	read(Library::Id::Gamma12);
	Check("AllowPlayer=no: not the player's", !Library::Gamma7::Super_Allowed(&human, player.ArrayIndex)
		&& Library::Gamma7::Super_Allowed(&computer, player.ArrayIndex));
	Check("AllowAI=no: not the computer's", !Library::Gamma7::Super_Allowed(&computer, ai.ArrayIndex)
		&& Library::Gamma7::Super_Allowed(&human, ai.ArrayIndex));
	CheckIs("restricted: the Super animation still", Library::Gamma7::Anim_Super(&ours), neg.ArrayIndex);

	// SW.Shots=2.
	SuperClass & shot = *computer.Supers.Items[shots.ArrayIndex];
	Library::Gamma12::Shot(&shot);
	Check("one shot: still there", Library::Gamma7::Super_Allowed(&computer, shots.ArrayIndex)
		&& !computer.RecheckTechTree);
	Library::Gamma12::Shot(&shot);
	Check("two shots: used up, checked at once", !Library::Gamma7::Super_Allowed(&computer, shots.ArrayIndex)
		&& computer.RecheckTechTree);
	Check("another house's own count", Library::Gamma7::Super_Allowed(&human, shots.ArrayIndex));
	computer.RecheckTechTree = false;

	// SW.AlwaysGranted=.
	bool powered = false;
	Check("always granted, no building", Library::Gamma7::Super_Given(&computer, always.ArrayIndex, false, &powered)
		&& powered);
	Check("not a neutral country's", !Library::Gamma7::Super_Given(&neutral, always.ArrayIndex, false, nullptr));
	computer.Defeated = true;
	Check("not a defeated house's", !Library::Gamma7::Super_Given(&computer, always.ArrayIndex, false, nullptr));
	computer.Defeated = false;

	// SW.InitialReady=: charged the first time only.
	Unsorted::CurrentFrame = 1000;
	SuperClass & first = *computer.Supers.Items[ready.ArrayIndex];
	Regrant(first);
	Check("initial: ready at once", first.IsPresent && first.IsReady);
	first.Lose();
	Regrant(first);
	Check("granted again: charging", first.IsPresent && !first.IsReady && first.RechargeTimer.GetTimeLeft() == 900);

	// SW.VirtualCharge=.
	SuperClass & bg = *computer.Supers.Items[virt.ArrayIndex];
	Regrant(bg);
	Check("virtual: charging", bg.RechargeTimer.GetTimeLeft() == 900);
	Unsorted::CurrentFrame = 1100;
	Library::Gamma12::Losing(&bg);
	bg.Lose();
	Unsorted::CurrentFrame = 1400;
	Regrant(bg);
	CheckIs("back: the charge went on", bg.RechargeTimer.GetTimeLeft(), 500);
	Check("not ready yet", !bg.IsReady);
	Library::Gamma12::Losing(&bg);
	bg.Lose();
	Unsorted::CurrentFrame = 2400;
	Regrant(bg);
	Check("back after the time: ready", bg.IsReady);
	SuperClass & plain = *human.Supers.Items[ready.ArrayIndex];
	read(Library::Id::Gamma11);
	Regrant(plain);
	Check("gamma11: no initial charge", !plain.IsReady && plain.RechargeTimer.GetTimeLeft() == 900);
	Library::Clear();
}

} // namespace

int main()
{
	World * world = new World; // kept
	(void)world;
	TestSupers();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
