// A techno taken off the map: the Limbo chain (wave 12a).
// VERIFIES 0x65AA80 (RadioClass::Limbo)
// VERIFIES 0x6F6AC0 (TechnoClass::Limbo)
// VERIFIES 0x4DB260 (FootClass::Limbo)
// VERIFIES 0x51DF10 (InfantryClass::Limbo)
//
// Expected values by hand from the disassembly. Each body is called by its
// qualified name on a fake whose slots the body calls are recorders: the
// sight (291), the gap (262), the threat value (176), the radar (294), the
// stop (320) and, on the locomotor, ILocomotion slots 39, 43 and 44; the
// passengers' SetTarget and the sensors (315) are tests/fakes.h's
// recorders. The rest runs converted and separately verified code and is
// read through its effects: the links' NotifyUnlink (0x65ACE0), the
// owner's loss (0x5025F0), the bomb detectors (0x4390D0), the threat
// estimates (0x481870), the blocked neighbours, the aircraft tracker
// (0x4135D0) and ObjectClass's limbo (0x5F4D30). The shroud pictures
// (RevealArea3, 0x567DA0) and the sound handles' ends (0x406060,
// 0x405FD0) have no audio system or picture to show here; they run.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "aircraft/aircrafttrackerclass.h"
#include "bomb/bomblistclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "locomotion/locomotionclass.h"
#include "runtime/fixes.h"
#include "unittype/unittypeclass.h"

#include <string>

using namespace W10a;

