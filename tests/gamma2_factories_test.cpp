// Library Gamma 2 (Ares 0.2): factories (BuiltAt=, Factory.ExplicitOnly=)
// and cloning (Cloneable=, ClonedAt=, CloningFacility=).

#include "w10a_world.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <initializer_list>
#include <memory>
#include <vector>

using namespace W10a;

namespace {

// A vat that records what it lets out; it places the clone unless blocked.
struct Vat : FakeBuilding
{
	std::vector<TechnoClass *> Out;
	bool Blocked = false;
	int KickOutUnit(TechnoClass * techno, CellStruct) override
	{
		Out.push_back(techno);
		if (Blocked) {
			return 0;
		}
		techno->InLimbo = false;
		return 2;
	}
};

struct Soldier : InfantryTypeClass
{
	using InfantryTypeClass::InfantryTypeClass;
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		FakeInfantry * const made = new FakeInfantry; // kept: the test's clones
		made->Type = this;
		made->Owner = owner;
		return made;
	}
};

struct Vehicle : UnitTypeClass
{
	using UnitTypeClass::UnitTypeClass;
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		FakeUnit * const made = new FakeUnit;
		made->Type = this;
		made->Owner = owner;
		return made;
	}
};

void TestFactories()
{
	HouseTypeClass country;
	auto housePtr = std::make_unique<HouseClass>();
	HouseClass & house = *housePtr;
	house.Type = &country;
	house.IsHumanPlayer = true;

	BuildingTypeClass barracksType("G2FBARR");
	barracksType.Factory = AbstractType::InfantryType;
	barracksType.OwnerFlags = 0x3;
	BuildingTypeClass kennelType("G2FKENN");
	kennelType.Factory = AbstractType::InfantryType;
	kennelType.OwnerFlags = 0x3;
	BuildingTypeClass warType("G2FWEAP");
	warType.Factory = AbstractType::UnitType;
	warType.OwnerFlags = 0x3;
	BuildingTypeClass vatType("G2FVAT");
	vatType.Cloning = true;
	BuildingTypeClass tankVatType("G2FTVAT");
	BuildingTypeClass boatVatType("G2FBVAT");
	boatVatType.Naval = true;
	BuildingTypeClass cloneType("G2FCLONE");
	BuildingTypeClass factoryCloneType("G2FFCLON");
	factoryCloneType.Factory = AbstractType::AircraftType;

	Soldier gi("G2FGI");
	gi.OwnerFlags = 0x1;
	Soldier dog("G2FDOG");
	dog.OwnerFlags = 0x1;
	Soldier shy("G2FSHY");
	shy.OwnerFlags = 0x1;
	Vehicle tank("G2FTANK");
	tank.OwnerFlags = 0x1;

	CCINIClass ini;
	ini.WriteString("G2FKENN", "Factory.ExplicitOnly", "yes");
	ini.WriteString("G2FDOG", "BuiltAt", "G2FKENN");
	ini.WriteString("G2FDOG", "ClonedAt", "G2FCLONE, G2FFCLON");
	ini.WriteString("G2FSHY", "Cloneable", "no");
	ini.WriteString("G2FTVAT", "CloningFacility", "yes");
	ini.WriteString("G2FBVAT", "CloningFacility", "yes");

	auto barracks = std::make_unique<Vat>();
	auto kennel = std::make_unique<Vat>();
	auto war = std::make_unique<Vat>();
	auto vat = std::make_unique<Vat>();
	auto tankVat = std::make_unique<Vat>();
	auto boatVat = std::make_unique<Vat>();
	auto clone = std::make_unique<Vat>();
	auto factoryClone = std::make_unique<Vat>();
	barracks->Type = &barracksType;
	kennel->Type = &kennelType;
	war->Type = &warType;
	vat->Type = &vatType;
	tankVat->Type = &tankVatType;
	boatVat->Type = &boatVatType;
	clone->Type = &cloneType;
	factoryClone->Type = &factoryCloneType;
	for (Vat * building : {barracks.get(), kennel.get(), war.get(), vat.get(), tankVat.get(), boatVat.get(), clone.get(),
			 factoryClone.get()}) {
		building->InLimbo = false;
		building->HasPower = true;
		building->Owner = &house;
		house.Buildings.AddItem(building);
	}
	house.CloningVats.AddItem(vat.get());
	auto const read = [&ini](std::initializer_list<TechnoTypeClass *> types) {
		for (TechnoTypeClass * type : types) {
			Library::Read_Techno_Type(type, &ini);
		}
	};
	auto const all = {static_cast<TechnoTypeClass *>(&barracksType), static_cast<TechnoTypeClass *>(&kennelType),
		static_cast<TechnoTypeClass *>(&tankVatType), static_cast<TechnoTypeClass *>(&boatVatType),
		static_cast<TechnoTypeClass *>(&gi), static_cast<TechnoTypeClass *>(&dog), static_cast<TechnoTypeClass *>(&shy),
		static_cast<TechnoTypeClass *>(&tank)};

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	read(all);
	Check("gamma1: the last barracks for the soldier", gi.FindFactory(true, false, false, &house) == kennel.get());
	Check("gamma1: and for the dog", dog.FindFactory(true, false, false, &house) == kennel.get());
	Check("gamma1: gamemd clones", !Library::Gamma2::Clones());

	Library::Select(Library::Id::Gamma2);
	read(all);
	Check("the soldier not at the explicit-only kennel", gi.FindFactory(true, false, false, &house) == barracks.get());
	Check("the dog at its kennel", dog.FindFactory(true, false, false, &house) == kennel.get());
	kennel->InLimbo = true;
	Check("no kennel: no factory for the dog", dog.FindFactory(true, false, false, &house) == nullptr);
	kennel->InLimbo = false;
	Check("the tank at the war factory", tank.FindFactory(true, false, false, &house) == war.get());

	Check("gamma2 clones", Library::Gamma2::Clones());
	FakeInfantry soldier;
	soldier.Type = &gi;
	soldier.Owner = &house;
	soldier.UniqueID = 8101;
	Library::Gamma2::Cloned(barracks.get(), &soldier, 2);
	Check("a soldier: one clone, from the vat", vat->Out.size() == 1 && clone->Out.empty()
		&& vat->Out[0]->GetTechnoType() == &gi && !vat->Out[0]->InLimbo);
	Library::Gamma2::Cloned(barracks.get(), &soldier, 2);
	Check("the same soldier again: no more", vat->Out.size() == 1);
	FakeInfantry failed;
	failed.Type = &gi;
	failed.UniqueID = 8102;
	Library::Gamma2::Cloned(barracks.get(), &failed, 0);
	Check("not let out: no clone", vat->Out.size() == 1);
	Library::Gamma2::Cloned(vat.get(), &failed, 2);
	Check("let out by a vat: no clone", vat->Out.size() == 1);
	FakeInfantry timid;
	timid.Type = &shy;
	timid.UniqueID = 8103;
	Library::Gamma2::Cloned(barracks.get(), &timid, 2);
	Check("Cloneable=no: no clone", vat->Out.size() == 1);
	FakeInfantry puppy;
	puppy.Type = &dog;
	puppy.UniqueID = 8104;
	Library::Gamma2::Cloned(kennel.get(), &puppy, 2);
	Check("ClonedAt=: only there, not at a factory nor the vat", clone->Out.size() == 1 && factoryClone->Out.empty()
		&& vat->Out.size() == 1);
	FakeUnit vehicle;
	vehicle.Type = &tank;
	vehicle.UniqueID = 8105;
	Library::Gamma2::Cloned(war.get(), &vehicle, 2);
	Check("a tank: cloned at the vehicle facility, not the naval one", tankVat->Out.size() == 1 && boatVat->Out.empty()
		&& vat->Out.size() == 1);
	tankVat->Blocked = true;
	vehicle.UniqueID = 8106;
	Library::Gamma2::Cloned(war.get(), &vehicle, 2);
	Check("a blocked facility: the clone is lost", tankVat->Out.size() == 2
		&& static_cast<FakeUnit *>(tankVat->Out[1])->UnInits == 1);
	tankVat->Blocked = false;

	// Library Delta 6 (Phobos 0.5) Cloning.Powered= (yes): an offline vat
	// makes no copy; =no clones whatever the power.
	vat->HasPower = false;
	soldier.UniqueID = 8107;
	Library::Gamma2::Cloned(barracks.get(), &soldier, 2);
	Check("gamma2 alone: an offline vat clones", vat->Out.size() == 2);
	Library::Select(Library::Id::Delta6);
	read(all);
	soldier.UniqueID = 8108;
	Library::Gamma2::Cloned(barracks.get(), &soldier, 2);
	Check("delta6: an offline vat, none", vat->Out.size() == 2);
	vat->HasPower = true;
	soldier.UniqueID = 8109;
	Library::Gamma2::Cloned(barracks.get(), &soldier, 2);
	Check("delta6: online again, a clone", vat->Out.size() == 3);
	CCINIClass unpowered;
	unpowered.WriteString("G2FVAT", "Cloning.Powered", "no");
	Library::Read_Techno_Type(&vatType, &unpowered);
	vat->HasPower = false;
	soldier.UniqueID = 8110;
	Library::Gamma2::Cloned(barracks.get(), &soldier, 2);
	Check("delta6 Cloning.Powered=no: offline, a clone", vat->Out.size() == 4);
	vat->HasPower = true;

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Check("cleared: the last barracks again", gi.FindFactory(true, false, false, &house) == kennel.get());
	Library::Clear();
	house.Buildings.Clear();
	house.CloningVats.Clear();
}

} // namespace

int main()
{
	static World world;
	TestFactories();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
