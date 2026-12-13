// Library Gamma 1 (Ares 0.1), part j2: SpyPlane.Type= and SpyPlane.Mission=,
// and the new superweapon types SonarPulse, GenericWarhead and
// UnitDelivery.

#include "w12n_common.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "map/cellspread.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <vector>

using namespace W12n;

namespace {

SuperWeaponTypeClass & Super(char const * id, int kind)
{
	SuperWeaponTypeClass & type = *new SuperWeaponTypeClass(id); // kept, as the other tests' types
	type.Type = kind;
	return type;
}

void TestSpyPlane()
{
	AircraftTypeClass * const spy = new AircraftTypeClass("G1SPYPLANE"); // kept
	SuperWeaponTypeClass & own = Super("G1SPYSW", 8);
	SuperWeaponTypeClass & guard = Super("G1GUARDSW", 8);
	SuperWeaponTypeClass & odd = Super("G1ODDSW", 8);
	SuperWeaponTypeClass & plain = Super("G1PLAINSPYSW", 8);
	CCINIClass ini;
	ini.WriteString("G1SPYSW", "SpyPlane.Type", "g1spyplane");
	ini.WriteString("G1SPYSW", "SpyPlane.Mission", "Area_Guard");
	ini.WriteString("G1GUARDSW", "SpyPlane.Mission", "guard");
	ini.WriteString("G1ODDSW", "SpyPlane.Type", "G1NOSUCHPLANE");
	ini.WriteString("G1ODDSW", "SpyPlane.Mission", "Nonsense");

	Library::Clear();
	Library::Read_Super_Weapon_Type(&own, &ini);
	int const spyp = AircraftTypeClass::FindIndex("SPYP");
	Check("not chosen: SPYP, its approach", Library::Gamma1::Spy_Plane_Type(&own) == spyp
		&& Library::Gamma1::Spy_Plane_Mission(&own) == Mission::SpyplaneApproach);
	Library::Select(Library::Id::Gamma1);
	for (SuperWeaponTypeClass * type : {&own, &guard, &odd, &plain}) {
		Library::Read_Super_Weapon_Type(type, &ini);
	}
	Check("SpyPlane.Type", Library::Gamma1::Spy_Plane_Type(&own) == spy->ArrayIndex
		|| Library::Gamma1::Spy_Plane_Type(&own) == AircraftTypeClass::FindIndex("G1SPYPLANE"));
	Check("SpyPlane.Mission, underscores for spaces", Library::Gamma1::Spy_Plane_Mission(&own) == Mission::Area_Guard);
	Check("SpyPlane.Mission, case blind", Library::Gamma1::Spy_Plane_Mission(&guard) == Mission::Guard);
	Check("unknown plane: none; unknown mission: the approach",
		Library::Gamma1::Spy_Plane_Type(&odd) == -1 && Library::Gamma1::Spy_Plane_Mission(&odd) == Mission::SpyplaneApproach);
	Check("defaults: SPYP, its approach", Library::Gamma1::Spy_Plane_Type(&plain) == spyp
		&& Library::Gamma1::Spy_Plane_Mission(&plain) == Mission::SpyplaneApproach);
	Check("old kinds are not new", !Library::Gamma1::Is_New_Type(&own) && own.Type == 8);
	Library::Clear();
}

void TestKinds(World & world)
{
	SuperWeaponTypeClass & sonar = Super("G1SONARSW", 3);
	SuperWeaponTypeClass & blast = Super("G1BLASTSW", 3);
	SuperWeaponTypeClass & deliver = Super("G1DELIVERSW", 3);
	CCINIClass ini;
	ini.WriteString("G1SONARSW", "Type", "SonarPulse");
	ini.WriteString("G1BLASTSW", "Type", "genericwarhead");
	ini.WriteString("G1BLASTSW", "GenericWarhead.Warhead", "G1SWHEAD");
	ini.WriteString("G1BLASTSW", "GenericWarhead.Damage", "250");
	ini.WriteString("G1DELIVERSW", "Type", "UnitDelivery");

	Library::Clear();
	Library::Read_Super_Weapon_Type(&sonar, &ini);
	Check("not chosen: the kind kept", sonar.Type == 3 && !Library::Gamma1::Is_New_Type(&sonar));
	Library::Select(Library::Id::Gamma1);
	for (SuperWeaponTypeClass * type : {&sonar, &blast, &deliver}) {
		Library::Read_Super_Weapon_Type(type, &ini);
	}
	Check("new types: none of gamemd's kinds", sonar.Type == -1 && blast.Type == -1 && deliver.Type == -1
		&& Library::Gamma1::Is_New_Type(&sonar) && Library::Gamma1::Is_New_Type(&blast)
		&& Library::Gamma1::Is_New_Type(&deliver));
	Check("GenericWarhead.Warhead made", WarheadTypeClass::Find("G1SWHEAD") != nullptr);

	// Only into water.
	CellClass & water = world.At(3, 3);
	LandType const land = water.Land;
	water.Land = LandType::Water;
	Check("sonar: water only", !Library::Gamma1::Cannot_Aim(&sonar, CellStruct{3, 3})
		&& Library::Gamma1::Cannot_Aim(&sonar, CellStruct{4, 4}) && !Library::Gamma1::Cannot_Aim(&blast, CellStruct{4, 4}));
	water.Land = land;
	Library::Clear();
	Check("not chosen: aimed anywhere", !Library::Gamma1::Cannot_Aim(&sonar, CellStruct{4, 4}));
}

void TestSonar(World & world)
{
	SuperWeaponTypeClass & sonar = Super("G1PULSESW", 3);
	CCINIClass ini;
	ini.WriteString("G1PULSESW", "Type", "SonarPulse");
	ini.WriteString("G1PULSESW", "SonarPulse.Range", "3");
	ini.WriteString("G1PULSESW", "SonarPulse.Delay", "50");
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Read_Super_Weapon_Type(&sonar, &ini);

	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < 8; ++x) {
			world.At(x, y).Land = LandType::Water;
		}
	}
	FakeTechno sub(AbstractType::Unit);       // cloaked by its type, on water, near
	FakeTechno ranked(AbstractType::Unit);    // cloaked by its rank, on water, near
	FakeTechno far(AbstractType::Unit);       // on water, out of range
	FakeTechno ashore(AbstractType::Unit);    // near, ashore
	FakeTechno plain(AbstractType::Unit);     // not cloaked, on water, near
	Place(sub, Centre(5, 5));
	Place(ranked, Centre(4, 6));
	Place(far, Centre(1, 12));
	Place(ashore, Centre(8, 5));
	Place(plain, Centre(6, 6));
	sub.Cloakable = true;
	sub.CloakState = 2;
	ranked.CloakState = 2;
	far.Cloakable = true;
	far.CloakState = 2;
	ashore.Cloakable = true;
	ashore.CloakState = 1;
	plain.Cloakable = true;

	Unsorted::CurrentFrame = 100;
	Check("held? not before", !Library::Gamma1::Sonar_Holds(&sub));
	sub.CloakState = 0;
	bool const readyBefore = sub.TechnoClass::IsReadyToCloak();
	sub.CloakState = 2;
	SuperClass super{};
	super.Type = &sonar;
	HouseClass & house = *new HouseClass; // kept
	super.Owner = &house;
	Library::Gamma1::Launch_New_Type(&super, CellStruct{5, 4});
	Check("cloaked on water in range: uncloaked", sub.Uncloaks == 1 && ranked.Uncloaks == 1);
	Check("out of range, ashore, not cloaked: left", far.Uncloaks == 0 && ashore.Uncloaks == 0 && plain.Uncloaks == 0);
	Check("held by its type for the delay", Library::Gamma1::Sonar_Holds(&sub) && Library::Gamma1::Sonar_Holds(&plain));
	Check("cloaked by its rank: a moment only", !Library::Gamma1::Sonar_Holds(&ranked));
	sub.CloakState = 0;
	Check("held: not ready to cloak", readyBefore && !sub.TechnoClass::IsReadyToCloak());
	Unsorted::CurrentFrame = 149;
	Check("held to the last frame", Library::Gamma1::Sonar_Holds(&sub));
	Unsorted::CurrentFrame = 150;
	Library::Gamma1::Super_Types_Update(&house);
	Check("then free", !Library::Gamma1::Sonar_Holds(&sub) && sub.TechnoClass::IsReadyToCloak());
	Unsorted::CurrentFrame = 100;
	Library::Gamma1::Launch_New_Type(&super, CellStruct{12, 4});
	Check("fired ashore: nothing", sub.Uncloaks == 1 && ashore.Uncloaks == 0);
	Library::Clear();
	super.Type = nullptr;
	super.Owner = nullptr;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < 8; ++x) {
			world.At(x, y).Land = LandType::Clear;
		}
	}
}

