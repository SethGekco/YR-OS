// Library Gamma 12 (Ares 3.0 and 3.0p1), the seventh batch: the fixes.
// Through gamemd's own functions where a test can reach them (the gap
// generator's radial ring, TechnoClass::SetTarget's burst count,
// HouseClass::UpdateAngerNodes, Gamma 2's cursor data, the type
// constructor's too-long ID box); the other hooks (FootClass's approach,
// the parasite's culling, the free unit, the paradrop, the sonic wave,
// the techno's destructor) are checked by the code review, their answers
// here.

#include "w12n_common.h"

#include "aircraft/aircrafttrackerclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma12.h"
#include "library/gamma2cursor.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "parasite/parasiteclass.h"
#include "platform/window.h"
#include "session/sessionclass.h"
#include "spawn/spawnmanagerclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <string>

using namespace W12n;

namespace {

World * world = nullptr;

struct Flier : FakeAircraft
{
	bool IsInAir() const override { return Air; }
	bool Air = true;
};

void TestGap()
{
	BuildingTypeClass & gap = *new BuildingTypeClass("G12XGAP"); // kept
	CCINIClass ini;
	ini.WriteString("G12XGAP", "GapRadiusInCells", "200");
	ini.WriteString("G12XGAP", "SuperGapRadiusInCells", "300");
	gap.GapGenerator = true;
	gap.GapRadiusInCells = static_cast<char>(200);      // as gamemd's reader keeps it
	gap.SuperGapRadiusInCells = static_cast<char>(300); // 44
	FakeBuilding & building = *new FakeBuilding; // kept
	building.Type = &gap;

	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	Library::Read_Techno_Type(&gap, &ini);
	Check("gamma11: the signed byte", building.GetRadialIndicatorRange() == -56);
	Library::Select(Library::Id::Gamma12);
	Library::Read_Techno_Type(&gap, &ini);
	Check("the radius as read", building.GetRadialIndicatorRange() == 200);
	building.GapSuperCharged = true;
	Check("the super radius as read", building.GetRadialIndicatorRange() == 300);
	building.GapSuperCharged = false;
	BuildingTypeClass & plain = *new BuildingTypeClass("G12XPLAIN"); // kept
	Check("no key: the byte given", Library::Gamma12::Gap_Radius(&plain, 7, false) == 7);
	Library::Clear();
}

void TestCursors()
{
	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	Check("gamma11: Detonate and IvanBomb as gamemd's", Library::Gamma2::Cursor_Data(51) == nullptr
		&& Library::Gamma2::Cursor_Data(38) == nullptr && Library::Gamma2::Cursor_Data(47) != nullptr);
	Library::Select(Library::Id::Gamma12);
	DisplayClass::MouseCursor const * const detonate = Library::Gamma2::Cursor_Data(51);
	DisplayClass::MouseCursor const * const bomb = Library::Gamma2::Cursor_Data(38);
	Check("Detonate animated", detonate != nullptr && detonate->Frame == 299 && detonate->Count == 10
		&& detonate->Interval == 4);
	Check("IvanBomb animated", bomb != nullptr && bomb->Frame == 204 && bomb->Count == 5 && bomb->Interval == 4);
	Library::Clear();
}

void TestBurst()
{
	world->Reset();
	UnitTypeClass & type = *new UnitTypeClass("G12XTANK"); // kept
	HouseClass & house = *new HouseClass; // kept
	Vehicle & unit = *new Vehicle; // kept
	unit.Type = &type;
	unit.Owner = &house;
	FakeBuilding & target = *new FakeBuilding; // kept
	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	unit.CurrentBurstIndex = 2;
	unit.Target = &target;
	unit.TechnoClass::SetTarget(nullptr); // the fake records slot 242
	Check("gamma11: no target, no burst", unit.CurrentBurstIndex == 0);
	Library::Select(Library::Id::Gamma12);
	unit.CurrentBurstIndex = 2;
	unit.Target = &target;
	unit.TechnoClass::SetTarget(nullptr); // the fake records slot 242
	Check("the burst goes on", unit.CurrentBurstIndex == 2);
	unit.CurrentBurstIndex = 0;
	Library::Clear();
}

void TestAnswers()
{
	world->Reset();
	UnitTypeClass & tankType = *new UnitTypeClass("G12XGUARD"); // kept
	UnitTypeClass & harvType = *new UnitTypeClass("G12XHARV");  // kept
	UnitTypeClass & weedType = *new UnitTypeClass("G12XWEED");  // kept
	harvType.Harvester = true;
	weedType.Weeder = true;
	HouseTypeClass & passiveType = *new HouseTypeClass("G12XPASSIVE"); // kept
	HouseTypeClass & activeType = *new HouseTypeClass("G12XACTIVE");   // kept
	passiveType.MultiplayPassive = true;
	HouseClass & self = *new HouseClass; // kept
	HouseClass & friendly = *new HouseClass; // kept
	HouseClass & passive = *new HouseClass; // kept
	HouseClass & active = *new HouseClass; // kept
	self.ArrayIndex = 0;
	friendly.ArrayIndex = 1;
	passive.ArrayIndex = 2;
	active.ArrayIndex = 3;
	self.Allies = 1u << 1;
	self.Type = &activeType;
	friendly.Type = &activeType;
	passive.Type = &passiveType;
	active.Type = &activeType;
	Vehicle & tank = *new Vehicle; // kept
	tank.Type = &tankType;
	tank.Owner = &self;
	Vehicle & other = *new Vehicle; // kept
	other.Type = &tankType;
	Flier & plane = *new Flier; // kept
	WarheadTypeClass & sonic = *new WarheadTypeClass("G12XSONIC"); // kept

	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	tank.CurrentMission = Mission::Guard;
	Check("gamma11: none of them", !Library::Gamma12::Guard_Drops(&tank, &plane)
		&& !Library::Gamma12::Passive_House(&passive) && Library::Gamma12::Free_Unit_Harvests(&tank)
		&& Library::Gamma12::Wave_Walls(&sonic));
	Library::Select(Library::Id::Gamma12);
	Check("guard: an aircraft in the air dropped", Library::Gamma12::Guard_Drops(&tank, &plane));
	plane.Air = false;
	Check("guard: a landed one kept", !Library::Gamma12::Guard_Drops(&tank, &plane));
	plane.Air = true;
	tank.CurrentMission = Mission::Area_Guard;
	Check("area guard: kept", !Library::Gamma12::Guard_Drops(&tank, &plane));
	tank.CurrentMission = Mission::Guard;
	Check("guard: a vehicle kept", !Library::Gamma12::Guard_Drops(&tank, &other));

	// The favourite enemy: the passive house angers the most, the other
	// is picked.
	self.AngerNodes.AddItem(AngerStruct{&passive, 50});
	self.AngerNodes.AddItem(AngerStruct{&active, 10});
	self.UpdateAngerNodes(0, nullptr);
	Check("MultiplayPassive: never the favourite enemy", self.EnemyHouseIndex == 3);
	Library::Select(Library::Id::Gamma11);
	self.UpdateAngerNodes(0, nullptr);
	Check("gamma11: the angriest", self.EnemyHouseIndex == 2);
	Library::Select(Library::Id::Gamma12);
	self.AngerNodes.Clear();

	other.Owner = &friendly;
	Check("an ally's kill", Library::Gamma12::Ally_Kill(&tank, &other));
	other.Owner = &self;
	Check("its own house's kill", Library::Gamma12::Ally_Kill(&tank, &other));
	other.Owner = &active;
	Check("an enemy's kill counts", !Library::Gamma12::Ally_Kill(&tank, &other));

	Check("free unit: a tank area guards", !Library::Gamma12::Free_Unit_Harvests(&tank));
	tank.Type = &harvType;
	Check("free unit: a harvester harvests", Library::Gamma12::Free_Unit_Harvests(&tank));
	tank.Type = &weedType;
	Check("free unit: a weeder harvests", Library::Gamma12::Free_Unit_Harvests(&tank));
	tank.Type = &tankType;

	sonic.Wall = false;
	Check("Wall=no: walls kept", !Library::Gamma12::Wave_Walls(&sonic));
	sonic.Wall = true;
	Check("Wall=yes: walls hurt", Library::Gamma12::Wave_Walls(&sonic));

	UnitTypeClass & cargoType = *new UnitTypeClass("G12XCARGO"); // kept
	Vehicle & cargo = *new Vehicle; // kept
	cargo.Type = &cargoType;
	cargo.Owner = &self;
	cargo.Transporter = &plane;
	plane.Owner = &self;
	Library::Gamma12::Dropped(&plane, &cargo);
	Check("dropped: out of the aircraft", cargo.Transporter == nullptr);
	Library::Clear();
}

int Boxes = 0;
std::string LastBox;

void TestLongIds()
{
	auto const saved = Platform::MessageBoxHandler;
	Platform::MessageBoxHandler = [](void *, char const * text, char const *, unsigned) {
		++Boxes;
		LastBox = text;
		return 1;
	};
	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	new UnitTypeClass("G12X_A_VERY_LONG_ID_INDEED_1"); // kept
	Check("gamma11: no box", Boxes == 0);
	Library::Select(Library::Id::Gamma12);
	new UnitTypeClass("G12X_A_VERY_LONG_ID_INDEED_2"); // kept
	Check("a box naming it", Boxes == 1 && LastBox.find("G12X_A_VERY_LONG_ID_INDEED_2") != std::string::npos);
	new UnitTypeClass("G12X_A_VERY_LONG_ID_INDEED_2"); // kept
	Check("once an ID", Boxes == 1);
	new UnitTypeClass("G12XSHORTENOUGH_24_CHARS"); // kept (24 characters)
	Check("24 characters: none", Boxes == 1);
	Platform::MessageBoxHandler = saved;
	Library::Clear();
}

bool Tracked(TechnoClass * techno)
{
	AircraftTrackerClass & tracker = AircraftTrackerClass::Instance;
	for (auto & row : tracker.TrackerVectors) {
		for (DynamicVectorClass<TechnoClass *> & list : row) {
			if (list.FindItemIndex(techno) != -1) {
				return true;
			}
		}
	}
	return tracker.CurrentVector.FindItemIndex(techno) != -1;
}

void TestTracker()
{
	world->Reset();
	Flier & plane = *new Flier; // kept
	Place(plane, Centre(5, 5));
	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	AircraftTrackerClass::Instance.Add(&plane);
	AircraftTrackerClass::Instance.CurrentVector.AddItem(&plane);
	Library::Gamma12::Forget_Techno(&plane);
	Check("gamma11: still tracked", Tracked(&plane));
	Library::Select(Library::Id::Gamma12);
	Library::Gamma12::Forget_Techno(&plane);
	Check("forgotten everywhere", !Tracked(&plane));
	Library::Clear();
}

void TestWarp()
{
	world->Reset();
	HouseClass & house = *new HouseClass; // kept
	UnitTypeClass & type = *new UnitTypeClass("G12XCARRIER"); // kept
	AircraftTypeClass & spawnType = *new AircraftTypeClass("G12XHORNET"); // kept
	Vehicle & carrier = *new Vehicle; // kept
	carrier.Type = &type;
	carrier.Owner = &house;
	SpawnManagerClass & manager = *new SpawnManagerClass(&carrier, &spawnType, 0, 0, 0); // kept
	SpawnControl & node = *new SpawnControl; // kept
	node.Status = SpawnControl::Idle;
	manager.SpawnedNodes.AddItem(&node);
	carrier.SpawnManager = &manager;
	static char warper; // only compared with null
	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	Library::Gamma12::Warp_Begins(&carrier);
	node.Status = SpawnControl::Dead; // the warp kills it
	carrier.TemporalTargetingMe = reinterpret_cast<TemporalClass *>(&warper);
	Check("gamma11: the frozen one shows its alternate", !Library::Gamma12::Frozen_Docked(&carrier, false));
	Library::Select(Library::Id::Gamma12);
	node.Status = SpawnControl::Idle;
	carrier.TemporalTargetingMe = nullptr;
	Library::Gamma12::Warp_Begins(&carrier);
	node.Status = SpawnControl::Dead;
	carrier.TemporalTargetingMe = reinterpret_cast<TemporalClass *>(&warper);
	Check("frozen: the body it had", Library::Gamma12::Frozen_Docked(&carrier, false));
	Library::Gamma12::Warp_Begins(&carrier); // a second warper joins
	Check("a second warper keeps the count", Library::Gamma12::Frozen_Docked(&carrier, false));
	carrier.TemporalTargetingMe = nullptr;
	Check("free again: its real state", !Library::Gamma12::Frozen_Docked(&carrier, false));
	carrier.TemporalTargetingMe = reinterpret_cast<TemporalClass *>(&warper);
	Check("the record went with the warp", !Library::Gamma12::Frozen_Docked(&carrier, false));
	carrier.TemporalTargetingMe = nullptr;
	carrier.SpawnManager = nullptr;
	Library::Clear();
}

void TestOccupiers()
{
	world->Reset();
	HouseClass & player = *new HouseClass; // kept
	HouseClass & helper = *new HouseClass; // kept
	HouseClass & stranger = *new HouseClass; // kept
	player.ArrayIndex = 0;
	helper.ArrayIndex = 1;
	stranger.ArrayIndex = 2;
	player.IsHumanPlayer = true;
	helper.IsInPlayerControl = true;
	player.Allies = 1u << 1;
	helper.Allies = 1u << 0;
	FakeBuilding & post = *new FakeBuilding; // kept
	post.Owner = &player;
	Vehicle & soldier = *new Vehicle; // kept (only its owner is read)
	soldier.Owner = &helper;
	int const mode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	Check("gamma11: owners apart", !Library::Gamma12::Campaign_Occupier(&post, &soldier));
	Library::Select(Library::Id::Gamma12);
	Check("campaign: the ally's soldier enters", Library::Gamma12::Campaign_Occupier(&post, &soldier));
	soldier.Owner = &stranger;
	stranger.IsInPlayerControl = true;
	Check("not allied: kept out", !Library::Gamma12::Campaign_Occupier(&post, &soldier));
	soldier.Owner = &helper;
	helper.IsInPlayerControl = false;
	Check("a computer's: kept out", !Library::Gamma12::Campaign_Occupier(&post, &soldier));
	helper.IsInPlayerControl = true;
	SessionClass::Instance.GameMode = 1;
	Check("skirmish: kept out", !Library::Gamma12::Campaign_Occupier(&post, &soldier));
	SessionClass::Instance.GameMode = mode;
	Library::Clear();
}

void TestParasite()
{
	world->Reset();
	HouseClass & house = *new HouseClass; // kept
	HouseClass & enemy = *new HouseClass; // kept
	house.ArrayIndex = 0;
	enemy.ArrayIndex = 1;
	UnitTypeClass & type = *new UnitTypeClass("G12XSQUID"); // kept
	Vehicle & squid = *new Vehicle; // kept
	Vehicle & ship = *new Vehicle; // kept
	squid.Type = &type;
	ship.Type = &type;
	squid.Owner = &house;
	ship.Owner = &house;
	ParasiteClass & parasite = *new ParasiteClass(&squid); // kept
	parasite.Victim = &ship;
	squid.ParasiteImUsing = &parasite;
	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	Check("gamma11: the kill counts", !Library::Gamma12::Parasite_Ally_Kill(&ship, &squid));
	Library::Select(Library::Id::Gamma12);
	Check("its own house's victim: none", Library::Gamma12::Parasite_Ally_Kill(&ship, &squid));
	ship.Owner = &enemy;
	Check("an enemy victim: counts", !Library::Gamma12::Parasite_Ally_Kill(&ship, &squid));
	ship.Owner = &house;
	parasite.Victim = nullptr;
	Check("not its victim: counts", !Library::Gamma12::Parasite_Ally_Kill(&ship, &squid));
	squid.ParasiteImUsing = nullptr;
	Library::Clear();
}

void TestSpawnAlt()
{
	UnitTypeClass & plain = *new UnitTypeClass("G12XPLAINALT"); // kept
	UnitTypeClass & turreted = *new UnitTypeClass("G12XTURALT"); // kept
	turreted.Turret = true;
	turreted.NoSpawnAlt = true;
	plain.NoSpawnAlt = true;
	Library::Clear();
	Library::Select(Library::Id::Gamma12);
	Check("no Turret=: gamemd's slot", Library::Gamma12::Spawn_Alt_Voxel(&plain, &plain.TurretVoxel) == &plain.TurretVoxel);
	Check("a missing WO pair is no failure", Library::Gamma12::Load_Spawn_Alt(&turreted, "G12XNOSUCHIMAGE"));
	Check("turreted without a pair: the body", Library::Gamma12::Spawn_Alt_Voxel(&turreted, &turreted.TurretVoxel)
		== &turreted.MainVoxel);
	Library::Select(Library::Id::Gamma11);
	Check("gamma11: the turret's slot", Library::Gamma12::Spawn_Alt_Voxel(&turreted, &turreted.TurretVoxel)
		== &turreted.TurretVoxel);
	Library::Clear();
}

} // namespace

int main()
{
	world = new World;
	TestGap();
	TestCursors();
	TestBurst();
	TestAnswers();
	TestLongIds();
	TestTracker();
	TestWarp();
	TestOccupiers();
	TestParasite();
	TestSpawnAlt();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
