// BuildingClass power switches and small functions (wave 11a, BuildingClass
// work).
// VERIFIES 0x452410 (BuildingClass::EnableStuff)
// VERIFIES 0x452480 (BuildingClass::DisableStuff)
// VERIFIES 0x452260 (BuildingClass::GoOnline)
// VERIFIES 0x452360 (BuildingClass::GoOffline)
// VERIFIES 0x448070 (BuildingClass::MakePrimaryFactory (?))
// VERIFIES 0x459F40 (BuildingClass::Cast (?))
// VERIFIES 0x459C00 (BuildingClass::CanBeSelectedNow, slot 79)
// VERIFIES 0x4589C0 (BuildingClass::GetStorageStage (?))
// VERIFIES 0x4587D0 (BuildingClass::CreateAndKickOut (?))
// VERIFIES 0x452170 (BuildingClass::SetAnimsTranslucency (?))
// VERIFIES 0x44B760 (BuildingClass::Mission_Capture, slot 133)
// VERIFIES 0x44B770 (BuildingClass::Mission_Harvest, slot 137)
//
// Expected values by hand from the pseudocode and the disassembly. The
// light source's switches (0x554A60, 0x554A80) and the house's
// construction-yard hook (0x50DB00) are pending seams; handlers record
// what they are told.
#include "w11y_common.h"

#include "anim/animclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "lighting/lightsourceclass.h"
#include "pending/seams_building.h"
#include "unittype/unittypeclass.h"

using namespace W11y;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

BuildingTypeClass & FreshType()
{
	static BuildingTypeClass types[10];
	static int used = 0;
	return types[used++];
}

HouseClass & TheHouse()
{
	static HouseClass house;
	return house;
}

// A building that counts what its gap generator and its exit are asked.
class Counting : public FakeBuilding
{
public:
	void DestroyGap() override { ++GapsDestroyed; }
	int KickOutUnit(TechnoClass * techno, CellStruct cell) override
	{
		++KickOuts;
		LastKickedOut = techno;
		LastKickOutCell = cell;
		return KickOutAnswer;
	}
	int VisualCharacter(short, HouseClass *) const override { return Visual; }
	int GapsDestroyed = 0;
	int KickOuts = 0;
	TechnoClass * LastKickedOut = nullptr;
	CellStruct LastKickOutCell{9, 9};
	int KickOutAnswer = 0;
	int Visual = 0;
};

void Test_EnableDisable()
{
	BuildingTypeClass & type = FreshType();
	Counting building;
	building.Type = &type;
	building.Owner = &TheHouse();
	LightSourceClass * const light = reinterpret_cast<LightSourceClass *>(0x4000); // only handed on
	LightSourceClass * activated = nullptr;
	unsigned activatedWith = 99;
	int activations = 0;
	LightSourceClass * deactivated = nullptr;
	int deactivations = 0;
	Pending::Handler on(0x554A60, [&](LightSourceClass * self, unsigned unknown) {
		++activations;
		activated = self;
		activatedWith = unknown;
	});
	Pending::Handler off(0x554A80, [&](LightSourceClass * self, unsigned) {
		++deactivations;
		deactivated = self;
	});
	FakeAnim poweredAnim;
	FakeAnim plainAnim;
	building.Anims[2] = &poweredAnim;
	building.Anims[5] = &plainAnim;
	type.BuildingAnim[2].Powered = true;
	poweredAnim.PowerOff = true;
	plainAnim.PowerOff = true;

	// EnableStuff without a light: the flag and the Powered animations.
	building.EnableStuff();
	Check("enable: the flag, the Powered animation runs", building.StuffEnabled && !poweredAnim.PowerOff
		&& plainAnim.PowerOff && activations == 0);
	building.LightSource = light;
	building.EnableStuff();
	Check("enable: the light source is switched on", activations == 1 && activated == light && activatedWith == 0);

	// DisableStuff: the reverse.
	plainAnim.PowerOff = false;
	building.DisableStuff();
	Check("disable: the flag, the Powered animation stops", !building.StuffEnabled && poweredAnim.PowerOff
		&& !plainAnim.PowerOff);
	Check("disable: the light source is switched off", deactivations == 1 && deactivated == light);
	Check("disable: no cloak or gap business for a plain type", building.HasCloakingData == 0 && building.CloakRadius == 0
		&& building.GapsDestroyed == 0);
	// A cloak generator notes the radius to take back, once.
	type.CloakGenerator = true;
	type.CloakRadiusInCells = 7;
	building.NeedsRedraw = false;
	building.DisableStuff();
	Check("disable: a cloak generator notes its radius", building.HasCloakingData == -1 && building.CloakRadius == 7
		&& building.NeedsRedraw);
	type.CloakRadiusInCells = 9;
	building.DisableStuff();
	Check("disable: a radius on record stays", building.CloakRadius == 7);
	type.CloakGenerator = false;
	// A gap generator at work closes its gap.
	type.GapGenerator = true;
	building.GeneratingGap = false;
	building.DisableStuff();
	Check("disable: a gap generator that is not generating", building.GapsDestroyed == 0);
	building.GeneratingGap = true;
	building.DisableStuff();
	Check("disable: a generating gap generator closes the gap", building.GapsDestroyed == 1);
	type.GapGenerator = false;
	building.Anims[2] = nullptr;
	building.Anims[5] = nullptr;
	building.LightSource = nullptr;
}

