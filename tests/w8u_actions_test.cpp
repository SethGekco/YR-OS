// VERIFIES 0x6E3300 (TActionClass::SetRatioAITeam)
// VERIFIES 0x6E3320 (TActionClass::SetRatioAITeamAircraft)
// VERIFIES 0x6E3340 (TActionClass::SetRatioAITeamInfantry)
// VERIFIES 0x6E3360 (TActionClass::SetRatioAITeamUnits)
// VERIFIES 0x6E43A0 (TActionClass::ResetSW)
// VERIFIES 0x6E0080 (TActionClass::RemoveParticleSystemsAt)
// VERIFIES 0x6E2970 (TActionClass::SetAttachedSpotlightBehaviour)
// VERIFIES 0x6E4200 (TActionClass::SpawnBuilding)
// VERIFIES 0x6D2420 (TacticalClass::FocusOn)
// VERIFIES 0x6EF5F0 (TeamClass::FlashMembers)
// VERIFIES 0x6F1F30 (TeamTypeClass::FlashAllInstances)
// VERIFIES 0x6F09C0 (TeamTypeClass::CreateTeam)
// Map action handlers, the view's FocusOn and the team type's CreateTeam
// and FlashAllInstances. Expected values are worked out by hand from the
// pseudocode and the disassembly.
#include "fakes.h"
#include "w12a_typerules.h"

#include "buildinglight/buildinglightclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "particle/particlesystemclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "tactical/tacticalclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/triggerclass.h"
#include "rules/rulesclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

CellStruct const NoCell{0, 0};

// A vector standing in for one of the game's lists while a test runs.
template<class T>
struct Borrowed
{
	Borrowed(DynamicVectorClass<T> & vector, T * items, int count)
		: Vector(vector), Items(vector.Items), Count(vector.Count)
	{
		vector.Items = items;
		vector.Count = count;
	}
	~Borrowed()
	{
		Vector.Items = Items;
		Vector.Count = Count;
	}
	DynamicVectorClass<T> & Vector;
	T * Items;
	int Count;
};

// A 512 x 512 map with cells only where the test asks for them.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(8)
	{
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}
	CellClass & At(int x, int y)
	{
		CellClass *& slot = Cells[static_cast<std::size_t>(y * 0x200 + x)];
		if (slot == nullptr) {
			slot = &Storage[Used++];
			slot->MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
		}
		return *slot;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	std::size_t Used = 0;
};

void TestRatios()
{
	static TActionClass action;
	static HouseClass house;
	action.Value = 35;
	Check("ratio: without a house still true", action.SetRatioAITeam(nullptr, nullptr, nullptr, NoCell)
		&& action.SetRatioAITeamAircraft(nullptr, nullptr, nullptr, NoCell)
		&& action.SetRatioAITeamInfantry(nullptr, nullptr, nullptr, NoCell)
		&& action.SetRatioAITeamUnits(nullptr, nullptr, nullptr, NoCell));
	Check("ratio: team", action.SetRatioAITeam(&house, nullptr, nullptr, NoCell) && house.RatioAITriggerTeam == 35
		&& house.RatioTeamAircraft == 0 && house.RatioTeamInfantry == 0 && house.RatioTeamBuildings == 0);
	action.Value = 36;
	Check("ratio: aircraft", action.SetRatioAITeamAircraft(&house, nullptr, nullptr, NoCell)
		&& house.RatioAITriggerTeam == 35 && house.RatioTeamAircraft == 36);
	action.Value = 37;
	Check("ratio: infantry", action.SetRatioAITeamInfantry(&house, nullptr, nullptr, NoCell)
		&& house.RatioTeamInfantry == 37 && house.RatioTeamBuildings == 0);
	action.Value = -38;
	Check("ratio: the fourth", action.SetRatioAITeamUnits(&house, nullptr, nullptr, NoCell)
		&& house.RatioTeamBuildings == -38 && house.RatioTeamInfantry == 37);
	house.RatioAITriggerTeam = 0;
	house.RatioTeamAircraft = 0;
	house.RatioTeamInfantry = 0;
	house.RatioTeamBuildings = 0;
}

