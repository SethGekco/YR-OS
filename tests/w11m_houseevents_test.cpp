// VERIFIES 0x4F9B50 (HouseClass::MakeAlly(int, bool))
// VERIFIES 0x4F6E70 (HouseClass::GetStoragePercentage)
// VERIFIES 0x4F83C0 (HouseClass::GetFactoryProducing)
// VERIFIES 0x4FD060 (HouseClass::FindBuildingOfType)
// VERIFIES 0x50E010 (HouseClass::RegainedPoweredCenter)
// VERIFIES 0x50E0E0 (HouseClass::LostPoweredCenter)
// VERIFIES 0x4FBE40 (HouseClass::UpdateFlagCoords)
// VERIFIES 0x43B5E0 (HouseClass::PsiWarn)
// VERIFIES 0x4F93E0 (HouseClass::BuildingUnderAttack)
// VERIFIES 0x4FB6B0 (HouseClass::RegisterJustBuilt)
// Expected values by hand from the disassembly. The announcer's lines and
// the sounds are not pinned: no sound system runs in a test (the game is
// not active, so the powered-centre lines are not even asked for). The
// zone FindBuildingOfType compares is the converted WhichZone's answer.
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w14a_teamprobe.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "factory/factoryclass.h"
#include "housetype/housetypeclass.h"
#include "radar/radareventclass.h"
#include "runtime/fixes.h"
#include "team/teamtypeclass.h"
#include "trigger/destroyedobjects.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"
#include "rules/rulesclass.h"

#include <cmath>
#include <cstring>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

unsigned Bit(int index) { return 1u << index; }

// Four houses of indices 0 .. 3, lent to HouseClass's array; the first is
// the player.
struct Four
{
	Four()
	{
		for (int i = 0; i < 4; ++i) {
			House[i].Type = &Country[i];
			House[i].ArrayIndex = i;
			Items[i] = &House[i];
		}
		SavedItems = HouseClass::ArrayItems;
		SavedCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = Items;
		HouseClass::ArrayCount = 4;
		HouseClass::CurrentPlayer = &House[0];
		SessionClass::Instance.GameMode = 0;
		Unsorted::ScenarioInit = 0;
	}
	~Four()
	{
		HouseClass::CurrentPlayer = nullptr;
		HouseClass::ArrayItems = SavedItems;
		HouseClass::ArrayCount = SavedCount;
		SessionClass::Instance.GameMode = 0;
		Unsorted::ScenarioInit = 0;
	}
	HouseTypeClass Country[4];
	HouseClass House[4];
	HouseClass * Items[4];
	HouseClass ** SavedItems;
	int SavedCount;
};

// The technos the tests make are never deleted; each test takes them off
// the object lists again.
struct Lists
{
	int Technos = TechnoClass::Array.Count;
	int Anims = AnimClass::Array.Count;
	int Events = RadarEventClass::Array.Count;
	int Destroyed = DestroyedObjects.Count;
	~Lists()
	{
		DestroyedObjects.Count = Destroyed;
		TechnoClass::Array.Count = Technos;
		AnimClass::Array.Count = Anims;
		RadarEventClass::Array.Count = Events;
	}
};

UnitTypeClass & TypeT()
{
	static UnitTypeClass type;
	type.ActivateSound = -1;
	type.DeactivateSound = -1;
	return type;
}

UnitTypeClass & TypeU()
{
	static UnitTypeClass type;
	type.ActivateSound = -1;
	type.DeactivateSound = -1;
	return type;
}

FakeTechno * Techno(HouseClass * owner, UnitTypeClass * type, bool onMap = true)
{
	FakeTechno * const made = new FakeTechno(AbstractType::Unit);
	made->Owner = owner;
	made->TypePtr = type;
	made->InLimbo = !onMap;
	return made;
}

// --- 0x4F9B50, 0x4F6E70, 0x4F83C0 --------------------------------------------

