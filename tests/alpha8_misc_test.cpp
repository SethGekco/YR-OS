// Library Alpha 8 (RockPatch 1.10): IsNormalPlane=, DescendProximity= and
// AscentSpeed=; a weapon's LaserSize= and IsBigLaser=; a warhead's
// IronCurtain=.

#include "w10a_world.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "laserdraw/laserdrawclass.h"
#include "library/alpha8.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <memory>

using namespace W10a;

namespace {

World * worldPointer = nullptr;

void TestPlanes()
{
	UnitTypeClass & plane = *new UnitTypeClass; // kept: types outlive the arrays
	std::strcpy(plane.ID, "A8PLANE");
	plane.FlightLevel = 600;
	UnitTypeClass & heli = *new UnitTypeClass;
	std::strcpy(heli.ID, "A8HELI");
	heli.FlightLevel = 600;
	CCINIClass ini;
	ini.WriteString("A8PLANE", "IsNormalPlane", "yes");
	ini.WriteString("A8PLANE", "DescendProximity", "700");
	ini.WriteString("A8PLANE", "AscentSpeed", "5");
	ini.WriteString("A8HELI", "DescendProximity", "700");
	ini.WriteString("A8HELI", "AscentSpeed", "5");

	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Library::Read_Techno_Type(&plane, &ini);
	Check("alpha7: no new plane", !Library::Alpha8::Is_Normal_Plane(&plane)
		&& Library::Alpha8::Plane_Climb(&plane, 100, 20) == 20
		&& Library::Alpha8::Plane_Flight_Level(&plane, 600, 350, true) == 600);

	Library::Clear();
	Library::Select(Library::Id::Alpha8);
	Library::Read_Techno_Type(&plane, &ini);
	Library::Read_Techno_Type(&heli, &ini);
	Check("a normal plane", Library::Alpha8::Is_Normal_Plane(&plane) && !Library::Alpha8::Is_Normal_Plane(&heli));
	Check("AscentSpeed=", Library::Alpha8::Plane_Climb(&plane, 100, 20) == 5
		&& Library::Alpha8::Plane_Climb(&plane, 3, 3) == 3);
	Check("without IsNormalPlane the keys do nothing", Library::Alpha8::Plane_Climb(&heli, 100, 20) == 20
		&& Library::Alpha8::Plane_Flight_Level(&heli, 600, 350, true) == 600);
	Check("DescendProximity=: half way, half the level",
		Library::Alpha8::Plane_Flight_Level(&plane, 600, 350, true) == 300);
	Check("at the spot: 1", Library::Alpha8::Plane_Flight_Level(&plane, 600, 0, true) == 1);
	Check("farther: the type's again", Library::Alpha8::Plane_Flight_Level(&plane, 300, 1000, true) == 600);
	Check("not coming down: the type's", Library::Alpha8::Plane_Flight_Level(&plane, 300, 350, false) == 600);
	Check("landed (0): left alone", Library::Alpha8::Plane_Flight_Level(&plane, 0, 350, true) == 0);
	Library::Clear();
}

void TestLasers()
{
	WeaponTypeClass & sized = *new WeaponTypeClass;
	std::strcpy(sized.ID, "A8LASER");
	sized.IsHouseColor = true;
	WeaponTypeClass & big = *new WeaponTypeClass;
	std::strcpy(big.ID, "A8BIG");
	big.IsHouseColor = true;
	big.IsBigLaser = true;
	WeaponTypeClass & plain = *new WeaponTypeClass;
	std::strcpy(plain.ID, "A8PLAIN");
	plain.IsBigLaser = true;
	CCINIClass ini;
	ini.WriteString("A8LASER", "LaserSize", "10");
	ini.WriteString("A8PLAIN", "LaserSize", "10");
	ColorStruct const black{0, 0, 0};
	auto const beam = [&]() {
		LaserDrawClass * const laser = new LaserDrawClass(CoordStruct{0, 0, 0}, CoordStruct{256, 0, 0}, 0, 1, black,
			black, black, 10, false, true, 1.0f, 0.0f);
		laser->Thickness = 2;
		return laser;
	};

	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Library::Read_Weapon_Type(&sized, &ini);
	LaserDrawClass * laser = beam();
	Library::Alpha8::Laser_Size(laser, &sized);
	Check("alpha7: gamemd's width", laser->Thickness == 2 && !laser->IsSupported);
	delete laser;

	Library::Clear();
	Library::Select(Library::Id::Alpha8);
	Library::Read_Weapon_Type(&sized, &ini);
	Library::Read_Weapon_Type(&plain, &ini);
	laser = beam();
	Library::Alpha8::Laser_Size(laser, &sized);
	Check("LaserSize=10", laser->Thickness == 10 && !laser->IsSupported);
	delete laser;
	laser = beam();
	Library::Alpha8::Laser_Size(laser, &big);
	Check("IsBigLaser: the supported prism's beam", laser->Thickness == 5 && laser->IsSupported);
	delete laser;
	laser = beam();
	Library::Alpha8::Laser_Size(laser, &plain);
	Check("without IsHouseColor nothing", laser->Thickness == 2 && !laser->IsSupported);
	delete laser;
	CCINIClass more;
	more.WriteString("A8BIG", "LaserSize", "7");
	Library::Read_Weapon_Type(&big, &more);
	laser = beam();
	Library::Alpha8::Laser_Size(laser, &big);
	Check("LaserSize= wins over IsBigLaser's width", laser->Thickness == 7 && laser->IsSupported);
	delete laser;
	Library::Clear();
}

void TestIronCurtain()
{
	worldPointer->Reset();
	WarheadTypeClass & warhead = *new WarheadTypeClass;
	std::strcpy(warhead.ID, "A8IRON");
	for (double & verse : warhead.Verses) {
		verse = 1.0;
	}
	warhead.Verses[0] = 0.5; // armor none
	CCINIClass ini;
	ini.WriteString("A8IRON", "IronCurtain", "yes");
	UnitTypeClass tank;
	tank.Strength = 400;
	HouseTypeClass country;
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	FakeUnit unit;
	unit.Type = &tank;
	unit.Owner = house.get();
	unit.Health = 400;
	unit.ArmorMultiplier = 1.0;
	unit.IsOnMap = true;
	unit.InLimbo = false;

	Library::Clear();
	Library::Select(Library::Id::Alpha8);
	Library::Read_Warhead_Type(&warhead, &ini);
	Check("read", Library::Alpha8::Iron_Curtain_Warhead(&warhead));
	int damage = 300;
	DamageState const state = unit.TechnoClass::ReceiveDamage(&damage, 0, &warhead, nullptr, false, false, house.get());
	Check("the Iron Curtain for the damage's frames, no damage", state == DamageState::Unaffected && damage == 0
		&& unit.Health == 400 && unit.IronCurtainTimer.TimeLeft == 150 && unit.IsIronCurtained());
	int again = 300;
	unit.TechnoClass::ReceiveDamage(&again, 0, &warhead, nullptr, false, false, house.get());
	Check("already curtained: not reached", again == 0 && unit.IronCurtainTimer.TimeLeft == 150);
	unit.IronCurtainTimer.TimeLeft = 0;
	unit.IsImmobilized = true;
	int held = 300;
	unit.TechnoClass::ReceiveDamage(&held, 0, &warhead, nullptr, false, false, house.get());
	Check("an immobilized foot: none, no damage", held == 0 && unit.IronCurtainTimer.TimeLeft == 0 && unit.Health == 400);
	unit.IsImmobilized = false;

	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Library::Read_Warhead_Type(&warhead, &ini);
	Check("alpha7: not read", !Library::Alpha8::Iron_Curtain_Warhead(&warhead));
	Library::Clear();
	unit.Owner = nullptr;
	unit.Type = nullptr;
}

} // namespace

int main()
{
	static World world;
	worldPointer = &world;
	TestPlanes();
	TestLasers();
	TestIronCurtain();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
