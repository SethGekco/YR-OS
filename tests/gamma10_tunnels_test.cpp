// Library Gamma 10 (Ares 0.E, 1.0's text): tunnel networks. [TunnelTypes]
// and [BuildingType] Tunnel= read (Read_Tunnel_Types, Read_Tunnel_Keys),
// an entrance's answer for its network (Tunnel_Can_Enter: the network's
// count against Passengers=, Size against MaxSize= and the entrance's
// SizeLimit=), the occupants gathered at the entrance unloading
// (Tunnel_Gather), handed to another entrance when one goes
// (Entrance_Lost) and the pips (Cargo_Places, Tunnel_Pips). The hooks
// (the building's radio, the vehicles' and soldiers' entry, Mission_Unload,
// the sale, Destory, the pip row) are checked by the code review. With
// Delta 6 also chosen (Phobos 0.6) an entrance whose network holds anyone
// takes the Deploy key's order (Delta6::Building_Unloads).

#include "w10a_world.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/gamma10.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();
	static HouseTypeClass mineType;
	static HouseTypeClass theirType;
	HouseClass & mine = *new HouseClass;   // kept
	HouseClass & theirs = *new HouseClass; // kept
	mine.Type = &mineType;
	mine.ArrayIndex = 0;
	theirs.Type = &theirType;
	theirs.ArrayIndex = 1;

	BuildingTypeClass & entranceType = *new BuildingTypeClass("G10NENT");  // kept
	BuildingTypeClass & narrowType = *new BuildingTypeClass("G10NNARROW"); // kept
	BuildingTypeClass & plainType = *new BuildingTypeClass("G10NPLAIN");   // kept
	entranceType.SizeLimit = 10.0;
	narrowType.SizeLimit = 1.0;
	UnitTypeClass & tankType = *new UnitTypeClass("G10NTANK");     // kept
	UnitTypeClass & bigType = *new UnitTypeClass("G10NBIG");       // kept
	InfantryTypeClass & manType = *new InfantryTypeClass("G10NMAN"); // kept
	// (Size= is TechnoTypeClass's field; the kinds' Size() is the object's
	// byte count.)
	static_cast<TechnoTypeClass &>(tankType).Size = 2.0;
	static_cast<TechnoTypeClass &>(bigType).Size = 4.0;
	static_cast<TechnoTypeClass &>(manType).Size = 1.0;
	manType.Pip = 7;

	CCINIClass rules;
	rules.WriteString("TunnelTypes", "1", "G10NTUN");
	rules.WriteString("G10NTUN", "Passengers", "3");
	rules.WriteString("G10NTUN", "MaxSize", "3");
	rules.WriteString("G10NENT", "Tunnel", "G10NTUN");
	rules.WriteString("G10NNARROW", "Tunnel", "g10ntun");

	auto const building = [](BuildingTypeClass & type, HouseClass & owner) {
		FakeBuilding * const made = new FakeBuilding; // kept
		made->Type = &type;
		made->Owner = &owner;
		made->IsAlive = true;
		made->InLimbo = false;
		made->HasPower = true;
		BuildingClass::Array.AddItem(made);
		return made;
	};
	int const before = BuildingClass::Array.Count;
	FakeBuilding & a = *building(entranceType, mine);
	FakeBuilding & b = *building(entranceType, mine);
	FakeBuilding & narrow = *building(narrowType, mine);
	FakeBuilding & theirsEntrance = *building(entranceType, theirs);
	FakeBuilding & plain = *building(plainType, mine);
	auto const foot = [](auto * made, auto & type, HouseClass & owner) {
		made->Type = &type;
		made->Owner = &owner;
		made->InLimbo = true;
		return made;
	};
	FakeUnit & tank = *foot(new FakeUnit, tankType, mine);     // kept
	FakeUnit & tank2 = *foot(new FakeUnit, tankType, mine);    // kept
	FakeUnit & big = *foot(new FakeUnit, bigType, mine);       // kept
	FakeInfantry & man = *foot(new FakeInfantry, manType, mine); // kept
	FakeAircraft plane;
	plane.Owner = &mine;

	auto const read = [&]() {
		Library::Read_General(&rules);
		for (BuildingTypeClass * type : {&entranceType, &narrowType, &plainType}) {
			Library::Read_Techno_Type(type, &rules);
		}
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	read();
	Check("gamma9: no tunnel", !Library::Gamma10::Is_Tunnel(&a));

	Library::Clear();
	Library::Select(Library::Id::Gamma10);
	read();
	Check("gamma10: the entrances are tunnels", Library::Gamma10::Is_Tunnel(&a) && Library::Gamma10::Is_Tunnel(&narrow)
		&& !Library::Gamma10::Is_Tunnel(&plain));
	Check("gamma10: a vehicle in", Library::Gamma10::Tunnel_Can_Enter(&a, &tank));
	Check("gamma10: a soldier in", Library::Gamma10::Tunnel_Can_Enter(&a, &man));
	Check("gamma10: no aircraft", !Library::Gamma10::Tunnel_Can_Enter(&a, &plane));
	Check("gamma10: Size past MaxSize out", !Library::Gamma10::Tunnel_Can_Enter(&a, &big));
	Check("gamma10: Size past the entrance's SizeLimit out", !Library::Gamma10::Tunnel_Can_Enter(&narrow, &tank)
		&& Library::Gamma10::Tunnel_Can_Enter(&narrow, &man));
	a.HasPower = false;
	Check("gamma10: unpowered, out", !Library::Gamma10::Tunnel_Can_Enter(&a, &tank));
	a.HasPower = true;

	// The network's places.
	a.Passengers.AddPassenger(&tank);
	b.Passengers.AddPassenger(&man);
	Check("gamma10: the network counted", Library::Gamma10::Tunnel_Count(&narrow) == 2
		&& Library::Gamma10::Tunnel_Count(&theirsEntrance) == 0);
	b.Passengers.AddPassenger(&tank2);
	Check("gamma10: full at 3", !Library::Gamma10::Tunnel_Can_Enter(&a, &man)
		&& Library::Gamma10::Tunnel_Can_Enter(&theirsEntrance, &man));

	// Unloading at a: everything gathered there, b's in its order first.
	Library::Gamma10::Tunnel_Gather(&a);
	Check("gamma10: gathered", a.Passengers.NumPassengers == 3 && b.Passengers.NumPassengers == 0
		&& a.Passengers.FirstPassenger == &tank2 && tank2.NextObject == &man && man.NextObject == &tank);

	// The pips.
	Check("gamma10: the tunnel's places", Library::Gamma10::Cargo_Places(&b, 0) == 3
		&& Library::Gamma10::Cargo_Places(&plain, 5) == 5);
	int row[4] = {9, 9, 9, 9};
	Check("gamma10: b shows the network", Library::Gamma10::Tunnel_Pips(&b, row, 4)
		&& row[0] == 4 && row[1] == 7 && row[2] == 4 && row[3] == 0);
	Check("gamma10: no pips of a plain building", !Library::Gamma10::Tunnel_Pips(&plain, row, 4));

	// An entrance lost: to another; the last keeps them (to die with it).
	Check("gamma10: a's to another entrance", Library::Gamma10::Entrance_Lost(&a) && a.Passengers.NumPassengers == 0
		&& b.Passengers.NumPassengers == 3 && b.Passengers.FirstPassenger == &tank2);
	b.IsAlive = false;
	narrow.IsAlive = false;
	Library::Gamma10::Tunnel_Gather(&a);
	Check("gamma10: a fallen entrance is no part", a.Passengers.NumPassengers == 0);
	b.IsAlive = true;
	a.IsAlive = false;
	Check("gamma10: the last keeps them", !Library::Gamma10::Entrance_Lost(&b) && b.Passengers.NumPassengers == 3);

	// LIBRARY Delta6 (Phobos 0.6): with Delta 6 too, an entrance whose
	// network holds anyone takes the Deploy key's order.
	Check("gamma10: the Deploy key, without Delta 6: no", !b.TechnoClass::CanDeploySlashUnload());
	Library::Select(Library::Id::Delta6);
	Check("gamma10 delta6: an entrance with occupants unloads", b.TechnoClass::CanDeploySlashUnload()
		&& Library::Delta6::Building_Unloads(&b));
	Check("gamma10 delta6: not an empty network's or a plain building's",
		!Library::Delta6::Building_Unloads(&theirsEntrance) && !Library::Delta6::Building_Unloads(&plain));

	Library::Clear();
	Check("cleared", !Library::Gamma10::Is_Tunnel(&b) && Library::Gamma10::Cargo_Places(&b, 0) == 0);
	while (b.Passengers.RemoveFirstPassenger() != nullptr) {
	}
	BuildingClass::Array.Count = before;
	for (FakeBuilding * made : {&a, &b, &narrow, &theirsEntrance, &plain}) {
		made->Type = nullptr;
		made->Owner = nullptr;
	}
	plane.Owner = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