void TestSmall()
{
	world.Reset();
	{
		Four four;
		four.House[0].MakeAlly(2, false);
		Check("ally by index: the house of that index", four.House[0].Allies == Bit(2));
	}

	HouseClass house;
	house.TotalStorage = 200;
	house.OwnedTiberium.AddAmount(50.0f, 0);
	Check("storage: held over capacity", house.GetStoragePercentage() == 0.25);
	HouseClass little;
	little.TotalStorage = 200;
	little.OwnedTiberium.AddAmount(0.5f, 1);
	Check("storage: under one unit held is none", little.GetStoragePercentage() == 0.0);
	HouseClass none;
	none.OwnedTiberium.AddAmount(10.0f, 0);
	double const share = none.GetStoragePercentage();
	Check("storage: no capacity, not tested: infinite", std::isinf(share) && share > 0);

	Lists lists;
	HouseClass other;
	FakeTechno * const t1 = Techno(&house, &TypeT());
	FakeTechno * const u1 = Techno(&house, &TypeU());
	FactoryClass foreign;
	foreign.Owner = &other;
	foreign.Object = t1;
	FactoryClass empty;
	empty.Owner = &house;
	FactoryClass wrong;
	wrong.Owner = &house;
	wrong.Object = u1;
	FactoryClass right;
	right.Owner = &house;
	right.Object = t1;
	Check("producing: the house's factory with that type", house.GetFactoryProducing(&TypeT()) == &right);
	Check("producing: another type", house.GetFactoryProducing(&TypeU()) == &wrong);
	right.Object = nullptr;
	Check("producing: none", house.GetFactoryProducing(&TypeT()) == nullptr);
}

// --- 0x4FD060 ----------------------------------------------------------------

void TestFindBuilding()
{
	world.Reset();
	Lists lists;
	HouseClass house;
	static BuildingTypeClass types[2];
	BuildingTypeClass * items[2] = {&types[0], &types[1]};
	BuildingTypeClass ** const savedItems = BuildingTypeClass::ArrayItems;
	int const savedCount = BuildingTypeClass::ArrayCount;
	BuildingTypeClass::ArrayItems = items;
	BuildingTypeClass::ArrayCount = 2;
	static BuildingTypeClass unlisted;
	auto make = [&](BuildingTypeClass * type, int x, int y, bool onMap) {
		FakeBuilding * const building = new FakeBuilding;
		building->Type = type;
		building->Owner = &house;
		building->InLimbo = !onMap;
		building->Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
		return building;
	};
	FakeBuilding * const limbo = make(&types[1], 2, 2, false);
	FakeBuilding * const first = make(&types[0], 3, 3, true);
	FakeBuilding * const stray = make(&unlisted, 4, 4, true);
	FakeBuilding * const wanted = make(&types[1], 9, 9, true);
	house.Buildings.AddItem(nullptr);
	house.Buildings.AddItem(limbo);
	house.Buildings.AddItem(first);
	house.Buildings.AddItem(stray);
	house.Buildings.AddItem(wanted);

	Check("find: none counted, none found", house.FindBuildingOfType(1, -1) == nullptr);
	house.OwnedBuildingTypes.Increment(1);
	Check("find: the first on the map of that type", house.FindBuildingOfType(1, -1) == wanted);
	CoordStruct coords;
	int const zone = house.WhichZone(*wanted->GetCoords(&coords));
	Check("find: in its zone", house.FindBuildingOfType(1, zone) == wanted);
	Check("find: not in another zone", house.FindBuildingOfType(1, zone == 0 ? 1 : 0) == nullptr);
	house.OwnedBuildingTypes.Increment(0);
	Check("find: the other type", house.FindBuildingOfType(0, -1) == first);

	house.Buildings.Clear();
	BuildingTypeClass::ArrayItems = savedItems;
	BuildingTypeClass::ArrayCount = savedCount;
}

// --- 0x50E010, 0x50E0E0 ------------------------------------------------------

void TestPoweredCenters()
{
	world.Reset();
	Four four;
	Lists lists;
	HouseClass & a = four.House[0];
	HouseClass & b = four.House[1];
	FakeTechno * const mine = Techno(&a, &TypeT());
	FakeTechno * const limbo = Techno(&a, &TypeT(), false);
	FakeTechno * const otherType = Techno(&a, &TypeU());
	FakeTechno * const theirs = Techno(&b, &TypeT());

	a.PoweredUnitCenters = 2;
	a.LostPoweredCenter(&TypeT());
	Check("lost: one of two, nothing stops", a.PoweredUnitCenters == 1 && !mine->Deactivated);
	a.LostPoweredCenter(&TypeT());
	Check("lost: the last, the house's units of the type on the map stop", a.PoweredUnitCenters == 0
		&& mine->Deactivated && !limbo->Deactivated && !otherType->Deactivated && !theirs->Deactivated);
	a.RegainedPoweredCenter(&TypeT());
	Check("gained: the first, they start again", a.PoweredUnitCenters == 1 && !mine->Deactivated);
	a.RegainedPoweredCenter(&TypeT());
	mine->Deactivated = true;
	a.RegainedPoweredCenter(nullptr);
	Check("gained: more, nothing", a.PoweredUnitCenters == 3 && mine->Deactivated);
	a.PoweredUnitCenters = 1;
	a.LostPoweredCenter(nullptr);
	Check("lost: no type, only counted", a.PoweredUnitCenters == 0);
}

