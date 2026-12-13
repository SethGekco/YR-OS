// Library Gamma 1 (Ares 0.1): the Type 2 fixes of part (c): palettes,
// factory load sharing, construction options, secondary special weapons,
// DestroyAnims' colours, ammunition, BuildLimit and the 100-unit bug.

#include "w10a_world.h"
#include "fakes.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "convert/colorscheme.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "temporal/temporalclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <memory>

using namespace W10a;

namespace {

void TestPalettesAndFactories()
{
	Library::Clear();
	Check("gamemd: one extra palette", !Library::Gamma1::Unlimited_Palettes());
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: any number", Library::Gamma1::Unlimited_Palettes());
	Library::Clear();

	BuildingTypeClass & factory = *new BuildingTypeClass; // kept: types outlive the arrays
	factory.Factory = AbstractType::UnitType;
	BuildingTypeClass & kennel = *new BuildingTypeClass;
	kennel.Factory = AbstractType::UnitType;
	BuildingTypeClass & yard = *new BuildingTypeClass;
	yard.Factory = AbstractType::UnitType;
	yard.Naval = true;
	FakeBuilding self;
	self.Type = &factory;
	FakeBuilding twin;
	twin.Type = &factory;
	FakeBuilding other;
	other.Type = &kennel;
	FakeBuilding naval;
	naval.Type = &yard;
	Check("gamemd: the same type shares", Library::Gamma1::Shares_Load(&self, &twin));
	Check("gamemd: another type does not", !Library::Gamma1::Shares_Load(&self, &other));
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: the same Factory= and Naval=", Library::Gamma1::Shares_Load(&self, &other)
		&& Library::Gamma1::Shares_Load(&self, &twin));
	Check("gamma1: not a naval yard", !Library::Gamma1::Shares_Load(&self, &naval));
	Library::Clear();

	// Construction options: a factory of the player's for the type.
	HouseTypeClass country;
	auto player = std::make_unique<HouseClass>();
	player->Type = &country;
	HouseClass * const oldPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = player.get();
	UnitTypeClass & tank = *new UnitTypeClass;
	tank.OwnerFlags = 1;
	UnitTypeClass & boat = *new UnitTypeClass;
	boat.OwnerFlags = 1;
	boat.Naval = true;
	yard.OwnerFlags = 1;
	FakeBuilding shipyard;
	shipyard.Type = &yard;
	shipyard.Owner = player.get();
	shipyard.InLimbo = false;
	shipyard.HasPower = true;
	player->Buildings.AddItem(&shipyard);
	Check("gamemd: every cameo", Library::Gamma1::Has_Factory(&tank) && Library::Gamma1::Has_Factory(&boat));
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: a boat with a shipyard", Library::Gamma1::Has_Factory(&boat));
	Check("gamma1: no tank without a war factory", !Library::Gamma1::Has_Factory(&tank));
	Library::Clear();
	player->Buildings.Clear();
	HouseClass::CurrentPlayer = oldPlayer;
	Retire(self);
	Retire(twin);
	Retire(other);
	Retire(naval);
	Retire(shipyard);
}