void TestResetSW()
{
	int const savedFrame = Unsorted::CurrentFrame;
	static TActionClass action;
	static HouseClass house;
	static SuperWeaponTypeClass type;
	static SuperClass first;
	static SuperClass second;
	type.RechargeTime = 1000;
	for (SuperClass * super : {&first, &second}) {
		super->Type = &type;
		super->CustomChargeTime = -1;
		super->IsReady = true;
		super->RechargeTimer.StartTime = 5;
		super->RechargeTimer.TimeLeft = 3;
	}
	SuperClass * supers[2] = {&first, &second};
	Borrowed<SuperClass *> list(house.Supers, supers, 2);
	Unsorted::CurrentFrame = 77;

	action.Value = 1;
	Check("reset: no house", !action.ResetSW(nullptr, nullptr, nullptr, NoCell) && second.IsReady);
	action.Value = -1;
	Check("reset: a negative index", !action.ResetSW(&house, nullptr, nullptr, NoCell));
	action.Value = 3;
	Check("reset: past the list", !action.ResetSW(&house, nullptr, nullptr, NoCell) && first.IsReady && second.IsReady);
	// The count itself passes the executable's test and the weapon one
	// past the list is reset (FIX SWTriggerIndexBound): only under Fixes.
	if constexpr (Fixes::Enabled) {
		action.Value = 2;
		Check("reset: the count", !action.ResetSW(&house, nullptr, nullptr, NoCell) && first.IsReady
			&& second.IsReady);
	}
	action.Value = 1;
	Check("reset: the second weapon", action.ResetSW(&house, nullptr, nullptr, NoCell) && !second.IsReady
		&& second.RechargeTimer.StartTime == 77 && second.RechargeTimer.TimeLeft == 1000 && first.IsReady);
	action.Value = 0;
	Check("reset: the first weapon", action.ResetSW(&house, nullptr, nullptr, NoCell) && !first.IsReady
		&& first.RechargeTimer.TimeLeft == 1000);
	Unsorted::CurrentFrame = savedFrame;
}

// A particle system that only counts being told to go.
class Smoke : public ParticleSystemClass
{
public:
	void Update() override {}
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
	// ObjectClass slot 91 is pure (no body is converted yet).
	DamageState ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *) override { return DamageState::Unaffected; }
	void UnInit() override { ++Gone; }
	int Gone = 0;
};

void TestRemoveParticleSystems()
{
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	scenario.Waypoints[9] = CellStruct{12, 30};
	static TActionClass action;
	action.Waypoint = 9;

	Smoke onCell;
	Smoke onCellToo;
	Smoke elsewhere;
	Smoke dead;
	onCell.Location = CoordStruct{12 * 256 + 10, 30 * 256 + 250, 500};
	onCellToo.Location = CoordStruct{12 * 256 + 255, 30 * 256, 0};
	elsewhere.Location = CoordStruct{13 * 256, 30 * 256, 0};
	dead.Location = onCell.Location;
	onCell.IsAlive = true;
	onCellToo.IsAlive = true;
	elsewhere.IsAlive = true;
	dead.IsAlive = false;
	ParticleSystemClass * systems[4] = {&onCell, &elsewhere, &dead, &onCellToo};
	{
		Borrowed<ParticleSystemClass *> list(ParticleSystemClass::Array, systems, 4);
		Check("particles: true", action.RemoveParticleSystemsAt(nullptr, nullptr, nullptr, NoCell));
		Check("particles: those on the cell go", onCell.Gone == 1 && onCellToo.Gone == 1);
		Check("particles: the others stay", elsewhere.Gone == 0 && dead.Gone == 0);
	}
	{
		Borrowed<ParticleSystemClass *> list(ParticleSystemClass::Array, systems, 0);
		Check("particles: none at all", action.RemoveParticleSystemsAt(nullptr, nullptr, nullptr, NoCell)
			&& onCell.Gone == 1);
	}
	ScenarioClass::Instance = savedScenario;
}

