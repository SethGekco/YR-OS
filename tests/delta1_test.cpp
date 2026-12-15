// Library Delta 1 (Phobos 0.1 and 0.1.1): the family (chosen beside an
// Ares series), the keys, TransactMoney=, DiskLaser.Radius=, the box
// selection's priority, HealthBar.Hide=, the debris shadows, the upgrade
// owners and buildings, and a deploying vehicle's mind control. SpySat=,
// BigGap=, Deployed.RememberTarget= and the hooks (BulletClass::Detonate,
// DiskLaserClass::Update, TacticalClass::SelectInRect, TechnoClass::
// DrawHealthBar, AnimClass's drawing, BuildingClass::CanTakeUpgrade and
// Unlimbo, UnitClass::UpdateFiring and TryToDeploy, BuildingClass::
// Mission_Construction) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "game/initialvalues.h"
#include "library/delta1.h"
#include "library/delta3.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <memory>

using namespace W12n;

namespace {

void TestFamily()
{
	Library::Clear();
	Check("found by name", Library::Find("Delta1") == Library::Id::Delta1);
	Library::Select(Library::Id::Gamma12);
	Library::Select(Library::Id::Delta1);
	Check("beside Ares", Library::Gamma_Series() == 12 && Library::Delta_Series() == 1);
	Check("in series", Library::Delta1::In_Series());
	Library::Clear();
	Library::Select(Library::Id::Delta1);
	Check("alone", Library::Gamma_Series() == 0 && Library::Delta_Series() == 1 && Library::Alpha_Series() == 0);
	Library::Clear();
	Check("cleared", Library::Delta_Series() == 0 && !Library::Delta1::In_Series());
}

void TestKeys()
{
	UnitTypeClass & harvester = *new UnitTypeClass("G1DHARV");   // kept
	UnitTypeClass & tank = *new UnitTypeClass("G1DTANK");        // kept
	BuildingTypeClass & dome = *new BuildingTypeClass("G1DDOME"); // kept
	BuildingTypeClass & plant = *new BuildingTypeClass("G1DPLANT"); // kept
	BuildingTypeClass & other = *new BuildingTypeClass("G1DOTHER"); // kept
	BuildingTypeClass & plain = *new BuildingTypeClass("G1DPLAIN"); // kept
	std::snprintf(dome.PowersUpBuilding, sizeof(dome.PowersUpBuilding), "%s", "G1DPLANT");
	std::snprintf(plain.PowersUpBuilding, sizeof(plain.PowersUpBuilding), "%s", "G1DPLANT");
	WarheadTypeClass & money = *new WarheadTypeClass("G1DMONEY"); // kept
	WarheadTypeClass & drain = *new WarheadTypeClass("G1DDRAIN"); // kept
	WeaponTypeClass & disk = *new WeaponTypeClass("G1DDISK");      // kept
	WeaponTypeClass & saucer = *new WeaponTypeClass("G1DSAUCER");  // kept
	AnimTypeClass & debris = *new AnimTypeClass("G1DDEBRIS");      // kept
	debris.Shadow = false;

	CCINIClass ini;
	ini.WriteString("G1DHARV", "LowSelectionPriority", "yes");
	ini.WriteString("G1DHARV", "HealthBar.Hide", "yes");
	ini.WriteString("G1DTANK", "Deployed.RememberTarget", "yes");
	ini.WriteString("G1DDOME", "PowersUp.Owner", "Ally, Enemy");
	ini.WriteString("G1DDOME", "PowersUp.Buildings", "G1DOTHER, g1dplant");
	ini.WriteString("G1DMONEY", "TransactMoney", "300");
	ini.WriteString("G1DDRAIN", "TransactMoney", "-500");
	ini.WriteString("G1DDISK", "DiskLaser.Radius", "76.4");

	auto read = [&]() {
		for (TechnoTypeClass * type : {static_cast<TechnoTypeClass *>(&harvester), static_cast<TechnoTypeClass *>(&tank),
				 static_cast<TechnoTypeClass *>(&dome), static_cast<TechnoTypeClass *>(&plain)}) {
			Library::Read_Techno_Type(type, &ini);
		}
		Library::Read_Warhead_Type(&money, &ini);
		Library::Read_Warhead_Type(&drain, &ini);
		Library::Read_Weapon_Type(&disk, &ini);
		Library::Read_Weapon_Type(&saucer, &ini);
	};

	HouseTypeClass & land = *new HouseTypeClass("G1DLAND"); // kept
	auto own = std::make_unique<HouseClass>();
	auto friendly = std::make_unique<HouseClass>();
	auto enemy = std::make_unique<HouseClass>();
	own->Type = friendly->Type = enemy->Type = &land;
	own->ArrayIndex = 0;
	friendly->ArrayIndex = 1;
	enemy->ArrayIndex = 2;
	own->Allies = 1u << 1;
	friendly->Allies = 1u;
	FakeUnit gatherer;
	gatherer.Type = &harvester;
	gatherer.Owner = own.get();
	FakeUnit gun;
	gun.Type = &tank;
	gun.Owner = own.get();

	// Ares alone: none of it.
	Library::Clear();
	Library::Select(Library::Id::Gamma12);
	read();
	Check("gamma12: health bar shown", !Library::Delta1::Health_Bar_Hidden(&gatherer));
	Check("gamma12: not skipped", !Library::Delta1::Skipped(&gatherer, true));
	Check("gamma12: debris shadow drawn", Library::Delta1::Debris_Shadow(&debris));
	CoordStruct const point{240, -96, 5};
	CoordStruct const same = Library::Delta1::Disk_Point(&disk, point);
	Check("gamma12: the ring kept", same.X == 240 && same.Y == -96 && same.Z == 5);
	Check("gamma12: own building only", Library::Delta1::Upgrade_Owner(&dome, own.get(), own.get())
		&& !Library::Delta1::Upgrade_Owner(&dome, own.get(), friendly.get()));
	Check("gamma12: PowersUpBuilding only", Library::Delta1::Upgrade_Fits(&dome, &plant)
		&& !Library::Delta1::Upgrade_Fits(&dome, &other));
	own->Balance = 1000;
	Library::Delta1::Detonated(&money, point, &gun);
	CheckIs("gamma12: no money", own->Balance, 1000);

	Library::Clear();
	Library::Select(Library::Id::Gamma12);
	Library::Select(Library::Id::Delta1);
	read();
	Check("health bar hidden", Library::Delta1::Health_Bar_Hidden(&gatherer) && !Library::Delta1::Health_Bar_Hidden(&gun));
	Check("low priority skipped beside a normal one", Library::Delta1::Skipped(&gatherer, true));
	Check("low priority kept alone", !Library::Delta1::Skipped(&gatherer, false));
	Check("normal never skipped", !Library::Delta1::Skipped(&gun, true));
	Check("remember target", Library::Delta1::Remember_Target(&tank) && !Library::Delta1::Remember_Target(&harvester));
	Check("debris shadow: Shadow=no", !Library::Delta1::Debris_Shadow(&debris));
	debris.Shadow = true;
	Check("debris shadow: Shadow=yes", Library::Delta1::Debris_Shadow(&debris));

	CoordStruct const twice = Library::Delta1::Disk_Point(&disk, point);
	Check("radius 76.4: about twice the ring", twice.X >= 479 && twice.X <= 481 && twice.Y >= -193 && twice.Y <= -191
		&& twice.Z == 5);
	CoordStruct const kept = Library::Delta1::Disk_Point(&saucer, point);
	Check("no key: the ring kept", kept.X == 240 && kept.Y == -96);

	Check("PowersUp.Owner: ally", Library::Delta1::Upgrade_Owner(&dome, own.get(), friendly.get()));
	Check("PowersUp.Owner: enemy", Library::Delta1::Upgrade_Owner(&dome, own.get(), enemy.get()));
	Check("PowersUp.Owner: not self", !Library::Delta1::Upgrade_Owner(&dome, own.get(), own.get()));
	Check("default: self only", Library::Delta1::Upgrade_Owner(&plain, own.get(), own.get())
		&& !Library::Delta1::Upgrade_Owner(&plain, own.get(), enemy.get()));
	Check("PowersUp.Buildings", Library::Delta1::Upgrade_Fits(&dome, &other) && Library::Delta1::Upgrade_Fits(&dome, &plant)
		&& !Library::Delta1::Upgrade_Fits(&dome, &plain));
	Check("PowersUpBuilding without the list", Library::Delta1::Upgrade_Fits(&plain, &plant)
		&& !Library::Delta1::Upgrade_Fits(&plain, &other));

	own->Balance = 1000;
	Library::Delta1::Detonated(&money, point, &gun);
	CheckIs("TransactMoney: given", own->Balance, 1300);
	Library::Delta1::Detonated(&drain, point, &gun);
	CheckIs("TransactMoney: taken", own->Balance, 800);
	own->Balance = 200;
	Library::Delta1::Detonated(&drain, point, &gun);
	CheckIs("TransactMoney: down to nothing", own->Balance, 0);
	gun.Owner = nullptr;
	own->Balance = 50;
	Library::Delta1::Detonated(&money, point, &gun);
	CheckIs("no house: nothing", own->Balance, 50);
	gun.Owner = own.get();

	// Another file without the keys leaves them.
	CCINIClass plainIni;
	Library::Read_Techno_Type(&harvester, &plainIni);
	Check("another file adds to the keys", Library::Delta1::Health_Bar_Hidden(&gatherer));
	Library::Clear();
	Check("cleared: keys gone", !Library::Delta1::Health_Bar_Hidden(&gatherer));
}

void TestMindControl()
{
	BuildingTypeClass & yard = *new BuildingTypeClass("G1DYARD"); // kept
	UnitTypeClass & mcv = *new UnitTypeClass("G1DMCV");          // kept
	HouseClass victimHouse;
	HouseClass controllerHouse;
	FakeInfantry master;
	master.Owner = &controllerHouse;
	FakeUnit vehicle;
	vehicle.Type = &mcv;
	vehicle.Owner = &controllerHouse;
	FakeBuilding & building = *new FakeBuilding; // kept
	building.Type = &yard;
	building.Owner = &controllerHouse;
	CaptureManagerClass manager(&master, 1, false);
	master.CaptureManager = &manager;
	ControlNode * const node = new ControlNode;
	node->Unit = &vehicle;
	node->OriginalOwner = &victimHouse;
	manager.ControlNodes.AddItem(node);
	vehicle.MindControlledBy = &master;
	vehicle.OriginallyOwnedByHouse = &victimHouse;

	Library::Clear();
	Library::Select(Library::Id::Gamma12);
	Library::Delta1::Deployed(&vehicle, &building);
	Check("gamma12: the vehicle keeps the node", node->Unit == &vehicle && building.MindControlledBy == nullptr);

	Library::Select(Library::Id::Delta1);
	Library::Delta1::Deployed(&vehicle, &building);
	Check("the building takes the node", node->Unit == &building);
	Check("the building is controlled", building.MindControlledBy == &master
		&& building.OriginallyOwnedByHouse == &victimHouse);
	Check("the vehicle let go", vehicle.MindControlledBy == nullptr);
	Check("its original house kept", manager.GetOriginalOwner(&building) == &victimHouse);

	// Not controlled: nothing changes.
	FakeUnit free;
	free.Type = &mcv;
	FakeBuilding & plain = *new FakeBuilding; // kept
	plain.Type = &yard;
	Library::Delta1::Deployed(&free, &plain);
	Check("not controlled: nothing", plain.MindControlledBy == nullptr);

	// Delta 4 (Phobos 0.4): the ring over the building as a capture puts
	// one; Delta 3's note for an uncloak goes with it.
	AnimTypeClass & ringType = *new AnimTypeClass; // kept
	std::strcpy(ringType.ID, "D4DRING");
	ringType.End = 10;
	ringType.LoopEnd = 8;
	ringType.Rate = 1;
	yard.Height = 3;
	FakeUnit driver;
	driver.Type = &mcv;
	driver.Owner = &controllerHouse;
	driver.MindControlledBy = &master;
	FakeBuilding & depot = *new FakeBuilding; // kept
	depot.Type = &yard;
	depot.Owner = &controllerHouse;
	ControlNode * const second = new ControlNode;
	second->Unit = &driver;
	second->OriginalOwner = &victimHouse;
	manager.ControlNodes.AddItem(second);
	AnimClass * const ring = new AnimClass(&ringType, CoordStruct{1000, 1000, 120}, 0, 1, 0x600u, 0, false);
	driver.MindControlRingAnim = ring;
	ring->SetOwnerObject(&driver);
	Library::Select(Library::Id::Delta4);
	Library::Delta3::Note_Ring(&driver, ring, 120, false);
	Library::Delta1::Deployed(&driver, &depot);
	Check("delta4: the ring is the building's", depot.MindControlRingAnim == ring && driver.MindControlRingAnim == nullptr
		&& ring->OwnerObject == &depot);
	Check("delta4: raised by Height levels, drawn nearer", ring->Location.Z == 3 * InitialValues::g_89e178
		&& ring->Location.X == 0 && ring->Location.Y == 0 && ring->ZAdjust == -1024);
	depot.MindControlRingAnim = nullptr; // as a cloak takes it off
	depot.MindControlledBy = &master;
	Library::Delta3::Restore_Ring(&depot);
	Check("delta3's note moved: made again over the building", depot.MindControlRingAnim != nullptr
		&& depot.MindControlRingAnim->Type == &ringType && depot.MindControlRingAnim->ZAdjust == -1024);

	master.CaptureManager = nullptr;
	building.MindControlledBy = nullptr;
	depot.MindControlledBy = nullptr;
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestFamily();
	TestKeys();
	TestMindControl();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