// --- 0x4FBE40 ----------------------------------------------------------------

void TestFlag()
{
	world.Reset();
	Lists lists;
	HouseClass house;
	Check("flag: no holder", !house.UpdateFlagCoords(nullptr, true));

	// A unit carrying a flag drops it; the house's holder goes.
	FakeUnit * const carrier = new FakeUnit;
	carrier->FlagHouseIndex = 2;
	house.OurFlagCarrier = carrier;
	Check("flag: a unit drops it", house.UpdateFlagCoords(carrier, false) && carrier->FlagHouseIndex == -1
		&& house.OurFlagCarrier == nullptr);
	house.OurFlagCarrier = carrier;
	Check("flag: a unit without one", !house.UpdateFlagCoords(carrier, false) && house.OurFlagCarrier == carrier);

	// A cell: the flag comes off the cell under it.
	CellClass & cell = world.At(5, 6);
	cell.Flags |= static_cast<unsigned>(CellFlag::FlagPresent);
	cell.WallOwnerIndex = 3;
	house.OurFlagCarrier = &cell;
	Check("flag: off the cell", house.UpdateFlagCoords(&cell, false) && house.OurFlagCarrier == nullptr
		&& (cell.Flags & static_cast<unsigned>(CellFlag::FlagPresent)) == 0 && cell.WallOwnerIndex == -1);
	// Removed from a holder that is not the house's: the house's stays.
	cell.Flags |= static_cast<unsigned>(CellFlag::FlagPresent);
	house.OurFlagCarrier = carrier;
	Check("flag: another holder stays", house.UpdateFlagCoords(&cell, false) && house.OurFlagCarrier == carrier);
	// Off the map: nothing.
	FakeObject * const away = new FakeObject(AbstractType::Infantry);
	away->Location = CoordStruct{40 * 256, 40 * 256, 0};
	Check("flag: off the map", !house.UpdateFlagCoords(away, false));

	// The home cell loses its overlay index and is unset, even when the
	// flag did not come off.
	CellClass & home = world.At(7, 3);
	home.OverlayTypeIndex = 4;
	house.OurFlagCoords = CellStruct{7, 3};
	Check("flag: home cleared", !house.UpdateFlagCoords(carrier, true) && home.OverlayTypeIndex == -1
		&& house.OurFlagCoords.X == 0 && house.OurFlagCoords.Y == 0);
	home.OverlayTypeIndex = 4;
	Check("flag: no home, nothing", !house.UpdateFlagCoords(carrier, true) && home.OverlayTypeIndex == 4);
	home.OverlayTypeIndex = -1;
	// A null holder leaves the home alone.
	house.OurFlagCoords = CellStruct{7, 3};
	house.UpdateFlagCoords(nullptr, true);
	Check("flag: a null holder keeps the home", house.OurFlagCoords.X == 7);
}

// --- 0x43B5E0 ----------------------------------------------------------------

void TestPsiWarn()
{
	world.Reset();
	Lists lists;
	static AnimTypeClass warn;
	std::strcpy(warn.ID, "PSIWARN");
	warn.End = 10;
	warn.LoopEnd = 10;
	AnimTypeClass * items[1] = {&warn};
	AnimTypeClass ** const savedItems = AnimTypeClass::ArrayItems;
	int const savedCount = AnimTypeClass::ArrayCount;
	AnimTypeClass::ArrayItems = items;
	AnimTypeClass::ArrayCount = 1;
	HouseClass house;
	BulletClass * const bullet = reinterpret_cast<BulletClass *>(0x1234);
	int const before = AnimClass::Array.Count;
	AnimClass * const anim = HouseClass::PsiWarn(&house, &world.At(4, 4), bullet, "PsiWarn");
	Check("psi warn: one animation of the named type", anim != nullptr && AnimClass::Array.Count == before + 1
		&& AnimClass::Array.Items[before] == anim && anim->Type == &warn);
	Check("psi warn: carrying the bullet, owned, invisible", anim != nullptr && anim->AttachedBullet == bullet
		&& anim->Owner == &house && anim->Invisible);
	if constexpr (Fixes::Enabled) {
		// The executable reads the word before the type array for a name
		// it does not know (FIX PsiWarnUnknownAnim).
		AnimClass * const unknown = HouseClass::PsiWarn(&house, &world.At(4, 4), bullet, "NOSUCH");
		Check("psi warn: an unknown name gives a typeless animation", unknown != nullptr && unknown->Type == nullptr);
	}
	AnimTypeClass::ArrayItems = savedItems;
	AnimTypeClass::ArrayCount = savedCount;
}