void TestSpotlights()
{
	static TActionClass action;
	static BuildingTypeClass lit;
	static BuildingTypeClass dark;
	lit.HasSpotlight = true;
	dark.HasSpotlight = false;
	static TriggerClass trigger;
	static TriggerClass other;
	static TagClass tag;
	static TagClass otherTag;
	// A tag's triggers are a chain threaded through the triggers.
	static TriggerClass lone;
	tag.FirstTrigger = &other;
	other.NextTrigger = &trigger;
	otherTag.FirstTrigger = &lone;

	static FakeBuilding good;
	static FakeBuilding noLight;
	static FakeBuilding wrongTag;
	static FakeBuilding inLimbo;
	static FakeBuilding darkType;
	static FakeBuilding noTag;
	static FakeBuilding wrecked;
	static FakeBuildingLight lights[6];
	FakeBuilding * all[7] = {&good, &noLight, &wrongTag, &inLimbo, &darkType, &noTag, &wrecked};
	int next = 0;
	for (FakeBuilding * building : all) {
		building->Health = 100;
		building->IsAlive = true;
		building->IsOnMap = true;
		building->InLimbo = false;
		building->Type = &lit;
		building->AttachedTag = &tag;
		building->Spotlight = building == &noLight ? nullptr : &lights[next++];
	}
	wrongTag.AttachedTag = &otherTag;
	inLimbo.InLimbo = true;
	darkType.Type = &dark;
	noTag.AttachedTag = nullptr;
	wrecked.Health = 0;

	BuildingClass * buildings[7] = {&good, &noLight, &wrongTag, &inLimbo, &darkType, &noTag, &wrecked};
	action.Value = 2;
	{
		Borrowed<BuildingClass *> list(BuildingClass::Array, buildings, 7);
		Check("spotlight: one building takes it", action.SetAttachedSpotlightBehaviour(nullptr, nullptr, &trigger, NoCell)
			&& static_cast<int>(good.Spotlight->BehaviourMode) == 2);
		bool othersUntouched = true;
		for (FakeBuilding * building : all) {
			if (building != &good && building->Spotlight != nullptr
				&& static_cast<int>(building->Spotlight->BehaviourMode) != 0) {
				othersUntouched = false;
			}
		}
		Check("spotlight: the others keep theirs", othersUntouched);
		// Not alive, not on the map.
		good.IsAlive = false;
		action.Value = 1;
		Check("spotlight: a dead building", !action.SetAttachedSpotlightBehaviour(nullptr, nullptr, &trigger, NoCell)
			&& static_cast<int>(good.Spotlight->BehaviourMode) == 2);
		good.IsAlive = true;
		good.IsOnMap = false;
		Check("spotlight: a building off the map", !action.SetAttachedSpotlightBehaviour(nullptr, nullptr, &trigger, NoCell));
		good.IsOnMap = true;
		// A trigger no tag holds.
		static TriggerClass stranger;
		Check("spotlight: a trigger of no tag", !action.SetAttachedSpotlightBehaviour(nullptr, nullptr, &stranger, NoCell));
		// Two buildings with the tag.
		wrongTag.AttachedTag = &tag;
		Check("spotlight: two buildings", action.SetAttachedSpotlightBehaviour(nullptr, nullptr, &other, NoCell)
			&& static_cast<int>(good.Spotlight->BehaviourMode) == 1
			&& static_cast<int>(wrongTag.Spotlight->BehaviourMode) == 1);
	}
	{
		Borrowed<BuildingClass *> list(BuildingClass::Array, buildings, 0);
		Check("spotlight: no buildings", !action.SetAttachedSpotlightBehaviour(nullptr, nullptr, &trigger, NoCell));
	}
	for (FakeBuilding * building : all) {
		building->Spotlight = nullptr;
		building->AttachedTag = nullptr;
		building->Type = nullptr;
	}
	tag.FirstTrigger = nullptr;
	otherTag.FirstTrigger = nullptr;
	other.NextTrigger = nullptr;
}