void Test_OnlineOffline()
{
	BuildingTypeClass & type = FreshType();
	Counting building;
	building.Type = &type;
	HouseClass & house = TheHouse();
	building.Owner = &house;
	HouseClass * const oldPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = nullptr;
	int activations = 0;
	int deactivations = 0;
	Pending::Handler on(0x554A60, [&](LightSourceClass *, unsigned) { ++activations; });
	Pending::Handler off(0x554A80, [&](LightSourceClass *, unsigned) { ++deactivations; });
	FakeAnim poweredAnim;
	building.Anims[2] = &poweredAnim;
	type.BuildingAnim[2].Powered = true;
	poweredAnim.PowerOff = true;
	building.LightSource = reinterpret_cast<LightSourceClass *>(0x4000);
	auto const clear = [&] {
		house.RecheckPower = false;
		house.RecheckRadar = false;
		house.RecheckTechTree = false;
		building.NeedsRedraw = false;
	};

	// Online: not for a building that has power, nor under an EMP.
	clear();
	building.HasPower = true;
	building.GoOnline();
	Check("online: already on, nothing", !house.RecheckPower && !building.StuffEnabled && activations == 0);
	building.HasPower = false;
	building.EMPLockRemaining = 5;
	building.GoOnline();
	Check("online: under an EMP, nothing", !building.HasPower && !house.RecheckPower && activations == 0);
	building.EMPLockRemaining = 0;
	building.GoOnline();
	Check("online: power, a redraw, the owner rechecks", building.HasPower && building.NeedsRedraw && house.RecheckPower
		&& house.RecheckRadar && house.RecheckTechTree);
	Check("online: the extras come on", building.StuffEnabled && activations == 1 && !poweredAnim.PowerOff);

	// Offline: only a type that drains power or is Powered.
	clear();
	type.Drain = 0;
	type.Powered = false;
	building.GoOffline();
	Check("offline: a type that neither drains nor needs power stays on", building.HasPower && !house.RecheckPower
		&& deactivations == 0);
	type.Drain = 10;
	building.GoOffline();
	Check("offline: power gone, a redraw, the owner rechecks", !building.HasPower && building.NeedsRedraw
		&& house.RecheckPower && house.RecheckRadar && house.RecheckTechTree);
	Check("offline: the extras go off", !building.StuffEnabled && deactivations == 1 && poweredAnim.PowerOff);
	clear();
	building.GoOffline();
	Check("offline: already off, nothing", !house.RecheckPower && deactivations == 1);
	// A Powered type that drains nothing goes off too.
	type.Drain = 0;
	type.Powered = true;
	building.HasPower = true;
	building.GoOffline();
	Check("offline: a Powered type", !building.HasPower && deactivations == 2);
	type.Powered = false;
	clear();
	building.Anims[2] = nullptr;
	building.LightSource = nullptr;
	HouseClass::CurrentPlayer = oldPlayer;
}

