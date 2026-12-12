// VERIFIES 0x703B10 (TechnoClass::IsAtBridgeHead)
// VERIFIES 0x703CC0 (TechnoClass::IsAtBridgeBody)
// VERIFIES 0x703E70 (TechnoClass::CountBridgeTilesBehind)
// VERIFIES 0x704000 (TechnoClass::IsAtTunnelMouth)
// VERIFIES 0x704240 (TechnoClass::GetCliffBehind)
// VERIFIES 0x6FCD40 (TechnoClass::Stun)
// VERIFIES 0x707D20 (TechnoClass::GetCrew)
// VERIFIES 0x740EE0 (UnitClass::GetCrew)
// VERIFIES 0x6B7100 (SpawnManagerClass::KillNodes)
// VERIFIES 0x6B7BB0 (SpawnManagerClass::ResetTarget)
// VERIFIES 0x6B7C60 (SpawnManagerClass::UnlinkPointer)
// VERIFIES 0x6EC3A0 (TeamClass::ScanLimit)
// VERIFIES 0x736C10 (UnitClass::UpdateEdgeOfWorld)
// VERIFIES 0x740E80 (UnitClass::APCOpenDoor)
// The five cell scans of slot 187 (bridge head, bridge body, bridge tiles
// behind, tunnel mouth, cliff behind), Stun, GetCrew with UnitClass's
// thunk, the spawn manager's three "spawns are gone" methods, the team's
// scan limit and the unit's map edge and door. Expected values are worked
// out by hand from the pseudocode. The crew's random draw is compared with
// a twin generator of the same seed (one RandomRanged(0, 99)).
#include "alpha2_rail.h"
#include "alpha3_side.h"
#include "fakes.h"
#include "w12a_typerules.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "kamikaze/kamikaze.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "spawn/spawnmanagerclass.h"
#include "team/teamclass.h"
#include "trigger/destroyedobjects.h"
#include "tube/tubeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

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

// The scenario, the rules and a house, alive until the program ends (the
// type objects of the tests are made after it and so die before it).
struct World
{
	World()
	{
		ScenarioClass::Instance = &Scenario;
		RulesClass::Instance = &Rules;
	}
	ScenarioClass Scenario;
	RulesClass Rules;
	HouseClass House;
};

World & TheWorld()
{
	static World world;
	return world;
}

// A 512 x 512 map with cells only where the test asks for them.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(96)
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
			slot = &Storage[static_cast<std::size_t>(Used++)];
			slot->MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
		}
		return *slot;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
};