// A delivered unit: refuses the cells in Refused, counts what it was made
// and deleted.
int Made = 0;
int Deleted = 0;
std::vector<CellStruct> Refused;
std::vector<FakeTechno *> Delivered;

class Delivered_Unit : public FakeTechno
{
public:
	Delivered_Unit() : FakeTechno(AbstractType::Unit) { ++Made; }
	~Delivered_Unit() override { ++Deleted; }
	bool Unlimbo(CoordStruct const & coords, DirType facing) override
	{
		FakeTechno::Unlimbo(coords, facing);
		for (CellStruct const & cell : Refused) {
			if (coords.X / 256 == cell.X && coords.Y / 256 == cell.Y) {
				return false;
			}
		}
		return !RefuseAll;
	}
	bool RefuseAll = false;
};

class Delivered_Type : public UnitTypeClass
{
public:
	using UnitTypeClass::UnitTypeClass;
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		Delivered_Unit * const unit = new Delivered_Unit;
		unit->Owner = owner;
		unit->RefuseAll = RefuseAll;
		Delivered.push_back(unit);
		return unit;
	}
	bool RefuseAll = false;
};

void TestDelivery()
{
	Delivered_Type & tank = *new Delivered_Type("G1DELTANK"); // kept
	Delivered_Type & stuck = *new Delivered_Type("G1DELSTUCK");
	tank.SpeedType = 2;
	stuck.SpeedType = 2;
	stuck.RefuseAll = true;
	SuperWeaponTypeClass & drop = Super("G1DROPSW", 3);
	CCINIClass ini;
	ini.WriteString("G1DROPSW", "Type", "UnitDelivery");
	ini.WriteString("G1DROPSW", "SW.Deliver", "G1DELTANK, G1DELSTUCK,G1NOSUCHTYPE, G1DELTANK, G1DROPSW");
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Read_Super_Weapon_Type(&drop, &ini);

	HouseClass & house = *new HouseClass; // kept
	HouseClass & other = *new HouseClass; // kept
	SuperClass super{};
	super.Type = &drop;
	super.Owner = &house;
	Refused = {CellStruct{5, 5}};
	Unsorted::CurrentFrame = 100;
	Library::Gamma1::Launch_New_Type(&super, CellStruct{5, 5});
	Unsorted::CurrentFrame = 119;
	Library::Gamma1::Super_Types_Update(&house);
	Check("not before the 20th frame", Made == 0);
	Unsorted::CurrentFrame = 120;
	Library::Gamma1::Super_Types_Update(&other);
	Check("another house's update: nothing", Made == 0);
	Library::Gamma1::Super_Types_Update(&house);
	Check("the techno types of the list, each made", Made == 3 && Delivered.size() == 3);
	if (Delivered.size() == 3) {
		CellStruct const next{static_cast<short>(5 + Unsorted::CellSpreadTable[1].X),
			static_cast<short>(5 + Unsorted::CellSpreadTable[1].Y)};
		FakeTechno const & first = *Delivered[0];
		FakeTechno const & last = *Delivered[2];
		Check("an occupied cell: the next one", first.Unlimbos == 2 && first.LastUnlimboCoords.X == next.X * 256 + 128
			&& first.LastUnlimboCoords.Y == next.Y * 256 + 128 && first.Owner == &house);
		Check("each item from the target again", last.Unlimbos == 2 && last.LastUnlimboCoords.X == next.X * 256 + 128);
		Check("never placed: given up within 100 cells, deleted", Deleted == 1);
	}
	Made = 0;
	Unsorted::CurrentFrame = 200;
	Library::Gamma1::Super_Types_Update(&house);
	Check("delivered once", Made == 0);
	Library::Gamma1::Launch_New_Type(&super, CellStruct{5, 5});
	Library::Clear();
	Unsorted::CurrentFrame = 220;
	Library::Gamma1::Super_Types_Update(&house);
	Check("cleared: nothing delivered", Made == 0);
	Refused.clear();
	super.Type = nullptr;
	super.Owner = nullptr;
}

} // namespace

int main()
{
	static World world;
	TestSpyPlane();
	TestKinds(world);
	TestSonar(world);
	TestDelivery();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