void Test_MakePrimaryFactory()
{
	BuildingTypeClass & warFactory = FreshType();
	warFactory.Factory = AbstractType::UnitType;
	BuildingTypeClass & shipyard = FreshType();
	shipyard.Factory = AbstractType::UnitType;
	shipyard.Naval = true;
	BuildingTypeClass & barracks = FreshType();
	barracks.Factory = AbstractType::InfantryType;
	BuildingTypeClass & yard = FreshType();
	yard.Factory = AbstractType::BuildingType;
	BuildingTypeClass & plain = FreshType();
	HouseClass & house = TheHouse();
	FakeBuilding first;
	FakeBuilding second;
	FakeBuilding ships;
	FakeBuilding soldiers;
	first.Type = &warFactory;
	second.Type = &warFactory;
	ships.Type = &shipyard;
	soldiers.Type = &barracks;
	for (FakeBuilding * each : {&first, &second, &ships, &soldiers}) {
		each->Owner = &house;
		each->InLimbo = false;
	}
	BuildingClass * items[4] = {&ships, &soldiers, &first, &second};
	LentArray<BuildingClass *> lent(house.Buildings, items, 4);
	int hooks = 0;
	Pending::Handler hook(0x50DB00, [&](HouseClass *, BuildingClass *) {
		++hooks;
		return 0;
	});

	// No other primary factory of the kind: this one becomes it.
	ships.IsPrimaryFactory = true;    // a shipyard does not compete
	soldiers.IsPrimaryFactory = true; // nor a barracks
	Check("primary: the first of its kind", first.MakePrimaryFactory(false) && first.IsPrimaryFactory);
	Check("primary: already primary, no change", !first.MakePrimaryFactory(false) && first.IsPrimaryFactory);
	// Another one holds the title: kept unless taken over.
	Check("primary: the title stays with the holder", !second.MakePrimaryFactory(false) && !second.IsPrimaryFactory
		&& first.IsPrimaryFactory);
	Check("primary: taken over", second.MakePrimaryFactory(true) && second.IsPrimaryFactory && !first.IsPrimaryFactory);
	Check("primary: the others keep theirs", ships.IsPrimaryFactory && soldiers.IsPrimaryFactory);
	// A holder in limbo does not count.
	second.InLimbo = true;
	Check("primary: a holder in limbo does not count", first.MakePrimaryFactory(false) && first.IsPrimaryFactory
		&& second.IsPrimaryFactory);
	second.InLimbo = false;
	second.IsPrimaryFactory = false;
	// A type that produces nothing.
	FakeBuilding hut;
	hut.Type = &plain;
	hut.Owner = &house;
	Check("primary: a type that produces nothing", !hut.MakePrimaryFactory(true) && !hut.IsPrimaryFactory && hooks == 0);
	// A construction yard tells the house.
	FakeBuilding base;
	base.Type = &yard;
	base.Owner = &house;
	HouseClass * told = nullptr;
	BuildingClass * toldOf = nullptr;
	Pending::Handler record(0x50DB00, [&](HouseClass * self, BuildingClass * building) {
		told = self;
		toldOf = building;
		return 0;
	});
	Check("primary: a construction yard tells the house", base.MakePrimaryFactory(false) && base.IsPrimaryFactory
		&& told == &house && toldOf == &base);
}

// A type that makes what it is told to and remembers for whom.
class Making : public BuildingTypeClass
{
public:
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		LastOwner = owner;
		return Product;
	}
	HouseClass * LastOwner = nullptr;
	ObjectClass * Product = nullptr;
};