void TestSecondary()
{
	WarheadTypeClass & control = *new WarheadTypeClass;
	control.MindControl = true;
	WarheadTypeClass & warp = *new WarheadTypeClass;
	warp.Temporal = true;
	WeaponTypeClass & primary = *new WeaponTypeClass;
	primary.Warhead = &warp;
	primary.Damage = 9;
	WeaponTypeClass & secondary = *new WeaponTypeClass;
	secondary.Warhead = &control;
	secondary.Damage = 3;
	UnitTypeClass & type = *new UnitTypeClass;
	type.Weapon[0].WeaponType = nullptr;
	type.Weapon[1].WeaponType = &secondary;
	FakeUnit unit;
	unit.Type = &type;

	Library::Clear();
	Library::Gamma1::Special_Secondary(&unit);
	Check("gamemd: the secondary set up nothing", unit.CaptureManager == nullptr);
	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Special_Secondary(&unit);
	Check("gamma1: the secondary's mind control", unit.CaptureManager != nullptr);
	CaptureManagerClass * const made = unit.CaptureManager;
	Library::Gamma1::Special_Secondary(&unit);
	Check("gamma1: one of a kind only", unit.CaptureManager == made);
	delete unit.CaptureManager;
	unit.CaptureManager = nullptr;

	type.Weapon[1].WeaponType = &primary; // a temporal secondary
	Library::Gamma1::Special_Secondary(&unit);
	Check("gamma1: the secondary's temporal", unit.TemporalImUsing != nullptr
		&& unit.TemporalImUsing->WarpPerStep == 9);
	delete unit.TemporalImUsing;
	unit.TemporalImUsing = nullptr;
	type.Weapon[1].WeaponType = nullptr;
	Library::Gamma1::Special_Secondary(&unit);
	Check("gamma1: no secondary, nothing", unit.CaptureManager == nullptr && unit.TemporalImUsing == nullptr);
	Library::Clear();
}

void TestDestroyAnims()
{
	AnimTypeClass & remapped = *new AnimTypeClass;
	remapped.AltPalette = true;
	AnimTypeClass & plain = *new AnimTypeClass;
	FakeAnim debris;
	debris.Type = &remapped;
	FakeAnim other;
	other.Type = &remapped;
	FakeAnim smoke;
	smoke.Type = &plain;
	int const index = ColorScheme::Array.Count;
	ColorScheme & scheme = *new ColorScheme; // kept: the destructor frees its convert; listed by its constructor
	static char convertStandIn;
	scheme.LightConvert = reinterpret_cast<LightConvertClass *>(&convertStandIn);
	Check("the scheme listed last", ColorScheme::Array.Count == index + 1 && ColorScheme::Array.Items[index] == &scheme);
	auto owner = std::make_unique<HouseClass>();
	owner->ColorSchemeIndex = index;

	Library::Clear();
	Library::Gamma1::Note_Destroy_Anim(&debris, owner.get());
	Check("gamemd: the first scheme (nothing noted)", Library::Gamma1::Destroy_Anim_Convert(&debris) == nullptr);
	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Note_Destroy_Anim(&debris, owner.get());
	Library::Gamma1::Note_Destroy_Anim(&smoke, owner.get());
	Check("gamma1: the owner's scheme", Library::Gamma1::Destroy_Anim_Convert(&debris) == scheme.LightConvert);
	Check("gamma1: another animation untouched", Library::Gamma1::Destroy_Anim_Convert(&other) == nullptr);
	Check("gamma1: without AltPalette untouched", Library::Gamma1::Destroy_Anim_Convert(&smoke) == nullptr);
	Library::Gamma1::Forget_Anim(&debris);
	Check("gamma1: forgotten as it goes", Library::Gamma1::Destroy_Anim_Convert(&debris) == nullptr);
	owner->ColorSchemeIndex = index + 5;
	Library::Gamma1::Note_Destroy_Anim(&debris, owner.get());
	Check("gamma1: a scheme past the list: none", Library::Gamma1::Destroy_Anim_Convert(&debris) == nullptr);
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	owner->ColorSchemeIndex = index;
	Check("cleared: nothing kept", Library::Gamma1::Destroy_Anim_Convert(&debris) == nullptr);
	Library::Clear();

	ColorScheme::Array.RemoveItem(index);
	scheme.LightConvert = nullptr;
}