// A building type that hands out a prepared building.
class Factory : public BuildingTypeClass
{
public:
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		++Asked;
		LastOwner = owner;
		return Product;
	}
	int Asked = 0;
	HouseClass * LastOwner = nullptr;
	BuildingClass * Product = nullptr;
};

void TestSpawnBuilding()
{
	Board board;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	scenario.Waypoints[4] = CellStruct{8, 6};
	static HouseClass house;
	static TActionClass action;
	action.Waypoint = 4;
	std::strcpy(action.TechnoID, "W8UYARD");

	static Factory type;
	std::strcpy(type.ID, "W8UYARD");
	static BuildingTypeClass * types[1] = {&type};
	static FakeBuilding building;
	Borrowed<BuildingTypeClass *> list(BuildingTypeClass::Array, types, 1);

	Check("spawn: no house", !action.SpawnBuilding(nullptr, nullptr, nullptr, NoCell) && type.Asked == 0);
	std::strcpy(action.TechnoID, "NOSUCH");
	Check("spawn: no such type", !action.SpawnBuilding(&house, nullptr, nullptr, NoCell) && type.Asked == 0);
	std::strcpy(action.TechnoID, "W8UYARD");
	type.Product = nullptr;
	Check("spawn: the type makes nothing", !action.SpawnBuilding(&house, nullptr, nullptr, NoCell)
		&& type.Asked == 1 && type.LastOwner == &house);
	// The building cannot be put down: it goes away again.
	type.Product = &building;
	building.ForceCreateResult = false;
	Check("spawn: not placeable", !action.SpawnBuilding(&house, nullptr, nullptr, NoCell)
		&& building.ForceCreates == 1 && building.UnInits == 1 && building.Places == 0);
	// The middle of cell (8, 6), at the cell's height (0).
	Check("spawn: at the waypoint's cell", building.LastForceCreate.X == 8 * 256 + 128
		&& building.LastForceCreate.Y == 6 * 256 + 128 && building.LastForceCreate.Z == 0);
	building.ForceCreateResult = true;
	Check("spawn: placed", action.SpawnBuilding(&house, nullptr, nullptr, NoCell)
		&& building.ForceCreates == 2 && building.UnInits == 1 && building.Places == 1 && !building.LastPlaceCaptured);
	type.Product = nullptr;
	ScenarioClass::Instance = savedScenario;
}

void TestFocusOn()
{
	static TacticalClass tactical;
	tactical.TacticalPos = Point2D{500, 600};
	tactical.TacticalCoord1 = Point2D{77, 88};
	tactical.field_DC = 9.0f;
	// (512, 256, 0): x = (512 * 60) / 2 + (256 * -60) / 2 = 7680, / 256 =
	// 30; y = (512 * 30) / 2 + (256 * 30) / 2 = 11520, / 256 = 45.
	CoordStruct const where{512, 256, 0};
	tactical.FocusOn(&where, 2);
	Check("focus: the target on the map", tactical.Point_D0.X == 30 && tactical.Point_D0.Y == 45);
	Check("focus: the start", tactical.Point_C8.X == 77 && tactical.Point_C8.Y == 88);
	Check("focus: progress and speed", tactical.field_DC == 0.0f && tactical.field_D8 == 0.0075f);
	tactical.FocusOn(&where, 0);
	Check("focus: the slowest", tactical.field_D8 == 0.0015f);
	tactical.FocusOn(&where, 1);
	Check("focus: speed 1", tactical.field_D8 == 0.003f);
	tactical.FocusOn(&where, 3);
	Check("focus: speed 3", tactical.field_D8 == 0.03f);
	tactical.FocusOn(&where, 4);
	Check("focus: the fastest", tactical.field_D8 == 0.06f);
	// A negative X: (-512 * 60) / 2 + (256 * -60) / 2 = -23040, / 256 =
	// -90; y = -7680 + 3840 = -3840, / 256 = -15.
	CoordStruct const west{-512, 256, 0};
	tactical.FocusOn(&west, 2);
	Check("focus: west of the origin", tactical.Point_D0.X == -90 && tactical.Point_D0.Y == -15);
}