// --- 0x4F93E0 ----------------------------------------------------------------

std::vector<TeamTypeClass *> teamsAsked;

void TestUnderAttack()
{
	world.Reset();
	Four four;
	Lists lists;
	HouseClass & player = four.House[0];
	HouseClass & ally = four.House[1];
	HouseClass & stranger = four.House[2];
	player.IsHumanPlayer = true;
	ally.Allies = Bit(0);
	static BuildingTypeClass plain;
	plain.Shape = Foundation::_2x2;
	static UnitTypeClass vehicle;
	static BuildingTypeClass strange;
	strange.UndeploysInto = &vehicle;
	strange.Shape = Foundation::_1x1;
	static BuildingTypeClass miner;
	miner.UndeploysInto = &vehicle;
	miner.ResourceGatherer = true;
	miner.Shape = Foundation::_2x2;
	auto make = [](BuildingTypeClass * type, HouseClass * owner, int x, int y) {
		FakeBuilding * const building = new FakeBuilding;
		building->Type = type;
		building->Owner = owner;
		building->InLimbo = false;
		building->Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
		return building;
	};
	auto cellOf = [](BuildingClass * building) {
		CoordStruct coords;
		building->GetCoords(&coords);
		return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
	};
	auto lastEvent = [](int before, int type, CellStruct cell) {
		return RadarEventClass::Array.Count == before + 1 && RadarEventClass::Array.Items[before]->Type == type
			&& RadarEventClass::Array.Items[before]->MapCoords.X == cell.X
			&& RadarEventClass::Array.Items[before]->MapCoords.Y == cell.Y;
	};

	// A tag of the house that hears event 6: its trigger's one action asks
	// for a team (the reinforcements, 0x65D8E0, converted in wave 14a: the
	// team type's probe vehicle type, w14a_teamprobe.h, notes the call).
	static TagTypeClass tagType;
	tagType.Persistence = 2;
	static TEventClass event;
	event.EventKind = 6;
	static TActionClass action;
	action.ActionKind = 7;
	static TeamTypeClass team;
	action.TeamType = &team;
	static TriggerTypeClass triggerType;
	triggerType.FirstEvent = &event;
	triggerType.FirstAction = &action;
	static TriggerClass trigger;
	trigger.Type = &triggerType;
	trigger.Enabled = true;
	static TagClass tag;
	tag.Type = &tagType;
	tag.FirstTrigger = &trigger;
	static W14a::TeamProbe probe;
	probe.Wire(team);
	// A vehicle is made: with none the executable faults in Send
	// (ReinforceSendNoGroup).
	probe.Type->Answer = [](W14a::ProbeType *) {
		teamsAsked.push_back(&team);
		return true;
	};

	// A strange building (a vehicle on one cell): nothing at all.
	player.RelatedTags.AddItem(&tag);
	int events = RadarEventClass::Array.Count;
	player.BuildingUnderAttack(make(&strange, &player, 3, 3));
	Check("attack: a strange building, nothing", RadarEventClass::Array.Count == events && teamsAsked.empty());

	// The player's building: event 3 at its cell; the tag hears event 6.
	FakeBuilding * const base = make(&plain, &player, 3, 3);
	player.BuildingUnderAttack(base);
	Check("attack: the player's base, event 3", lastEvent(events, 3, cellOf(base)));
	Check("attack: the house's tags hear event 6", teamsAsked.size() == 1 && teamsAsked[0] == &team);
	player.RelatedTags.Clear();

	// A gatherer that undeploys: event 4.
	events = RadarEventClass::Array.Count;
	FakeBuilding * const ore = make(&miner, &player, 12, 12);
	player.BuildingUnderAttack(ore);
	Check("attack: the player's ore miner, event 4", lastEvent(events, 4, cellOf(ore)));

	// A house allied to the player: event 0x10.
	events = RadarEventClass::Array.Count;
	FakeBuilding * const allied = make(&plain, &ally, 8, 2);
	ally.BuildingUnderAttack(allied);
	Check("attack: an ally's base, event 0x10", lastEvent(events, 0x10, cellOf(allied)));

	// Any other house: nothing.
	events = RadarEventClass::Array.Count;
	stranger.BuildingUnderAttack(make(&plain, &stranger, 2, 12));
	Check("attack: a stranger's base, nothing", RadarEventClass::Array.Count == events);

	// In a multiplayer game the player is only the player's house, and an
	// ally's passive country is not reported.
	SessionClass::Instance.GameMode = 3;
	four.Country[1].MultiplayPassive = true;
	events = RadarEventClass::Array.Count;
	ally.BuildingUnderAttack(make(&plain, &ally, 2, 6));
	Check("attack, multiplayer: a passive ally, nothing", RadarEventClass::Array.Count == events);
	four.Country[1].MultiplayPassive = false;
	stranger.IsHumanPlayer = true;
	stranger.BuildingUnderAttack(make(&plain, &stranger, 12, 2));
	Check("attack, multiplayer: another human, nothing", RadarEventClass::Array.Count == events);
	SessionClass::Instance.GameMode = 0;
	teamsAsked.clear();
	W14a::DeleteTeams(team);
	// The trigger type's destructor (wave 12t) deletes its chains: the
	// static event and action are unlinked first.
	triggerType.FirstEvent = nullptr;
	triggerType.FirstAction = nullptr;
}

