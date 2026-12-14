// Library Gamma 7 (Ares 0.9): [BuildingType] SuperWeapons=,
// [SuperWeapon] SW.RequiredHouses=, SW.ForbiddenHouses=, SW.AuxBuildings=,
// SW.NegBuildings=, SW.Inhibitors=, SW.AnyInhibitor= and [TechnoType]
// InhibitorRange=, as the library reads and answers them. The hooks
// (HouseClass::AISupers and UpdateSuperWeaponsUnavailable,
// BuildingClass::Place and its animations, Gamma 6's range check) are
// checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "super/superweapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

CellStruct Under(TechnoClass const & techno)
{
	CoordStruct where;
	techno.GetCoords(&where);
	return CellStruct{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
}

CellStruct Off(CellStruct const & cell, int dx, int dy)
{
	return CellStruct{static_cast<short>(cell.X + dx), static_cast<short>(cell.Y + dy)};
}

void TestSupers()
{
	SuperWeaponTypeClass & listed = *new SuperWeaponTypeClass("G7SLIST");   // kept
	SuperWeaponTypeClass & limited = *new SuperWeaponTypeClass("G7SLIMIT"); // kept
	SuperWeaponTypeClass & helped = *new SuperWeaponTypeClass("G7SAUXSW");  // kept
	SuperWeaponTypeClass & blocked = *new SuperWeaponTypeClass("G7SNEGSW"); // kept
	SuperWeaponTypeClass & jammed = *new SuperWeaponTypeClass("G7SJAMSW");  // kept
	SuperWeaponTypeClass & anyone = *new SuperWeaponTypeClass("G7SANYSW");  // kept
	BuildingTypeClass & hut = *new BuildingTypeClass("G7SHUT");             // kept
	BuildingTypeClass & plain = *new BuildingTypeClass("G7SPLAIN");         // kept
	BuildingTypeClass & aux = *new BuildingTypeClass("G7SAUX");             // kept
	BuildingTypeClass & neg = *new BuildingTypeClass("G7SNEG");             // kept
	UnitTypeClass & jammer = *new UnitTypeClass("G7SJAMMER");               // kept
	UnitTypeClass & tank = *new UnitTypeClass("G7STANK");                   // kept
	jammer.Sight = 3;
	tank.Sight = 2;
	HouseClass & mine = *new HouseClass; // kept
	HouseClass & foe = *new HouseClass;  // kept
	mine.ArrayIndex = 0;
	foe.ArrayIndex = 1;
	mine.Type = new HouseTypeClass("G7SGOOD");
	foe.Type = new HouseTypeClass("G7SBAD");

	FakeBuilding ours;
	ours.Type = &hut;
	ours.Owner = &mine;
	ours.IsAlive = true;
	ours.InLimbo = false;
	Place(ours, Centre(10, 10));
	FakeUnit spoiler;
	spoiler.Type = &jammer;
	spoiler.Owner = &foe;
	FakeUnit friendly;
	friendly.Type = &jammer;
	friendly.Owner = &mine;
	FakeUnit other;
	other.Type = &tank;
	other.Owner = &foe;
	for (FakeUnit * unit : {&spoiler, &friendly, &other}) {
		unit->IsAlive = true;
		unit->InLimbo = false;
	}
	Place(spoiler, Centre(60, 20));
	Place(friendly, Centre(90, 20));
	Place(other, Centre(120, 20));
	BuildingClass * buildings[1] = {&ours};
	LentArray<BuildingClass *> lentBuildings(BuildingClass::Array, buildings, 1);
	TechnoClass * technos[4] = {&ours, &spoiler, &friendly, &other};
	LentArray<TechnoClass *> lentTechnos(TechnoClass::Array, technos, 4);
	mine.Buildings.AddItem(&ours);

	CCINIClass ini;
	ini.WriteString("G7SHUT", "SuperWeapons", "G7SLIMIT, G7SLIST");
	ini.WriteString("G7SLIMIT", "SW.RequiredHouses", "G7SGOOD,G7SOTHER");
	ini.WriteString("G7SLIMIT", "SW.ForbiddenHouses", "G7SOTHER");
	ini.WriteString("G7SAUXSW", "SW.AuxBuildings", "G7SNONE,G7SAUX");
	ini.WriteString("G7SNEGSW", "SW.NegBuildings", "G7SNEG");
	ini.WriteString("G7SJAMSW", "SW.Inhibitors", "G7SJAMMER");
	ini.WriteString("G7SANYSW", "SW.AnyInhibitor", "yes");
	auto const read = [&]() {
		for (SuperWeaponTypeClass * type : {&listed, &limited, &helped, &blocked, &jammed, &anyone}) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
		for (TechnoTypeClass * type : {static_cast<TechnoTypeClass *>(&hut), static_cast<TechnoTypeClass *>(&plain),
				 static_cast<TechnoTypeClass *>(&jammer), static_cast<TechnoTypeClass *>(&tank)}) {
			Library::Read_Techno_Type(type, &ini);
		}
	};
	CellStruct const jamAt = Under(spoiler);

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	Check("gamma6: no list", !Library::Gamma7::Listed_Super(&hut, listed.ArrayIndex));
	Check("gamma6: every house", Library::Gamma7::Super_Allowed(&foe, limited.ArrayIndex));
	bool powered = true;
	Check("gamma6: gamemd's answer kept", !Library::Gamma7::Super_Given(&mine, listed.ArrayIndex, false, &powered)
		&& powered);
	Check("gamma6: no inhibitors", !Library::Gamma7::Inhibited(&jammed, &mine, jamAt));
	CheckIs("gamma6: the building's own", Library::Gamma7::Detected_Super(&ours, -1), -1);

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	read();
	Check("gamma7: SuperWeapons= lists", Library::Gamma7::Listed_Super(&hut, listed.ArrayIndex)
		&& Library::Gamma7::Listed_Super(&hut, limited.ArrayIndex) && !Library::Gamma7::Listed_Super(&hut, helped.ArrayIndex)
		&& !Library::Gamma7::Listed_Super(&plain, listed.ArrayIndex));
	Check("gamma7: a required house", Library::Gamma7::Super_Allowed(&mine, limited.ArrayIndex));
	Check("gamma7: another house", !Library::Gamma7::Super_Allowed(&foe, limited.ArrayIndex));
	foe.Type = new HouseTypeClass("G7SOTHER");
	Check("gamma7: a forbidden house", !Library::Gamma7::Super_Allowed(&foe, limited.ArrayIndex));
	Check("gamma7: no auxiliary building", !Library::Gamma7::Super_Allowed(&mine, helped.ArrayIndex));
	mine.ActiveBuildingTypes.Increment(aux.ArrayIndex);
	Check("gamma7: one of them", Library::Gamma7::Super_Allowed(&mine, helped.ArrayIndex));
	Check("gamma7: no negative building", Library::Gamma7::Super_Allowed(&mine, blocked.ArrayIndex));
	mine.ActiveBuildingTypes.Increment(neg.ArrayIndex);
	Check("gamma7: a negative building", !Library::Gamma7::Super_Allowed(&mine, blocked.ArrayIndex));
	mine.ActiveBuildingTypes.Decrement(neg.ArrayIndex);
	mine.ActiveBuildingTypes.Decrement(aux.ArrayIndex);

	ours.HasPower = false;
	Check("gamma7: given by the list, unpowered",
		Library::Gamma7::Super_Given(&mine, listed.ArrayIndex, false, &powered) && !powered);
	ours.HasPower = true;
	Check("gamma7: powered", Library::Gamma7::Super_Given(&mine, listed.ArrayIndex, false, &powered) && powered);
	Check("gamma7: not listed", !Library::Gamma7::Super_Given(&mine, helped.ArrayIndex, true, nullptr));
	CheckIs("gamma7: the first the owner may have announced", Library::Gamma7::Detected_Super(&ours, -1),
		limited.ArrayIndex);
	CheckIs("gamma7: and animated", Library::Gamma7::Anim_Super(&ours), limited.ArrayIndex);
	ours.Owner = &foe;
	CheckIs("gamma7: another owner, the next", Library::Gamma7::Detected_Super(&ours, -1), listed.ArrayIndex);
	ours.Owner = &mine;

	Check("gamma7: an enemy inhibitor in its Sight", Library::Gamma7::Inhibited(&jammed, &mine, Off(jamAt, 3, 0))
		&& !Library::Gamma7::Inhibited(&jammed, &mine, Off(jamAt, 4, 0)));
	Check("gamma7: an own one does not", !Library::Gamma7::Inhibited(&jammed, &mine, Under(friendly)));
	Check("gamma7: not listed", !Library::Gamma7::Inhibited(&jammed, &mine, Under(other)));
	Check("gamma7: SW.AnyInhibitor=", Library::Gamma7::Inhibited(&anyone, &mine, Off(Under(other), 2, 0))
		&& !Library::Gamma7::Inhibited(&anyone, &mine, Off(Under(other), 3, 0)));
	Check("gamma7: through the range check", Library::Gamma6::Out_Of_Range(&jammed, &mine, jamAt));
	ini.WriteString("G7SJAMMER", "InhibitorRange", "6");
	Library::Read_Techno_Type(&jammer, &ini);
	Check("gamma7: InhibitorRange=", Library::Gamma7::Inhibited(&jammed, &mine, Off(jamAt, 6, 0))
		&& !Library::Gamma7::Inhibited(&jammed, &mine, Off(jamAt, 7, 0)));

	mine.Buildings.RemoveItem(mine.Buildings.FindItemIndex(&ours));
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestSupers();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