void TestAmmo()
{
	InfantryTypeClass & type = *new InfantryTypeClass;
	type.Ammo = 3;
	type.Reload = 40;
	type.ReloadIncrement = 0;
	FakeInfantry trooper;
	trooper.Type = &type;
	trooper.Ammo = 1;
	UnitTypeClass & tankType = *new UnitTypeClass;
	tankType.Ammo = 3;
	tankType.Reload = 40;
	FakeUnit tank;
	tank.Type = &tankType;
	tank.Ammo = 1;
	int const frame = Unsorted::CurrentFrame;

	Library::Clear();
	trooper.ReloadTimer.StartTime = -1;
	Library::Gamma1::Fired(&trooper);
	Check("gamemd: infantry start no reload", trooper.ReloadTimer.StartTime == -1 && !Library::Gamma1::Reloads());
	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Fired(&trooper);
	Check("gamma1: the shot starts the reload", trooper.ReloadTimer.StartTime == frame
		&& trooper.ReloadTimer.TimeLeft == 40 && Library::Gamma1::Reloads());
	trooper.ReloadTimer.StartTime = -1;
	type.ManualReload = true;
	Library::Gamma1::Fired(&trooper);
	Check("gamma1: not with ManualReload", trooper.ReloadTimer.StartTime == -1);
	type.ManualReload = false;
	trooper.Ammo = 3;
	Library::Gamma1::Fired(&trooper);
	Check("gamma1: not when full", trooper.ReloadTimer.StartTime == -1);
	tank.ReloadTimer.StartTime = -1;
	Library::Gamma1::Fired(&tank);
	Check("gamma1: a vehicle's own Fire does it", tank.ReloadTimer.StartTime == -1);
	Library::Clear();
}

void TestBuildLimit()
{
	HouseTypeClass country;
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	house->TechLevel = 10;
	house->IsHumanPlayer = true;
	BuildingTypeClass * const yard = new BuildingTypeClass("G1CYARD"); // kept: registered
	UnitTypeClass & mcv = *new UnitTypeClass("G1CMCV");
	mcv.RequiredHouses = 0xFFFFFFFFu;
	mcv.TechLevel = 1;
	mcv.BuildLimit = 1;
	mcv.DeploysInto = yard;
	yard->UndeploysInto = &mcv;
	house->OwnedBuildingTypes.Increment(yard->ArrayIndex);

	Library::Clear();
	Check("gamemd: the deployed yard does not count", Library::Gamma1::Deployed_Count(house.get(), &mcv) == 0
		&& house->CanBuild(&mcv, false, false) == CanBuildResult::Buildable);
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: the yard counts for the vehicle", Library::Gamma1::Deployed_Count(house.get(), &mcv) == 1
		&& house->CanBuild(&mcv, false, false) == CanBuildResult::TemporarilyUnbuildable);
	house->OwnedUnitTypes.Increment(mcv.ArrayIndex);
	Check("gamma1: the vehicle counts for the yard", Library::Gamma1::Deployed_Count(house.get(), yard) == 1);
	Library::Clear();
	mcv.DeploysInto = nullptr;
	yard->UndeploysInto = nullptr;
}

void TestPicks()
{
	Library::Clear();
	Library::Gamma1::Begin_Pick(150);
	Check("gamemd: no wide pick", !Library::Gamma1::Wide_Pick() && Library::Gamma1::Pick_Entry(0, 120) == nullptr);
	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Begin_Pick(100);
	Check("gamma1, 100 types: the tables do", !Library::Gamma1::Wide_Pick());
	Library::Gamma1::Begin_Pick(150);
	Check("gamma1, 150 types: wide", Library::Gamma1::Wide_Pick());
	int * const count = Library::Gamma1::Pick_Entry(0, 120);
	int * const first = Library::Gamma1::Pick_Entry(1, 120);
	int * const listed = Library::Gamma1::Pick_Entry(2, 149);
	Check("gamma1: entries from 100 on", count != nullptr && *count == 0 && first != nullptr && *first == 0x7FFFFFFF
		&& listed != nullptr && *listed == 0);
	Check("gamma1: each table its own", count != first && first != listed);
	Check("gamma1: none below 100 or past the types", Library::Gamma1::Pick_Entry(0, 99) == nullptr
		&& Library::Gamma1::Pick_Entry(0, 150) == nullptr && Library::Gamma1::Pick_Entry(3, 120) == nullptr);
	Library::Clear();
	Check("cleared: no wide pick", !Library::Gamma1::Wide_Pick());
}

} // namespace

int main()
{
	static World world;
	TestPalettesAndFactories();
	TestSecondary();
	TestDestroyAnims();
	TestAmmo();
	TestBuildLimit();
	TestPicks();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