// Puts `object` in the middle of a cell.
template<class T>
void Stand(T & object, int x, int y)
{
	object.Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

void MakeTunnel(CellClass & cell)
{
	cell.TubeIndex = 0;
	cell.Land = LandType::Tunnel;
}

void ClearTunnel(CellClass & cell)
{
	cell.TubeIndex = -1;
	cell.Land = LandType::Clear;
}

// 0x703B10 and 0x703CC0 differ in the flag only.
void TestBridgePart(char const * name, unsigned part, bool (TechnoClass::*test)() const)
{
	Board board;
	FakeTechno techno;
	Stand(techno, 10, 10);
	CellClass & here = board.At(10, 10);
	CellClass & north = board.At(10, 9);
	CellClass & east = board.At(11, 10);
	CellClass & south = board.At(10, 11);
	CellClass & west = board.At(9, 10);
	char text[96];
	auto const expect = [&](char const * what, bool wanted) {
		std::snprintf(text, sizeof text, "%s: %s", name, what);
		Check(text, (techno.*test)() == wanted);
	};
	unsigned const direction = 0x800;

	expect("no flags", false);
	// Any other flag is not the part.
	here.Flags = ~(part) & ~direction;
	expect("other flags only", false);
	here.Flags = part;
	expect("own cell", true);
	techno.OnBridge = true;
	expect("own cell, but on the bridge", false);
	techno.OnBridge = false;
	here.Flags = 0;

	// South and north count with the direction flag, west and east without.
	south.Flags = part;
	expect("south without the direction flag", false);
	south.Flags = part | direction;
	expect("south with the direction flag", true);
	south.Flags = direction;
	expect("south with the direction flag alone", false);
	south.Flags = 0;

	north.Flags = part;
	expect("north without the direction flag", false);
	north.Flags = part | direction;
	expect("north with the direction flag", true);
	north.Flags = 0;

	west.Flags = part | direction;
	expect("west with the direction flag", false);
	west.Flags = part;
	expect("west without the direction flag", true);
	west.Flags = 0;

	east.Flags = part | direction;
	expect("east with the direction flag", false);
	east.Flags = part;
	expect("east without the direction flag", true);
	east.Flags = 0;

	// The diagonal neighbours are not asked.
	board.At(11, 11).Flags = part | direction;
	board.At(9, 9).Flags = part;
	expect("diagonals", false);
}

void TestBridgeTiles()
{
	int const savedSet = IsometricTileTypeClass::BridgeSet;
	IsometricTileTypeClass::BridgeSet = 100; // tiles 106..115 count
	{
		Board board;
		FakeTechno techno;
		Stand(techno, 10, 10);
		CellClass & here = board.At(10, 10);
		CellClass & east = board.At(11, 10);
		CellClass & south = board.At(10, 11);
		CellClass & southEast = board.At(11, 11);
		board.At(10, 9);
		board.At(9, 10);

		south.IsoTileTypeIndex = 106;
		east.IsoTileTypeIndex = 115;
		southEast.IsoTileTypeIndex = 110;
		Check("tiles: neither head nor body answers 0", techno.CountBridgeTilesBehind() == 0);
		here.Flags = 0x100;
		Check("tiles: head, all three", techno.CountBridgeTilesBehind() == 2);
		here.Flags = 0x400;
		Check("tiles: body, all three", techno.CountBridgeTilesBehind() == 2);
		east.IsoTileTypeIndex = 0;
		Check("tiles: south and south-east", techno.CountBridgeTilesBehind() == 2);
		south.IsoTileTypeIndex = 0;
		Check("tiles: south-east alone", techno.CountBridgeTilesBehind() == 1);
		east.IsoTileTypeIndex = 115;
		southEast.IsoTileTypeIndex = 0;
		Check("tiles: east alone", techno.CountBridgeTilesBehind() == 1);
		south.IsoTileTypeIndex = 106;
		Check("tiles: south and east share one", techno.CountBridgeTilesBehind() == 1);
		// The edges of the range.
		south.IsoTileTypeIndex = 105;
		east.IsoTileTypeIndex = 116;
		southEast.IsoTileTypeIndex = 105;
		Check("tiles: 105 and 116 are outside", techno.CountBridgeTilesBehind() == 0);
		southEast.IsoTileTypeIndex = 115;
		Check("tiles: 115 is the last", techno.CountBridgeTilesBehind() == 1);
		southEast.IsoTileTypeIndex = 116;
		east.IsoTileTypeIndex = 106;
		Check("tiles: 106 is the first", techno.CountBridgeTilesBehind() == 1);
		// The own cell's tile is not looked at.
		south.IsoTileTypeIndex = 0;
		east.IsoTileTypeIndex = 0;
		southEast.IsoTileTypeIndex = 0;
		here.IsoTileTypeIndex = 110;
		Check("tiles: the own tile does not count", techno.CountBridgeTilesBehind() == 0);

		// 0xFFFF and 0xFF never count, wherever the set starts.
		IsometricTileTypeClass::BridgeSet = 0xFFFF - 10;
		south.IsoTileTypeIndex = 0xFFFF;
		east.IsoTileTypeIndex = 0xFFFF;
		southEast.IsoTileTypeIndex = 0xFFFF;
		Check("tiles: 0xFFFF is no tile", techno.CountBridgeTilesBehind() == 0);
		southEast.IsoTileTypeIndex = 0xFFFE;
		Check("tiles: 0xFFFE is one", techno.CountBridgeTilesBehind() == 1);
		IsometricTileTypeClass::BridgeSet = 0xFF - 10;
		south.IsoTileTypeIndex = 0xFF;
		east.IsoTileTypeIndex = 0xFF;
		southEast.IsoTileTypeIndex = 0xFF;
		Check("tiles: 0xFF is no tile", techno.CountBridgeTilesBehind() == 0);
		south.IsoTileTypeIndex = 0xFE;
		southEast.IsoTileTypeIndex = 0xFE;
		Check("tiles: 0xFE is one", techno.CountBridgeTilesBehind() == 2);

		// Library Alpha 2 (RockPatch 1.05, TrainBridgeSet): the rail set's
		// tiles count as the concrete set's (here at 200: 206 .. 215).
		IsometricTileTypeClass::BridgeSet = 100;
		south.IsoTileTypeIndex = 206;
		east.IsoTileTypeIndex = 215;
		southEast.IsoTileTypeIndex = 0;
		Check("tiles: rail tiles without the library", techno.CountBridgeTilesBehind() == 0);
		Alpha2Rail::Choose(200);
		Check("tiles alpha2: the rail set's first and last", techno.CountBridgeTilesBehind() == 1);
		south.IsoTileTypeIndex = 205;
		east.IsoTileTypeIndex = 216;
		southEast.IsoTileTypeIndex = 210;
		Check("tiles alpha2: 205 and 216 outside, 210 in", techno.CountBridgeTilesBehind() == 1);
		southEast.IsoTileTypeIndex = 110;
		Check("tiles alpha2: the concrete set still", techno.CountBridgeTilesBehind() == 1);
		Library::Clear();
	}
	IsometricTileTypeClass::BridgeSet = savedSet;
}

void TestTunnelMouth()
{
	int const savedTubes = TubeClass::ArrayCount;
	short const savedInvalidTube = MapClass::InvalidCell.TubeIndex;
	LandType const savedInvalidLand = MapClass::InvalidCell.Land;
	TubeClass::ArrayCount = 1;
	{
		Board board;
		FakeTechno techno;
		Stand(techno, 10, 10);
		// Everything within two steps north and west, so that no lookup
		// leaves the board.
		for (int y = 6; y <= 10; ++y) {
			for (int x = 6; x <= 10; ++x) {
				board.At(x, y);
			}
		}
		CellClass & here = board.At(10, 10);
		CellClass & north = board.At(10, 9);
		CellClass & west = board.At(9, 10);

		Check("tunnel: none", !techno.IsAtTunnelMouth());
		MakeTunnel(here);
		Check("tunnel: the own cell alone is no mouth", !techno.IsAtTunnelMouth());
		MakeTunnel(board.At(10, 8));
		Check("tunnel: own cell and two north", techno.IsAtTunnelMouth());
		techno.OnBridge = true;
		Check("tunnel: not from the bridge", !techno.IsAtTunnelMouth());
		techno.OnBridge = false;
		TubeClass::ArrayCount = 0;
		Check("tunnel: a tube index past the list is no tunnel", !techno.IsAtTunnelMouth());
		TubeClass::ArrayCount = 1;
		ClearTunnel(board.At(10, 8));
		MakeTunnel(board.At(8, 10));
		Check("tunnel: own cell and two west", techno.IsAtTunnelMouth());
		ClearTunnel(board.At(8, 10));
		// One step away is not two.
		MakeTunnel(north);
		MakeTunnel(west);
		Check("tunnel: neighbours one step away do not answer", !techno.IsAtTunnelMouth());
		// The own cell goes first: with it found, the cells two steps
		// from the north neighbour are not asked.
		MakeTunnel(board.At(10, 7));
		MakeTunnel(board.At(8, 9));
		Check("tunnel: the own cell is found before the north one", !techno.IsAtTunnelMouth());
		ClearTunnel(here);
		// Now the north neighbour (10, 9) is the found cell: (10, 7) and
		// (8, 9) are its two-step cells.
		Check("tunnel: from the north neighbour", techno.IsAtTunnelMouth());
		ClearTunnel(board.At(10, 7));
		Check("tunnel: from the north neighbour, two west", techno.IsAtTunnelMouth());
		ClearTunnel(board.At(8, 9));
		Check("tunnel: the north neighbour alone", !techno.IsAtTunnelMouth());
		// North goes before west: the west neighbour's cells (9, 8) and
		// (7, 10) are not asked while north is a tunnel.
		MakeTunnel(board.At(9, 8));
		MakeTunnel(board.At(7, 10));
		Check("tunnel: north is found before west", !techno.IsAtTunnelMouth());
		ClearTunnel(north);
		Check("tunnel: from the west neighbour", techno.IsAtTunnelMouth());
		ClearTunnel(board.At(9, 8));
		Check("tunnel: from the west neighbour, two west", techno.IsAtTunnelMouth());
		ClearTunnel(board.At(7, 10));
		Check("tunnel: the west neighbour alone", !techno.IsAtTunnelMouth());
		ClearTunnel(west);

		// A cell off the map is the shared invalid cell: with that one a
		// tunnel, two steps north of (20, 0) answers yes.
		MakeTunnel(MapClass::InvalidCell);
		FakeTechno edge;
		Stand(edge, 20, 0);
		MakeTunnel(board.At(20, 0));
		board.At(19, 0);
		board.At(18, 0);
		Check("tunnel: the invalid cell answers off the map", edge.IsAtTunnelMouth());
		// The cell 0,0 stands for "nothing found": a tunnel there is none.
		FakeTechno corner;
		Stand(corner, 0, 0);
		MakeTunnel(board.At(0, 0));
		Check("tunnel: found at 0,0 counts as not found", !corner.IsAtTunnelMouth());
	}
	TubeClass::ArrayCount = savedTubes;
	MapClass::InvalidCell.TubeIndex = savedInvalidTube;
	MapClass::InvalidCell.Land = savedInvalidLand;
}

void TestCliff()
{
	Board board;
	FakeTechno techno;
	Stand(techno, 10, 10);
	CellClass & here = board.At(10, 10);
	CellClass & oneStep = board.At(11, 11);
	CellClass & twoSteps = board.At(12, 12);
	Check("cliff: flat", techno.GetCliffBehind() == 0);
	oneStep.Level = 3;
	Check("cliff: three levels up is none", techno.GetCliffBehind() == 0);
	oneStep.Level = 4;
	Check("cliff: four levels up at one step", techno.GetCliffBehind() == 2);
	twoSteps.Level = 4;
	Check("cliff: at two steps wins", techno.GetCliffBehind() == 1);
	oneStep.Level = 0;
	Check("cliff: at two steps alone", techno.GetCliffBehind() == 1);
	twoSteps.Level = 3;
	Check("cliff: three levels at two steps", techno.GetCliffBehind() == 0);
	// Measured from the own cell's level.
	here.Level = 2;
	oneStep.Level = 6;
	twoSteps.Level = 5;
	Check("cliff: from level 2 to 6", techno.GetCliffBehind() == 2);
	oneStep.Level = 5;
	Check("cliff: from level 2 to 5", techno.GetCliffBehind() == 0);
	// Downhill is no cliff.
	here.Level = 9;
	oneStep.Level = 0;
	twoSteps.Level = 0;
	Check("cliff: downhill", techno.GetCliffBehind() == 0);
	here.Level = 0;
	oneStep.Level = 9;
	twoSteps.Level = 9;
	techno.OnBridge = true;
	Check("cliff: not from the bridge", techno.GetCliffBehind() == 0);
	// The other neighbours are not asked.
	techno.OnBridge = false;
	oneStep.Level = 0;
	twoSteps.Level = 0;
	board.At(10, 11).Level = 9;
	board.At(11, 10).Level = 9;
	board.At(9, 9).Level = 9;
	Check("cliff: only south-east", techno.GetCliffBehind() == 0);
}

void TestStun()
{
	static AircraftTypeClass planeType;
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 300;
	// A plain techno: target and destination dropped, every radio link
	// told, the spawns killed, the target reset, gone from the map for
	// good and deselected.
	{
		FakeTechno techno;
		FakeTechno contact;
		FakeObject target;
		FakeAircraft docked;
		docked.Type = &planeType;
		techno.Health = 10;
		techno.IsAlive = true;
		techno.RadioLinks.Items[0] = &contact;
		contact.RadioLinks.Items[0] = &techno;
		SpawnControl node{};
		node.Status = SpawnControl::Idle;
		node.Unit = &docked;
		SpawnControl * items[1] = {&node};
		SpawnManagerClass manager{};
		LentNodes lentManager(manager.SpawnedNodes);
		manager.Owner = &techno;
		manager.SpawnedNodes.Items = items;
		manager.SpawnedNodes.Count = 1;
		manager.Target = &target;
		manager.Status = 3;
		techno.SpawnManager = &manager;

		techno.TechnoClass::Stun();
		Check("stun: target dropped", techno.TargetsSet == 1 && techno.LastTargetSet == nullptr);
		Check("stun: destination dropped", techno.DestinationsSet == 1 && techno.LastDestinationSet == nullptr);
		Check("stun: the link is told", contact.RadioCommandsReceived == 1
			&& contact.LastRadioCommandReceived == RadioCommand::NotifyUnlink);
		Check("stun: both ends of the link are free", techno.RadioLinks.Items[0] == nullptr
			&& contact.RadioLinks.Items[0] == nullptr);
		Check("stun: the docked spawn is destroyed", docked.UnInits == 1 && node.Unit == nullptr
			&& node.Status == SpawnControl::Dead);
		Check("stun: the spawn timer starts now with nothing on it", node.SpawnTimer.StartTime == 300
			&& node.SpawnTimer.TimeLeft == 0);
		Check("stun: the manager's target is reset", manager.Target == nullptr && manager.Status == 0);
		Check("stun: disappears for good", techno.Disappears == 1 && techno.LastDisappearPermanent);
		techno.SpawnManager = nullptr;
	}
	// No spawn manager: the same without it.
	{
		FakeTechno techno;
		techno.TechnoClass::Stun();
		Check("stun: without a manager", techno.TargetsSet == 1 && techno.DestinationsSet == 1
			&& techno.Disappears == 1 && techno.LastDisappearPermanent);
	}
	// A foot in the grip of a locomotor weapon keeps its spawns and stays;
	// it is still deselected.
	{
		FakeFoot held(AbstractType::Unit);
		FakeAircraft docked;
		docked.Type = &planeType;
		FakeObject target;
		held.Health = 10;
		held.IsAlive = true;
		held.IsAttackedByLocomotor = true;
		held.IsSelected = true;
		SpawnControl node{};
		node.Status = SpawnControl::Idle;
		node.Unit = &docked;
		SpawnControl * items[1] = {&node};
		SpawnManagerClass manager{};
		LentNodes lentManager(manager.SpawnedNodes);
		manager.Owner = &held;
		manager.SpawnedNodes.Items = items;
		manager.SpawnedNodes.Count = 1;
		manager.Target = &target;
		manager.Status = 3;
		held.SpawnManager = &manager;

		held.TechnoClass::Stun();
		Check("stun held: target and destination dropped", held.TargetsSet == 1 && held.DestinationsSet == 1);
		Check("stun held: the spawns stay", docked.UnInits == 0 && node.Unit == &docked
			&& node.Status == SpawnControl::Idle && manager.Target == &target && manager.Status == 3);
		Check("stun held: stays on the map", held.Disappears == 0);
		Check("stun held: deselected", !held.IsSelected);

		// Let go: now it goes.
		held.IsAttackedByLocomotor = false;
		held.TechnoClass::Stun();
		Check("stun foot: the spawns go", docked.UnInits == 1 && node.Unit == nullptr && manager.Target == nullptr);
		Check("stun foot: disappears for good", held.Disappears == 1 && held.LastDisappearPermanent);
		held.SpawnManager = nullptr;
	}
	Unsorted::CurrentFrame = savedFrame;
}

// The generator's whole state, field by field (the bytes after Disabled are
// padding).
bool SameRandomizer(Randomizer const & left, Randomizer const & right)
{
	return left.Disabled == right.Disabled && left.Next1 == right.Next1 && left.Next2 == right.Next2
		&& std::memcmp(left.Table, right.Table, sizeof left.Table) == 0;
}

void TestCrew()
{
	World & world = TheWorld();
	static HouseTypeClass country;
	static UnitTypeClass type; // TechnoTypeClass itself is abstract
	static UnitTypeClass tankType;
	static WeaponTypeClass gun;
	static InfantryTypeClass technician, allied, soviet, third;
	world.Rules.Technician = &technician;
	world.Rules.AlliedCrew = &allied;
	world.Rules.SovietCrew = &soviet;
	world.Rules.ThirdCrew = &third;
	world.House.Type = &country;
	country.SideIndex = 0;
	Randomizer const savedRandom = world.Scenario.Random;

	FakeTechno techno;
	techno.TypePtr = &type;
	techno.Owner = &world.House;

	world.House.SideIndex = 0;
	Check("crew: a type without crew has none", techno.TechnoClass::GetCrew() == nullptr);
	type.Crewed = true;
	Check("crew: side 0", techno.GetCrew() == &allied);
	world.House.SideIndex = 1;
	Check("crew: side 1", techno.GetCrew() == &soviet);
	world.House.SideIndex = 2;
	Check("crew: side 2", techno.GetCrew() == &third);
	world.House.SideIndex = 3;
	Check("crew: side 3", techno.GetCrew() == &technician);
	// LIBRARY Alpha3 FourthCrew (1.06): side 3's own crew; a country
	// without a side still technicians; without the key, or Alpha 2, the
	// Technician.
	{
		InfantryTypeClass & fourth = *new InfantryTypeClass; // kept: a type freed at exit tells the rules
		std::strcpy(fourth.ID, "FCREW");
		InfantryTypeClass::Array.AddItem(&fourth);
		Alpha3Side::Choose("FCREW", nullptr, nullptr, nullptr);
		Check("alpha3: side 3's crew", techno.GetCrew() == &fourth);
		world.House.SideIndex = 2;
		Check("alpha3: side 2 as before", techno.GetCrew() == &third);
		world.House.SideIndex = 3;
		country.SideIndex = -1;
		Check("alpha3: a country without a side, technicians", techno.GetCrew() == &technician);
		country.SideIndex = 0;
		Alpha3Side::Choose("NOSUCH", nullptr, nullptr, nullptr);
		Check("alpha3: a name that is no type, the Technician", techno.GetCrew() == &technician);
		Alpha3Side::Choose(nullptr, nullptr, nullptr, nullptr);
		Check("alpha3: without the key, the Technician", techno.GetCrew() == &technician);
		Library::Clear();
		Library::Select(Library::Id::Alpha2);
		CCINIClass ini;
		ini.WriteString("General", "FourthCrew", "FCREW");
		Library::Read_General(&ini);
		Check("alpha2: FourthCrew not read", techno.GetCrew() == &technician);
		Library::Clear();
		InfantryTypeClass::Array.RemoveItem(InfantryTypeClass::Array.FindItemIndex(&fourth));
	}
	world.House.SideIndex = -1;
	Check("crew: side -1", techno.GetCrew() == &technician);
	// The side the crew is picked by is the house's, the side that makes
	// everyone a technician is the house type's.
	world.House.SideIndex = 1;
	country.SideIndex = 2;
	Check("crew: the house's side picks", techno.GetCrew() == &soviet);
	country.SideIndex = -1;
	Check("crew: a country without a side gives technicians", techno.GetCrew() == &technician);

	// Armed: one number in 0..99 is drawn, under 15 gives a technician.
	type.Weapon[0].WeaponType = &gun;
	country.SideIndex = 0;
	world.Scenario.Random.Disabled = true; // every draw is the minimum, 0
	Check("crew: armed and the draw is 0", techno.GetCrew() == &technician);
	world.Scenario.Random.Disabled = false;

	// One seed whose first draw is under 15 and one whose draw is not,
	// found with a twin generator.
	unsigned lowSeed = 0;
	unsigned highSeed = 0;
	for (unsigned seed = 1; seed < 2000 && (lowSeed == 0 || highSeed == 0); ++seed) {
		Randomizer twin(seed);
		int const roll = twin.RandomRanged(0, 99);
		if (roll < 15 && lowSeed == 0) {
			lowSeed = seed;
		}
		if (roll >= 15 && highSeed == 0) {
			highSeed = seed;
		}
	}
	Check("crew: seeds found", lowSeed != 0 && highSeed != 0);
	{
		Randomizer twin(lowSeed);
		twin.RandomRanged(0, 99);
		world.Scenario.Random = Randomizer(lowSeed);
		Check("crew: armed and the draw is under 15", techno.GetCrew() == &technician);
		Check("crew: one number was drawn", SameRandomizer(world.Scenario.Random, twin));
	}
	{
		Randomizer twin(highSeed);
		twin.RandomRanged(0, 99);
		world.Scenario.Random = Randomizer(highSeed);
		Check("crew: armed and the draw is 15 or more", techno.GetCrew() == &soviet);
		Check("crew: one number was drawn again", SameRandomizer(world.Scenario.Random, twin));
	}
	// Nothing is drawn for a country without a side, for an unarmed
	// object or for a type without crew.
	{
		Randomizer const fresh(highSeed);
		world.Scenario.Random = fresh;
		country.SideIndex = -1;
		Check("crew: armed, no side", techno.GetCrew() == &technician);
		country.SideIndex = 0;
		type.Weapon[0].WeaponType = nullptr;
		Check("crew: unarmed", techno.GetCrew() == &soviet);
		type.Weapon[0].WeaponType = &gun;
		type.Crewed = false;
		Check("crew: armed, no crew", techno.GetCrew() == nullptr);
		Check("crew: nothing was drawn", SameRandomizer(world.Scenario.Random, fresh));
	}

	// UnitClass's slot is a jump to the same body.
	{
		FakeUnit tank;
		tank.Type = &tankType;
		tank.Owner = &world.House;
		world.House.SideIndex = 2;
		Check("crew: a unit of a type without crew", tank.GetCrew() == nullptr);
		tankType.Crewed = true;
		Check("crew: a unit", tank.GetCrew() == &third);
		Check("crew: the unit's slot is the techno's", tank.UnitClass::GetCrew() == tank.TechnoClass::GetCrew());
		country.SideIndex = -1;
		Check("crew: a unit of a country without a side", tank.GetCrew() == &technician);
	}

	world.Scenario.Random = savedRandom;
	world.House.Type = nullptr;
	world.House.SideIndex = 0;
	world.Rules.Technician = nullptr;
	world.Rules.AlliedCrew = nullptr;
	world.Rules.SovietCrew = nullptr;
	world.Rules.ThirdCrew = nullptr;
}

bool TimerIs(CDTimerClass const & timer, int start, int left)
{
	return timer.StartTime == start && timer.TimeLeft == left;
}

void TestSpawnManager()
{
	static AircraftTypeClass missileType;
	static AircraftTypeClass planeType;
	missileType.MissileSpawn = true;
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 500;
	Board board;
	CellClass & targetCell = board.At(3, 4);
	FakeObject target;
	target.Location = CoordStruct{3 * 256 + 10, 4 * 256 + 20, 0};
	Kamikaze & kamikaze = Kamikaze::Instance;
	CDTimerClass const savedKamikazeTimer = kamikaze.UpdateTimer;
	int const kamikazeBefore = kamikaze.Nodes.Count;

	// 0x6B7100, the carrier alive: no time on the spawn timers.
	{
		FakeTechno carrier;
		carrier.Health = 10;
		carrier.IsAlive = true;
		FakeAircraft docked, reloading, takingOff, attacker, returning, missileA, missileB;
		docked.Type = &planeType;
		reloading.Type = &planeType;
		takingOff.Type = &planeType;
		attacker.Type = &planeType;
		returning.Type = &planeType;
		missileA.Type = &missileType;
		missileB.Type = &missileType;
		SpawnControl nodes[8]{};
		nodes[0].Status = SpawnControl::Dead;
		nodes[0].SpawnTimer.StartTime = 5;
		nodes[0].SpawnTimer.TimeLeft = 6;
		nodes[1].Status = SpawnControl::Idle;
		nodes[1].Unit = &docked;
		nodes[2].Status = SpawnControl::Reloading;
		nodes[2].Unit = &reloading;
		nodes[3].Status = SpawnControl::TakeOff;
		nodes[3].Unit = &takingOff;
		nodes[4].Status = SpawnControl::Attacking;
		nodes[4].Unit = &attacker;
		nodes[5].Status = SpawnControl::Preparing;
		nodes[5].Unit = &missileA;
		nodes[6].Status = SpawnControl::Returning;
		nodes[6].Unit = &returning;
		nodes[7].Status = SpawnControl::Preparing;
		nodes[7].Unit = &missileB;
		SpawnControl * items[8];
		for (int i = 0; i < 8; ++i) {
			items[i] = &nodes[i];
		}
		SpawnManagerClass manager{};
		LentNodes lentManager(manager.SpawnedNodes);
		manager.Owner = &carrier;
		manager.RegenRate = 77;
		manager.SpawnedNodes.Items = items;
		manager.SpawnedNodes.Count = 8;
		manager.Target = &target;
		manager.Status = 3;
		// The aircraft taking off is in the kamikaze list already.
		kamikaze.Nodes.AddItem(new Kamikaze::KamikazeControl{&takingOff, nullptr});

		manager.KillNodes();
		Check("kill: a dead node is left alone", nodes[0].Status == SpawnControl::Dead
			&& TimerIs(nodes[0].SpawnTimer, 5, 6));
		bool allDead = true;
		bool allEmpty = true;
		bool allTimed = true;
		for (int i = 1; i < 8; ++i) {
			allDead = allDead && nodes[i].Status == SpawnControl::Dead;
			allEmpty = allEmpty && nodes[i].Unit == nullptr;
			allTimed = allTimed && TimerIs(nodes[i].SpawnTimer, 500, 0);
		}
		Check("kill: every other node is dead", allDead);
		Check("kill: and empty", allEmpty);
		Check("kill: the timers start now with no time (carrier alive)", allTimed);
		Check("kill: docked and reloading spawns are destroyed", docked.UnInits == 1 && reloading.UnInits == 1
			&& docked.Crashes == 0 && reloading.Crashes == 0);
		Check("kill: the one taking off is destroyed", takingOff.UnInits == 1 && takingOff.Crashes == 0);
		Check("kill: flying aircraft crash", attacker.Crashes == 1 && returning.Crashes == 1
			&& attacker.UnInits == 0 && returning.UnInits == 0);
		Check("kill: missiles are not destroyed", missileA.UnInits == 0 && missileB.UnInits == 0
			&& missileA.Crashes == 0 && missileB.Crashes == 0);
		Check("kill: missiles become kamikazes with one round", missileA.IsKamikaze && missileB.IsKamikaze
			&& missileA.Ammo == 1 && missileB.Ammo == 1);
		// From the last node to the first: missile B is listed before A;
		// the aircraft that took off has left the list.
		Check("kill: the kamikaze list", kamikaze.Nodes.Count == kamikazeBefore + 2
			&& kamikaze.Nodes.Items[kamikazeBefore]->Item == &missileB
			&& kamikaze.Nodes.Items[kamikazeBefore + 1]->Item == &missileA);
		Check("kill: aimed at the cell under the manager's target",
			kamikaze.Nodes.Count == kamikazeBefore + 2
			&& kamikaze.Nodes.Items[kamikazeBefore]->Cell == &targetCell
			&& kamikaze.Nodes.Items[kamikazeBefore + 1]->Cell == &targetCell);
		Check("kill: the manager keeps its target", manager.Target == &target && manager.Status == 3);
		kamikaze.Remove(&missileA);
		kamikaze.Remove(&missileB);
		Check("kill: list restored", kamikaze.Nodes.Count == kamikazeBefore);
	}
	// A dead carrier (no health, or not alive): RegenRate frames.
	{
		FakeTechno carrier;
		carrier.Health = 0;
		carrier.IsAlive = true;
		FakeAircraft docked, other;
		docked.Type = &planeType;
		other.Type = &planeType;
		SpawnControl nodes[2]{};
		nodes[0].Status = SpawnControl::Idle;
		nodes[0].Unit = &docked;
		nodes[1].Status = SpawnControl::Idle;
		nodes[1].Unit = &other;
		SpawnControl * items[2] = {&nodes[0], &nodes[1]};
		SpawnManagerClass manager{};
		LentNodes lentManager(manager.SpawnedNodes);
		manager.Owner = &carrier;
		manager.RegenRate = 77;
		manager.SpawnedNodes.Items = items;
		manager.SpawnedNodes.Count = 1;
		manager.KillNodes();
		Check("kill: no health gives RegenRate", TimerIs(nodes[0].SpawnTimer, 500, 77) && docked.UnInits == 1);
		Check("kill: only the counted nodes", nodes[1].Unit == &other && other.UnInits == 0);
		carrier.Health = 10;
		carrier.IsAlive = false;
		manager.SpawnedNodes.Items = &items[1];
		manager.KillNodes();
		Check("kill: not alive gives RegenRate", TimerIs(nodes[1].SpawnTimer, 500, 77) && other.UnInits == 1);
		// Nothing left to kill.
		Unsorted::CurrentFrame = 510;
		manager.KillNodes();
		Check("kill: again does nothing", TimerIs(nodes[1].SpawnTimer, 500, 77) && other.UnInits == 1);
		Unsorted::CurrentFrame = 500;
	}

	// 0x6B7BB0.
	{
		FakeTechno carrier;
		carrier.Health = 10;
		carrier.IsAlive = true;
		FakeObject queued;
		FakeAircraft missile, plane, dockedMissile, attackingMissile;
		missile.Type = &missileType;
		missile.Health = 5;
		plane.Type = &planeType;
		plane.Health = 5;
		dockedMissile.Type = &missileType;
		attackingMissile.Type = &missileType;
		SpawnControl nodes[4]{};
		nodes[0].Status = SpawnControl::Preparing;
		nodes[0].Unit = &missile;
		nodes[1].Status = SpawnControl::Preparing;
		nodes[1].Unit = &plane;
		nodes[2].Status = SpawnControl::Idle;
		nodes[2].Unit = &dockedMissile;
		nodes[3].Status = SpawnControl::Attacking;
		nodes[3].Unit = &attackingMissile;
		SpawnControl * items[4] = {&nodes[0], &nodes[1], &nodes[2], &nodes[3]};
		SpawnManagerClass manager{};
		LentNodes lentManager(manager.SpawnedNodes);
		manager.Owner = &carrier;
		manager.RegenRate = 77;
		manager.SpawnedNodes.Items = items;
		manager.SpawnedNodes.Count = 4;
		manager.Target = &target;
		manager.NewTarget = &queued;
		manager.Status = 3;
		kamikaze.UpdateTimer.StartTime = 1;
		kamikaze.UpdateTimer.TimeLeft = 99;

		manager.ResetTarget();
		Check("reset: status and both targets cleared", manager.Status == 0 && manager.Target == nullptr
			&& manager.NewTarget == nullptr);
		Check("reset: the preparing missile joins the kamikaze list", kamikaze.Nodes.Count == kamikazeBefore + 1
			&& kamikaze.Nodes.Items[kamikazeBefore]->Item == &missile
			&& kamikaze.Nodes.Items[kamikazeBefore]->Cell == &targetCell && missile.IsKamikaze);
		Check("reset: the list's timer restarts with 2 frames", TimerIs(kamikaze.UpdateTimer, 500, 2));
		// Unlinked: it is a kamikaze now, so its node counts as lost.
		Check("reset: its node is lost", nodes[0].Unit == nullptr && nodes[0].Status == SpawnControl::Dead
			&& TimerIs(nodes[0].SpawnTimer, 500, 77));
		Check("reset: a preparing aircraft that is no missile stays", nodes[1].Unit == &plane
			&& nodes[1].Status == SpawnControl::Preparing && plane.Crashes == 0 && !plane.IsKamikaze);
		Check("reset: missiles in other states stay", nodes[2].Unit == &dockedMissile
			&& nodes[2].Status == SpawnControl::Idle && nodes[3].Unit == &attackingMissile
			&& nodes[3].Status == SpawnControl::Attacking && !dockedMissile.IsKamikaze
			&& !attackingMissile.IsKamikaze);
		Check("reset: nothing destroyed", missile.UnInits == 0 && plane.UnInits == 0);
		kamikaze.Remove(&missile);

		// Without nodes only the three words change.
		manager.SpawnedNodes.Count = 0;
		manager.Target = &target;
		manager.NewTarget = &queued;
		manager.Status = 2;
		kamikaze.UpdateTimer.StartTime = 1;
		kamikaze.UpdateTimer.TimeLeft = 99;
		manager.ResetTarget();
		Check("reset: no nodes", manager.Status == 0 && manager.Target == nullptr && manager.NewTarget == nullptr
			&& TimerIs(kamikaze.UpdateTimer, 1, 99) && kamikaze.Nodes.Count == kamikazeBefore);
	}

	// 0x6B7C60.
	{
		FakeTechno carrier;
		carrier.Health = 10;
		carrier.IsAlive = true;
		FakeObject queued;
		FakeObject stranger;
		FakeAircraft healthy, wounded, diving, flagged, twice;
		healthy.Type = &planeType;
		healthy.Health = 5;
		wounded.Type = &planeType;
		wounded.Health = 0;
		diving.Type = &planeType;
		diving.Health = 5;
		diving.IsKamikaze = true;
		flagged.Type = &planeType;
		flagged.Health = 5;
		twice.Type = &planeType;
		twice.Health = 0;
		SpawnControl nodes[6]{};
		nodes[0].Status = SpawnControl::Attacking;
		nodes[0].Unit = &healthy;
		nodes[1].Status = SpawnControl::Attacking;
		nodes[1].Unit = &wounded;
		nodes[2].Status = SpawnControl::Attacking;
		nodes[2].Unit = &diving;
		nodes[3].Status = SpawnControl::Attacking;
		nodes[3].Unit = &flagged;
		nodes[3].IsSpawnMissile = 1;
		nodes[4].Status = SpawnControl::Attacking;
		nodes[4].Unit = &twice;
		nodes[5].Status = SpawnControl::Returning;
		nodes[5].Unit = &twice;
		SpawnControl * items[6];
		for (int i = 0; i < 6; ++i) {
			items[i] = &nodes[i];
		}
		SpawnManagerClass manager{};
		LentNodes lentManager(manager.SpawnedNodes);
		manager.Owner = &carrier;
		manager.RegenRate = 77;
		manager.SpawnedNodes.Items = items;
		manager.SpawnedNodes.Count = 6;
		manager.Target = &target;
		manager.NewTarget = &queued;
		manager.Status = 3;

		manager.UnlinkPointer(&stranger);
		bool untouched = manager.Target == &target && manager.NewTarget == &queued && manager.Status == 3;
		for (int i = 0; i < 6; ++i) {
			untouched = untouched && nodes[i].Unit != nullptr && nodes[i].Status != SpawnControl::Dead;
		}
		Check("unlink: a stranger changes nothing", untouched);

		// The target with a new one waiting: only the target goes.
		manager.UnlinkPointer(&target);
		Check("unlink: the target, a new one waiting", manager.Target == nullptr && manager.NewTarget == &queued
			&& manager.Status == 3);
		// The new target.
		manager.Target = &target;
		manager.UnlinkPointer(&queued);
		Check("unlink: the new target", manager.Target == &target && manager.NewTarget == nullptr
			&& manager.Status == 3);
		// The target with nothing waiting: the whole reset.
		manager.UnlinkPointer(&target);
		Check("unlink: the target, nothing waiting", manager.Target == nullptr && manager.NewTarget == nullptr
			&& manager.Status == 0);
		manager.Status = 3;

		// A spawn that is healthy, no kamikaze and no missile node stays.
		manager.UnlinkPointer(&healthy);
		Check("unlink: a healthy spawn stays", nodes[0].Unit == &healthy && nodes[0].Status == SpawnControl::Attacking
			&& TimerIs(nodes[0].SpawnTimer, -1, 0));
		manager.UnlinkPointer(&wounded);
		Check("unlink: a spawn without health is lost", nodes[1].Unit == nullptr
			&& nodes[1].Status == SpawnControl::Dead && TimerIs(nodes[1].SpawnTimer, 500, 77));
		manager.UnlinkPointer(&diving);
		Check("unlink: a kamikaze is lost", nodes[2].Unit == nullptr && nodes[2].Status == SpawnControl::Dead
			&& TimerIs(nodes[2].SpawnTimer, 500, 77));
		manager.UnlinkPointer(&flagged);
		Check("unlink: a missile node's spawn is lost", nodes[3].Unit == nullptr
			&& nodes[3].Status == SpawnControl::Dead && TimerIs(nodes[3].SpawnTimer, 500, 77));
		// The missile flag is compared with 1: any other value is "no".
		nodes[3].Unit = &flagged;
		nodes[3].Status = SpawnControl::Attacking;
		nodes[3].IsSpawnMissile = 2;
		nodes[3].SpawnTimer = CDTimerClass{};
		manager.UnlinkPointer(&flagged);
		Check("unlink: the missile flag must be 1", nodes[3].Unit == &flagged
			&& nodes[3].Status == SpawnControl::Attacking);
		// Searched from the last node; one node per call.
		manager.UnlinkPointer(&twice);
		Check("unlink: the last matching node first", nodes[5].Unit == nullptr && nodes[5].Status == SpawnControl::Dead
			&& nodes[4].Unit == &twice && nodes[4].Status == SpawnControl::Attacking);
		manager.UnlinkPointer(&twice);
		Check("unlink: then the one before", nodes[4].Unit == nullptr && nodes[4].Status == SpawnControl::Dead);
		Check("unlink: no spawn was destroyed", healthy.UnInits == 0 && wounded.UnInits == 0 && diving.UnInits == 0
			&& flagged.UnInits == 0 && twice.UnInits == 0);
		Check("unlink: the manager's state is kept", manager.Status == 3);

		// A null object with both targets set finds the last empty node:
		// the executable reads its null spawn's health (FIX
		// SpawnUnlinkNullUnit, which loses the node again): only under
		// Fixes.
		if constexpr (Fixes::Enabled) {
			manager.Target = &target;
			manager.NewTarget = &queued;
			Unsorted::CurrentFrame = 520;
			manager.UnlinkPointer(nullptr);
			Check("unlink: null restarts the last empty node", TimerIs(nodes[5].SpawnTimer, 520, 77)
				&& nodes[5].Status == SpawnControl::Dead && TimerIs(nodes[4].SpawnTimer, 500, 77)
				&& manager.Target == &target && manager.NewTarget == &queued);
		}
		Unsorted::CurrentFrame = 500;

		// The carrier itself: every spawn is killed and the target reset.
		manager.UnlinkPointer(&carrier);
		Check("unlink: the carrier kills the spawns", nodes[0].Unit == nullptr && nodes[0].Status == SpawnControl::Dead
			&& nodes[3].Unit == nullptr && nodes[3].Status == SpawnControl::Dead
			&& healthy.Crashes == 1 && flagged.Crashes == 1);
		Check("unlink: the carrier resets the target", manager.Target == nullptr && manager.NewTarget == nullptr
			&& manager.Status == 0);
		// The carrier is alive: no time on those two.
		Check("unlink: the carrier's timers", TimerIs(nodes[0].SpawnTimer, 500, 0)
			&& TimerIs(nodes[3].SpawnTimer, 500, 0) && TimerIs(nodes[1].SpawnTimer, 500, 77));
	}

	Check("spawn: the kamikaze list is as it was", kamikaze.Nodes.Count == kamikazeBefore);
	kamikaze.UpdateTimer = savedKamikazeTimer;
	Unsorted::CurrentFrame = savedFrame;
}

void TestScanLimit()
{
	FakeObject focus;
	FakeFoot first(AbstractType::Infantry);
	FakeFoot second(AbstractType::Unit);
	FakeFoot outsider(AbstractType::Unit);
	first.NextTeamMember = &second;
	first.Target = &focus;
	TeamClass team;
	team.FirstUnit = &first;
	team.Focus = &focus;
	team.QueuedFocus = &focus;

	team.ScanLimit();
	// AssignMissionTarget(null) first: the member aimed at the old focus
	// drops it (one SetTarget), then every member is told once more.
	Check("scan limit: the team's focus is dropped", team.Focus == nullptr && team.QueuedFocus == nullptr);
	Check("scan limit: the member aimed at the focus is told twice", first.TargetsSet == 2
		&& first.LastTargetSet == nullptr);
	Check("scan limit: the other member once", second.TargetsSet == 1 && second.LastTargetSet == nullptr);
	Check("scan limit: every member is limited", first.IsScanLimited && second.IsScanLimited);
	Check("scan limit: nobody else", outsider.TargetsSet == 0 && !outsider.IsScanLimited);

	// No members: only the focus goes.
	team.FirstUnit = nullptr;
	team.Focus = &focus;
	team.QueuedFocus = &focus;
	team.ScanLimit();
	Check("scan limit: an empty team", team.Focus == nullptr && team.QueuedFocus == nullptr);
	first.Target = nullptr;
	first.NextTeamMember = nullptr;
}

void TestEdgeOfWorld()
{
	RectangleStruct const savedRect = MapClass::Instance.MapRect;
	// Width 50, height 50: a cell is on the map when 50 < x + y, x - y < 50,
	// y - x < 50 and x + y <= 150.
	MapClass::Instance.MapRect.Width = 50;
	MapClass::Instance.MapRect.Height = 50;
	{
		TeamClass team;
		FakeUnit tank;
		tank.CurrentMission = Mission::Guard;
		tank.QueuedMission = Mission::None;
		tank.IsInPlayfield = true;
		tank.Team = &team;

		Stand(tank, 30, 30);
		Check("edge: on the map", !tank.UpdateEdgeOfWorld() && tank.Stuns == 0 && tank.UnInits == 0
			&& !team.IsLeavingMap);
		Stand(tank, 0, 0);
		tank.CurrentMission = Mission::Move;
		Check("edge: not on guard", !tank.UpdateEdgeOfWorld() && tank.Stuns == 0 && tank.UnInits == 0);
		// The mission asked is the current one, or the queued one when
		// there is no current one.
		tank.CurrentMission = Mission::None;
		tank.QueuedMission = Mission::Move;
		Check("edge: guard not queued either", !tank.UpdateEdgeOfWorld() && tank.Stuns == 0);
		tank.QueuedMission = Mission::Guard;
		tank.IsInPlayfield = false;
		Check("edge: never entered the playfield", !tank.UpdateEdgeOfWorld() && tank.Stuns == 0
			&& tank.UnInits == 0 && !team.IsLeavingMap);
		tank.IsInPlayfield = true;
		Check("edge: off the map on guard", tank.UpdateEdgeOfWorld());
		Check("edge: stunned and destroyed once", tank.Stuns == 1 && tank.UnInits == 1);
		Check("edge: the team is leaving", team.IsLeavingMap);

		// Without a team the same, and the far edge counts too.
		tank.Team = nullptr;
		tank.CurrentMission = Mission::Guard;
		Stand(tank, 76, 75); // x + y = 151 > 150
		Check("edge: beyond the far edge", tank.UpdateEdgeOfWorld() && tank.Stuns == 2 && tank.UnInits == 2);
		Stand(tank, 75, 75); // x + y = 150
		Check("edge: the last legal row", !tank.UpdateEdgeOfWorld() && tank.Stuns == 2);
	}
	MapClass::Instance.MapRect = savedRect;
}

struct MovingLocomotor : FakeLocomotion
{
	bool OPENYR_SYSTEM_CALL Is_Moving() override { return Moving; }
	bool Moving = false;
};

void TestDoor()
{
	static UnitTypeClass type;
	type.DeployTime = 0.5; // 450 frames (900 per unit)
	int const savedFrame = Unsorted::CurrentFrame;
	// The door's timer is stamped with the frame the unit is made in.
	Unsorted::CurrentFrame = 600;
	{
		FakeUnit apc;
		apc.Type = &type;
		Unsorted::CurrentFrame = 640;
		// No locomotor: the executable raises E_POINTER (a COM error);
		// under FIX UnitAPCDoorNoLocomotor the door stays.
		if constexpr (Fixes::Enabled) {
			apc.APCOpenDoor();
			Check("door: no locomotor", !apc.UnloadTimer.State1 && !apc.UnloadTimer.State2
				&& apc.UnloadTimer.ActionTimer.StartTime == 600);
		}

		MovingLocomotor locomotor;
		apc.Locomotor = &locomotor;
		locomotor.Moving = true;
		apc.APCOpenDoor();
		Check("door: not while moving", !apc.UnloadTimer.State1 && apc.UnloadTimer.ActionTimer.StartTime == 600);
		locomotor.Moving = false;
		apc.unknown_bool_6AF = true;
		apc.APCOpenDoor();
		Check("door: not with the flag at +0x6AF", !apc.UnloadTimer.State1
			&& apc.UnloadTimer.ActionTimer.StartTime == 600);
		apc.unknown_bool_6AF = false;
		apc.APCOpenDoor();
		Check("door: opens over DeployTime", apc.UnloadTimer.State1 && apc.UnloadTimer.State2
			&& apc.UnloadTimer.ActionTimer.StartTime == 640 && apc.UnloadTimer.ActionTimer.TimeLeft == 450
			&& apc.UnloadTimer.Rate2 == 450);
		// Asked again while opening: the transition starts over.
		Unsorted::CurrentFrame = 700;
		apc.APCOpenDoor();
		Check("door: asked again", apc.UnloadTimer.ActionTimer.StartTime == 700
			&& apc.UnloadTimer.ActionTimer.TimeLeft == 450);
		// A door resting open (state 01) is left alone.
		apc.UnloadTimer.State1 = false;
		apc.UnloadTimer.State2 = true;
		Unsorted::CurrentFrame = 800;
		apc.APCOpenDoor();
		Check("door: already open", apc.UnloadTimer.ActionTimer.StartTime == 700 && !apc.UnloadTimer.State1);
		apc.Locomotor = nullptr;
	}
	Unsorted::CurrentFrame = savedFrame;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	TheWorld();
	int const savedDestroyed = DestroyedObjects.Count;

	TestBridgePart("bridge head", 0x100, &TechnoClass::IsAtBridgeHead);
	TestBridgePart("bridge body", 0x400, &TechnoClass::IsAtBridgeBody);
	TestBridgeTiles();
	TestTunnelMouth();
	TestCliff();
	TestStun();
	TestCrew();
	TestSpawnManager();
	TestScanLimit();
	TestEdgeOfWorld();
	TestDoor();

	DestroyedObjects.Count = savedDestroyed;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