void TestTeams()
{
	int const savedInit = Unsorted::ScenarioInit;
	int const savedMode = SessionClass::Instance.GameMode;
	static TeamTypeClass type;
	static TeamTypeClass otherType;
	type.Waypoint = -1;
	otherType.Waypoint = -1;
	static TeamClass team;
	static TeamClass otherTeam;
	static TeamClass empty;
	team.Type = &type;
	otherTeam.Type = &otherType;
	empty.Type = &type;
	FakeFoot a, b, c;
	a.NextTeamMember = &b;
	team.FirstUnit = &a;
	otherTeam.FirstUnit = &c;

	team.FlashMembers(15);
	Check("flash: every member", a.Flashing.DurationRemaining == 15 && b.Flashing.DurationRemaining == 15
		&& c.Flashing.DurationRemaining == 0);
	empty.FlashMembers(15);

	int const savedTeams = TeamClass::Array.Count;
	TeamClass::Array.AddItem(&otherTeam);
	TeamClass::Array.AddItem(&empty);
	TeamClass::Array.AddItem(&team);
	type.FlashAllInstances(40);
	Check("flash all: the type's teams", a.Flashing.DurationRemaining == 40 && b.Flashing.DurationRemaining == 40
		&& c.Flashing.DurationRemaining == 0);
	otherType.FlashAllInstances(7);
	Check("flash all: the other type", c.Flashing.DurationRemaining == 7 && a.Flashing.DurationRemaining == 40);
	while (TeamClass::Array.Count > savedTeams) {
		TeamClass::Array.RemoveItem(TeamClass::Array.Count - 1);
	}
	team.FirstUnit = nullptr;
	otherTeam.FirstUnit = nullptr;

	// CreateTeam.
	static HouseClass owner;
	static HouseClass typeOwner;
	Unsorted::ScenarioInit = 0;
	SessionClass::Instance.GameMode = 0;
	type.Owner = nullptr;
	type.idxHouse = -1;
	type.Max = -1;
	Check("create: no owner anywhere", type.CreateTeam(nullptr) == nullptr);
	type.Owner = &typeOwner;
	int const before = TeamClass::Array.Count;
	TeamClass * made = type.CreateTeam(nullptr);
	Check("create: for the type's owner", made != nullptr && made->Type == &type && made->Owner == &typeOwner
		&& made->unknown_44 == 0 && TeamClass::Array.Count == before + 1);
	TeamClass * const forOwner = type.CreateTeam(&owner);
	Check("create: for the house given", forOwner != nullptr && forOwner->Owner == &owner);
	// The campaign counts the type's instances against Max.
	type.Max = 2;
	type.cntInstances = 2;
	Check("create: the campaign's maximum", type.CreateTeam(&owner) == nullptr);
	type.cntInstances = 1;
	TeamClass * const third = type.CreateTeam(&owner);
	Check("create: below the maximum", third != nullptr);
	// Scenario set-up ignores it.
	type.cntInstances = 5;
	Unsorted::ScenarioInit = 1;
	TeamClass * const fourth = type.CreateTeam(&owner);
	Check("create: during set-up", fourth != nullptr);
	Unsorted::ScenarioInit = 0;
	// Max 0 lets nothing through; a negative Max everything.
	type.Max = 0;
	type.cntInstances = 0;
	Check("create: a maximum of 0", type.CreateTeam(&owner) == nullptr);
	type.Max = -1;
	type.cntInstances = 1000;

	delete made;
	delete forOwner;
	delete third;
	delete fourth;
	Check("create: the teams are gone again", TeamClass::Array.Count == before);
	type.Owner = nullptr;
	SessionClass::Instance.GameMode = savedMode;
	Unsorted::ScenarioInit = savedInit;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// The type destructors announce the death (wave 12t), and
	// RulesClass::PointerGotInvalid hears it: rules that outlive every
	// type, never deleted.
	RulesClass::Instance = new RulesClass;
	TestRatios();
	TestResetSW();
	TestRemoveParticleSystems();
	TestSpotlights();
	TestSpawnBuilding();
	TestFocusOn();
	TestTeams();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