void Test_Small()
{
	BuildingTypeClass & type = FreshType();
	Counting building;
	building.Type = &type;
	building.Owner = &TheHouse();

	// Cast.
	FakeTechno unit(AbstractType::Unit);
	Check("cast: a building is itself", BuildingClass::Cast(&building) == &building);
	Check("cast: anything else is null", BuildingClass::Cast(&unit) == nullptr && BuildingClass::Cast(nullptr) == nullptr);

	// Slot 79: only a deployed vehicle (one cell, undeploys into a unit).
	Check("select: an ordinary building never", !building.BuildingClass::CanBeSelectedNow());
	static UnitTypeClass vehicle;
	type.UndeploysInto = &vehicle;
	Check("select: a deployed vehicle, TechnoClass's answer", type.IsVehicle()
		&& building.BuildingClass::CanBeSelectedNow() == building.TechnoClass::CanBeSelectedNow());
	type.UndeploysInto = nullptr;

	// The storage stage: quarters of the type's Storage.
	type.Storage = 100;
	CheckIs("storage: empty", building.GetStorageStage(), 0);
	building.Tiberium.AddAmount(30.0f, 0);
	building.Tiberium.AddAmount(20.0f, 1);
	CheckIs("storage: half full is stage 2", building.GetStorageStage(), 2);
	building.Tiberium.AddAmount(49.0f, 2);
	CheckIs("storage: 99 of 100 is stage 3", building.GetStorageStage(), 3);
	building.Tiberium.AddAmount(1.0f, 3);
	CheckIs("storage: full is stage 4", building.GetStorageStage(), 4);
	type.Storage = 0;
	CheckIs("storage: a type that stores nothing answers 0", building.GetStorageStage(), 0);

	// CreateAndKickOut: the type's object for the owner goes to slot 64
	// with the zero cell.
	static Making maker;
	FakeTechno product(AbstractType::Unit);
	maker.Product = &product;
	building.KickOutAnswer = 0;
	Check("kick out: refused", !building.CreateAndKickOut(&maker) && maker.LastOwner == &TheHouse()
		&& building.KickOuts == 1 && building.LastKickedOut == &product && building.LastKickOutCell.X == 0
		&& building.LastKickOutCell.Y == 0);
	building.KickOutAnswer = 2;
	Check("kick out: any other answer is yes", building.CreateAndKickOut(&maker) && building.KickOuts == 2);
	maker.Product = nullptr;

	// SetAnimsTranslucency.
	FakeAnim one;
	FakeAnim two;
	building.Anims[0] = &one;
	building.Anims[20] = &two;
	building.SetAnimsTranslucency(9);
	Check("translucency: every animation", one.TranslucencyLevel == 9 && two.TranslucencyLevel == 9);
	building.SetAnimsTranslucency(15);
	Check("translucency: 15 stays 15 on a visible building", one.TranslucencyLevel == 15);
	building.Visual = 5;
	building.SetAnimsTranslucency(15);
	Check("translucency: 15 becomes 16 on a hidden building", one.TranslucencyLevel == 16 && two.TranslucencyLevel == 16);
	building.SetAnimsTranslucency(14);
	Check("translucency: only 15 is changed", one.TranslucencyLevel == 14);
	building.Anims[0] = nullptr;
	building.Anims[20] = nullptr;

	// Slots 133 and 137: MissionClass's bodies.
	Check("missions: Capture and Harvest are MissionClass's", building.BuildingClass::Mission_Capture() == 450
		&& building.BuildingClass::Mission_Harvest() == 450
		&& building.BuildingClass::Mission_Capture() == building.MissionClass::Mission_Capture()
		&& building.BuildingClass::Mission_Harvest() == building.MissionClass::Mission_Harvest());
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	Test_EnableDisable();
	Test_OnlineOffline();
	Test_MakePrimaryFactory();
	Test_Small();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