namespace {

std::string order;

// TechnoClass's slots the body calls, recorded in `order`.
template<class Base>
class Leaver : public Base
{
public:
	void vt_entry_48C(bool outer, bool unused, bool forHouse, HouseClass * house) override
	{
		order += 'S';
		SightArgs = (outer ? 4 : 0) | (unused ? 2 : 0) | (forHouse ? 1 : 0);
		SightHouse = house;
	}
	void DestroyGap() override { order += 'G'; }
	int GetThreatValue() const override { return Threat; }
	void RadarTrackingStop() override { order += 'R'; }
	int SightArgs = -1;
	HouseClass * SightHouse = nullptr;
	int Threat = 0;
};

// A foot's stop (slot 320) as well.
template<class Base>
class FootLeaver : public Leaver<Base>
{
public:
	void StopMoving() override { order += 'M'; }
};

// The locomotor's three slots.
class Loco : public FakeLocomotion
{
public:
	void OPENYR_SYSTEM_CALL Mark_All_Occupation_Bits(MarkType mark) override
	{
		order += 'O';
		LastMark = static_cast<int>(mark);
	}
	void OPENYR_SYSTEM_CALL Stop_Movement_Animation() override { order += 'A'; }
	void OPENYR_SYSTEM_CALL Limbo() override { order += 'L'; }
	int LastMark = -1;
};

int Sum(HouseClass const & house)
{
	int sum = 0;
	for (auto const & row : house.ThreatPosedEstimates) {
		for (auto value : row) {
			sum += static_cast<int>(value);
		}
	}
	return sum;
}

HouseClass * houses[2];

void Houses(HouseClass & own, HouseClass & enemy)
{
	static HouseTypeClass country;
	own.ArrayIndex = 0;
	own.Type = &country;
	enemy.ArrayIndex = 1;
	enemy.Type = &country;
	houses[0] = &own;
	houses[1] = &enemy;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;
}

void TestRadio()
{
	static HouseClass own;
	static HouseClass enemy;
	Houses(own, enemy);
	static UnitTypeClass type;
	FakeUnit unit;
	FakeUnit partner;
	unit.Type = &type;
	unit.Owner = &own;
	partner.Type = &type;
	partner.Owner = &own;
	unit.InLimbo = false;
	partner.InLimbo = false;
	unit.RadioLinks.Items[0] = &partner;
	partner.RadioLinks.Items[0] = &unit;
	Game::IsActive = true;

	bool const result = unit.RadioClass::Limbo();
	Check("radio: the link hears NotifyUnlink", partner.RadioCommandsReceived == 1
		&& partner.LastRadioCommandReceived == RadioCommand::NotifyUnlink);
	Check("radio: both ends forget the link", unit.RadioLinks.Items[0] == nullptr && partner.RadioLinks.Items[0] == nullptr);
	Check("radio: ObjectClass's body: in limbo, true", result && unit.InLimbo);

	// In limbo already: no word to the links; ObjectClass's false.
	unit.RadioLinks.Items[0] = &partner;
	partner.RadioLinks.Items[0] = &unit;
	bool const again = unit.RadioClass::Limbo();
	Check("radio in limbo: nothing sent, false", !again && partner.RadioCommandsReceived == 1
		&& unit.RadioLinks.Items[0] == &partner);
	unit.RadioLinks.Items[0] = nullptr;
	partner.RadioLinks.Items[0] = nullptr;
	Game::IsActive = false;
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
}

void TestTechno(World & world)
{
	static HouseClass own;
	static HouseClass enemy;
	Houses(own, enemy);
	static UnitTypeClass type;
	type.RevealToAll = true;
	type.GapGenerator = true;
	type.BombSight = 3;
	type.OpenTopped = true;
	type.ResourceGatherer = true;
	type.DontScore = true;
	HouseClass::CurrentPlayer = &enemy;
	own.CountResourceGatherers = 3;

	FootLeaver<FakeUnit> unit;
	unit.Type = &type;
	unit.Owner = &own;
	unit.InLimbo = false;
	unit.Location = CoordStruct{13 * 256 + 128, 13 * 256 + 128, 0};
	unit.LastMapCoords = CellStruct{2, 2};
	BombListClass::Instance.Detectors.Clear();
	BombListClass::Instance.Detectors.AddItem(&unit);

	// The passengers: two feet, then a building (not a foot), then a foot
	// after it.
	FakeInfantry first;
	FakeInfantry second;
	FakeBuilding third;
	FakeInfantry fourth;
	unit.Passengers.FirstPassenger = &first;
	first.NextObject = &second;
	second.NextObject = &third;
	third.NextObject = &fourth;

	// The threat: 40 recorded at LastMapCoords (2, 2) (estimate block
	// [1][1]), 40 more at the cell of its position (13, 13) (block [4][4]),
	// three blocks apart.
	unit.Threat = 9;
	unit.ThreatPosed = 40;
	world.At(2, 2).UpdateThreat(0, 40);
	world.At(13, 13).UpdateThreat(0, 40);
	Check("techno: the threat set up", enemy.ThreatPosedEstimates[1][1] == 40 && enemy.ThreatPosedEstimates[4][4] == 40);

	unit.IsRadarTracked = true;
	unit.IsTurretRotateSoundPlaying = 0;
	unit.TurretIsRotating = 1;
	unit.IsGattlingSoundPlaying = true;
	unit.unknown_4BC = 5;
	unit.IsUnusedGattlingSoundPlaying = true;
	unit.unknown_4D8 = 6;
	Game::IsActive = true;
	order.clear();

	bool const result = unit.TechnoClass::Limbo();
	Check("techno: sight, gap, radar in that order", order == "SGR");
	Check("techno: RevealToAll takes the sight back for the player too", unit.SightArgs == 1 && unit.SightHouse == &enemy);
	Check("techno: no longer a bomb detector", BombListClass::Instance.Detectors.Count == 0);
	Check("techno: the open-topped passengers drop their targets while they are feet", first.TargetsSet == 1
		&& first.LastTargetSet == nullptr && second.TargetsSet == 1 && third.TargetsSet == 0 && fourth.TargetsSet == 0);
	Check("techno: the owner registers the loss", own.CountResourceGatherers == 2);
	Check("techno: a foot's threat leaves LastMapCoords' block", enemy.ThreatPosedEstimates[1][1] == 0
		&& enemy.ThreatPosedEstimates[4][4] == 40 && unit.ThreatPosed == 0);
	Check("techno: the turret sound: playing, not rotating", unit.IsTurretRotateSoundPlaying == 1 && unit.TurretIsRotating == 0);
	Check("techno: the gattling sounds off", !unit.IsGattlingSoundPlaying && unit.unknown_4BC == 0
		&& !unit.IsUnusedGattlingSoundPlaying && unit.unknown_4D8 == 0);
	Check("techno: RadioClass's and ObjectClass's bodies: in limbo, true", result && unit.InLimbo);

	// In limbo already: nothing at all, false.
	order.clear();
	unit.ThreatPosed = 40;
	own.CountResourceGatherers = 2;
	bool const again = unit.TechnoClass::Limbo();
	Check("techno in limbo: nothing, false", !again && order.empty() && unit.ThreatPosed == 40
		&& own.CountResourceGatherers == 2);

	// A plain type: the sight for no house; no gap, no detector list, no
	// passengers told; no threat (value 0): the recorded one stays; not
	// tracked by the radar.
	static UnitTypeClass plain;
	plain.DontScore = true;
	unit.Type = &plain;
	unit.InLimbo = false;
	unit.Threat = 0;
	unit.IsRadarTracked = false;
	BombListClass::Instance.Detectors.AddItem(&unit);
	order.clear();
	unit.TechnoClass::Limbo();
	Check("plain: the sight alone", order == "S" && unit.SightArgs == 0 && unit.SightHouse == nullptr);
	Check("plain: still a detector, the passengers untold", BombListClass::Instance.Detectors.Count == 1
		&& first.TargetsSet == 1);
	Check("plain: no threat taken off", unit.ThreatPosed == 40 && enemy.ThreatPosedEstimates[4][4] == 40);
	BombListClass::Instance.Detectors.Clear();

	// No type: straight to RadioClass's body.
	unit.Type = nullptr;
	unit.InLimbo = false;
	order.clear();
	bool const typeless = unit.TechnoClass::Limbo();
	Check("no type: nothing but the limbo", typeless && order.empty() && unit.InLimbo);

	// A building (not a foot): the threat leaves the cell it stands in.
	static BuildingTypeClass buildingType;
	buildingType.DontScore = true;
	Leaver<FakeBuilding> building;
	building.Type = &buildingType;
	building.Owner = &own;
	building.InLimbo = false;
	building.Location = CoordStruct{13 * 256 + 128, 13 * 256 + 128, 0};
	building.Threat = 1;
	building.ThreatPosed = 40;
	order.clear();
	building.TechnoClass::Limbo();
	Check("building: the threat leaves its own cell's block", enemy.ThreatPosedEstimates[4][4] == 0
		&& building.ThreatPosed == 0 && Sum(enemy) == 0);
	Check("building: sight only", order == "S");

	unit.Passengers.FirstPassenger = nullptr;
	first.NextObject = nullptr;
	second.NextObject = nullptr;
	third.NextObject = nullptr;
	HouseClass::CurrentPlayer = nullptr;
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	Game::IsActive = false;
}

void TestFoot(World & world)
{
	static HouseClass own;
	static HouseClass enemy;
	Houses(own, enemy);
	static UnitTypeClass type;
	type.SensorsSight = 2;
	type.DontScore = true;

	FootLeaver<FakeUnit> unit;
	unit.Type = &type;
	unit.Owner = &own;
	unit.InLimbo = false;
	unit.Location = CoordStruct{9 * 256 + 128, 9 * 256 + 128, 0};
	unit.LastMapCoords = CellStruct{5, 5};
	Loco loco;
	unit.Locomotor = &loco;
	for (int y = 3; y <= 7; ++y) {
		for (int x = 3; x <= 7; ++x) {
			world.At(x, y).BlockedNeighbours = 2;
		}
	}
	// In the aircraft tracker: its last flight cell is (9, 9), the list of
	// column 9 and row 9 (the world's bounds give one cell a column).
	AircraftTrackerClass::Instance.Add(&unit);
	Check("foot: tracked at (9, 9)", unit.LastFlightMapCoords.X == 9 && unit.LastFlightMapCoords.Y == 9
		&& AircraftTrackerClass::Instance.TrackerVectors[9][9].Count == 1);
	Game::IsActive = true;
	order.clear();

	bool const result = unit.FootClass::Limbo();
	bool ring = true;
	for (int y = 3; y <= 7; ++y) {
		for (int x = 3; x <= 7; ++x) {
			bool const around = x >= 4 && x <= 6 && y >= 4 && y <= 6 && !(x == 5 && y == 5);
			ring = ring && world.At(x, y).BlockedNeighbours == (around ? 1 : 2);
		}
	}
	Check("foot: the eight cells around LastMapCoords block one less", ring);
	Check("foot: stop, occupation off, locomotor limbo, then TechnoClass's sight", order == "MOLS"
		&& loco.LastMark == static_cast<int>(MarkType::Up));
	Check("foot: the sensors off at the no-cell value", unit.SensorsRemoved == 1
		&& unit.LastSensorsCell.X == Jumpjet_NoCell.X && unit.LastSensorsCell.Y == Jumpjet_NoCell.Y);
	Check("foot: out of the aircraft tracker", AircraftTrackerClass::Instance.TrackerVectors[9][9].Count == 0
		&& unit.LastFlightMapCoords.X == 0 && unit.LastFlightMapCoords.Y == 0);
	Check("foot: TechnoClass's body: in limbo, true", result && unit.InLimbo);

	// The neighbour count is a byte: 0 wraps to 255. During scenario
	// set-up no stop; no locomotor; no sensors; a last flight cell equal
	// to the no-cell value: the tracker is not asked.
	static UnitTypeClass plain;
	plain.DontScore = true;
	unit.Type = &plain;
	unit.InLimbo = false;
	unit.Locomotor = nullptr;
	unit.LastMapCoords = CellStruct{10, 10};
	world.At(11, 11).BlockedNeighbours = 0;
	AircraftTrackerClass::Instance.TrackerVectors[0][0].AddItem(&unit);
	unit.LastFlightMapCoords = Jumpjet_NoCell;
	Unsorted::ScenarioInit = 1;
	order.clear();
	unit.FootClass::Limbo();
	Check("set-up: no stop, no locomotor: TechnoClass's sight only", order == "S");
	Check("set-up: a byte that wraps", world.At(11, 11).BlockedNeighbours == 255);
	Check("set-up: no sensors", unit.SensorsRemoved == 1);
	Check("set-up: the tracker left alone", AircraftTrackerClass::Instance.TrackerVectors[0][0].Count == 1);
	AircraftTrackerClass::Instance.TrackerVectors[0][0].Clear();
	Unsorted::ScenarioInit = 0;

	// In limbo already: nothing but the rest of the chain (nothing), false.
	order.clear();
	world.At(4, 4).BlockedNeighbours = 1;
	bool const again = unit.FootClass::Limbo();
	Check("foot in limbo: nothing, false", !again && order.empty() && world.At(4, 4).BlockedNeighbours == 1);

	world.Reset();
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	Game::IsActive = false;
}

void TestInfantry(World & world)
{
	static HouseClass own;
	static HouseClass enemy;
	Houses(own, enemy);
	static InfantryTypeClass type;
	type.DontScore = true;

	FootLeaver<FakeInfantry> soldier;
	soldier.Type = &type;
	soldier.Owner = &own;
	soldier.InLimbo = false;
	soldier.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	soldier.LastMapCoords = CellStruct{5, 5};
	Loco loco;
	soldier.Locomotor = &loco;
	soldier.unknown_int_6E8 = 1;
	soldier.Crawling = true;
	soldier.SequenceAnim = Sequence::Prone;
	world.At(4, 4).BlockedNeighbours = 3;
	Game::IsActive = true;
	order.clear();

	bool const result = soldier.InfantryClass::Limbo();
	Check("infantry: the movement animation stops first, then FootClass's body", order == "AMOLS");
	Check("infantry: neither land nor water, not crawling, Ready", soldier.unknown_int_6E8 == 2 && !soldier.Crawling
		&& soldier.SequenceAnim == Sequence::Ready);
	Check("infantry: FootClass's body ran", world.At(4, 4).BlockedNeighbours == 2 && result && soldier.InLimbo);

	// Without a locomotor the executable raises E_POINTER; FIX
	// InfantryNullLocomotor sets the fields all the same.
	if constexpr (Fixes::Enabled) {
		soldier.Locomotor = nullptr;
		soldier.InLimbo = true;
		soldier.unknown_int_6E8 = 0;
		soldier.Crawling = true;
		soldier.SequenceAnim = Sequence::Prone;
		order.clear();
		bool const again = soldier.InfantryClass::Limbo();
		Check("infantry without a locomotor, in limbo: the fields, nothing else, false (fix)", !again && order.empty()
			&& soldier.unknown_int_6E8 == 2 && !soldier.Crawling && soldier.SequenceAnim == Sequence::Ready);
	}
	soldier.Locomotor = nullptr;

	world.Reset();
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	Game::IsActive = false;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	TestRadio();
	TestTechno(world);
	TestFoot(world);
	TestInfantry(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