// --- 0x4FB6B0 ----------------------------------------------------------------

void TestJustBuilt()
{
	world.Reset();
	Lists lists;
	HouseClass house;
	struct Kind
	{
		AbstractType What;
		int Index;
	};
	static UnitTypeClass types[4];
	for (int i = 0; i < 4; ++i) {
		types[i].ArrayIndex = 3 + i;
		types[i].CreateSound = -1;
	}
	types[3].DontScore = true;
	Kind const kinds[] = {
		{AbstractType::Unit, 0}, {AbstractType::Aircraft, 1}, {AbstractType::Building, 2}, {AbstractType::Infantry, 3},
	};
	for (Kind const & kind : kinds) {
		FakeTechno * const made = new FakeTechno(kind.What);
		made->TypePtr = &types[kind.Index];
		house.RegisterJustBuilt(made);
	}
	Check("built: flagged, the tech tree to be checked", house.IsBuiltSomething && house.RecheckTechTree);
	// A vehicle's index at +0x274, an aircraft's at +0x278.
	Check("built: the last of each kind", house.LastBuiltAircraftType == 3 && house.LastBuiltVehicleType == 4
		&& house.LastBuiltBuildingType == 5 && house.LastBuiltInfantryType == 6);
	Check("built: counted per kind", house.FactoryProducedUnitTypes.GetItemCount(3) == 1
		&& house.FactoryProducedAircraftTypes.GetItemCount(4) == 1
		&& house.FactoryProducedBuildingTypes.GetItemCount(5) == 1);
	Check("built: DontScore is not counted", house.FactoryProducedInfantryTypes.GetItemCount(6) == 0);
	// Another kind: nothing kept, only the flags.
	HouseClass other;
	FakeTechno * const odd = new FakeTechno(AbstractType::Anim);
	odd->TypePtr = &types[0];
	other.RegisterJustBuilt(odd);
	Check("built: another kind, only the flags", other.IsBuiltSomething && other.RecheckTechTree
		&& other.LastBuiltAircraftType == -1 && other.FactoryProducedUnitTypes.GetItemCount(3) == 0);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// The type destructors announce the death (wave 12t), and
	// RulesClass::PointerGotInvalid hears it: rules that outlive every
	// type, never deleted.
	RulesClass::Instance = new RulesClass;
	static World theWorld;
	worldPointer = &theWorld;
	TestSmall();
	TestFindBuilding();
	TestPoweredCenters();
	TestFlag();
	TestPsiWarn();
	TestUnderAttack();
	TestJustBuilt();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
