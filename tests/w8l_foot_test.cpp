// VERIFIES 0x4D3590 (FootClass destructor),
// VERIFIES 0x4E0170 (FootClass deleting destructor),
// VERIFIES 0x4D7170 (FootClass::Unlimbo) and
// VERIFIES 0x51DFF0 (InfantryClass::Unlimbo).
// Expected values worked out by hand from the pseudocode and the
// disassembly. The fixture for placing an object on the map follows the
// one of tests/w8u_techno_test.cpp (TechnoClass::Unlimbo runs for real).
#include "fakes.h"
#include "w12a_typerules.h"

#include "audio/audiocontroller.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"
#include "parasite/parasiteclass.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "tactical/tacticalclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "trigger/tagclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A 512 x 512 map with cells only where the test asks for them.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(64)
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

bool Listed(DynamicVectorClass<FootClass *> const & list, FootClass const * foot)
{
	for (int i = 0; i < list.Count; ++i) {
		if (list.Items[i] == foot) {
			return true;
		}
	}
	return false;
}

bool Listed(DynamicVectorClass<AbstractClass *> const & list, AbstractClass const * object)
{
	for (int i = 0; i < list.Count; ++i) {
		if (list.Items[i] == object) {
			return true;
		}
	}
	return false;
}

// A locomotor that says what it was told.
class Legs : public FakeLocomotion
{
public:
	void OPENYR_SYSTEM_CALL Unlimbo() override { Calls += 'U'; }
	bool OPENYR_SYSTEM_CALL Power_On() override
	{
		Calls += '1';
		return FakeLocomotion::Power_On();
	}
	bool OPENYR_SYSTEM_CALL Power_Off() override
	{
		Calls += '0';
		return FakeLocomotion::Power_Off();
	}
	bool OPENYR_SYSTEM_CALL Is_Ion_Sensitive() override
	{
		Calls += '?';
		return true;
	}
	std::string Calls;
};

void TestDestructor()
{
	bool const savedActive = Game::IsActive;
	Game::IsActive = false;
	DynamicVectorClass<AbstractClass *> & teamList = PointerExpiredNotification::NotifyInvalidTeam.Array;
	int const feet = FootClass::Array.Count;
	int const told = teamList.Count;

	// The lists.
	{
		FakeFoot foot;
		Check("a foot is in both lists", FootClass::Array.Count == feet + 1 && Listed(FootClass::Array, &foot)
			&& teamList.Count == told + 1 && Listed(teamList, &foot));
		Check("the team list is the notification's own", &FootClass::NotifyInvalidTeam == &teamList);
	}
	Check("destructor: out of both lists", FootClass::Array.Count == feet && teamList.Count == told);
	{
		FakeUnit * const unit = new FakeUnit;
		FakeFoot other;
		Check("two feet", FootClass::Array.Count == feet + 2);
		FootClass * const asFoot = unit;
		delete asFoot; // slot 8
		Check("deleting destructor: the right one goes", FootClass::Array.Count == feet + 1 && Listed(FootClass::Array, &other)
			&& teamList.Count == told + 1 && Listed(teamList, &other));
	}

	// The team: only during a game.
	{
		static InfantryTypeClass rifle;
		rifle.ThreatPosed = 20;
		static TaskForceClass force;
		force.CountEntries = 1;
		force.Entries[0] = TaskForceEntryStruct{2, &rifle};
		static TeamTypeClass type;
		type.TaskForce = &force;
		static HouseClass owner;
		TeamClass * const team = new TeamClass(); // never destroyed
		team->Type = &type;
		team->CountObjects[0] = 2;
		team->TotalObjects = 2;
		team->TotalThreatValue = 40;
		{
			// (Plain feet: since wave 12b InfantryClass's own destructor
			// lets a soldier go from its team first.)
			FakeFoot stays(AbstractType::Infantry);
			stays.TypePtr = &rifle;
			stays.Owner = &owner;
			stays.Team = team;
			{
				FakeFoot leaves(AbstractType::Infantry);
				leaves.TypePtr = &rifle;
				leaves.Owner = &owner;
				leaves.Team = team;
				team->FirstUnit = &leaves;
				leaves.NextTeamMember = &stays;
				Game::IsActive = true;
			}
			// By now the object is only a FootClass: its type slot answers
			// null, so the team finds no task force entry to count down
			// and takes no threat off its total (as in the executable,
			// where the vtable is FootClass's by then).
			Check("destructor: a team member is liberated during a game", team->FirstUnit == &stays && team->TotalObjects == 1
				&& team->CountObjects[0] == 2 && team->TotalThreatValue == 40 && stays.NextTeamMember == nullptr);
			Game::IsActive = false;
		}
		Check("destructor: not outside a game", team->FirstUnit != nullptr && team->TotalObjects == 1);
		team->FirstUnit = nullptr;
	}

	// The parasite half is deleted.
	{
		int const parasites = ParasiteClass::Array.Count;
		{
			FakeFoot host;
			host.ParasiteImUsing = new ParasiteClass(&host);
			Check("a parasite exists", ParasiteClass::Array.Count == parasites + 1);
		}
		Check("destructor: the parasite is deleted", ParasiteClass::Array.Count == parasites);
	}

	// A jumpjet's cell forgets it, when it still names it.
	{
		Board board;
		CellClass & cell = board.At(5, 6);
		CellClass & otherCell = board.At(7, 8);
		FakeFoot neighbour;
		{
			FakeFoot jet;
			jet.CurrentJumpjetMapCoords = CellStruct{5, 6};
			cell.Jumpjet = &jet;
		}
		Check("destructor: the cell forgets the jumpjet", cell.Jumpjet == nullptr);
		{
			FakeFoot jet;
			jet.CurrentJumpjetMapCoords = CellStruct{7, 8};
			otherCell.Jumpjet = &neighbour;
		}
		Check("destructor: a cell naming another keeps it", otherCell.Jumpjet == &neighbour);
		otherCell.Jumpjet = nullptr;
	}

	// The move sound: a sound that loops forever is ended; any other is
	// left playing (EndLooping only drops the type, and the handle's
	// destructor then no longer knows the event as its own).
	{
		int const savedStarted = AudioController::SystemStarted;
		AudioController::SystemStarted = 1;
		AudioEventClassTag looping;
		looping.Control = AudioEventClassTag::ControlLoop;
		AudioEventClassTag once;
		AudioEventTag hum;
		hum.Type = &looping;
		hum.Stamp = 3;
		AudioEventTag bang;
		bang.Type = &once;
		bang.Stamp = 4;
		{
			FakeFoot walker;
			walker.MoveSoundAudioController.SetEvent(&hum, nullptr);
		}
		Check("destructor: a looping move sound is ended", hum.Flags == 0x60);
		{
			FakeFoot walker;
			walker.MoveSoundAudioController.SetEvent(&bang, nullptr);
		}
		Check("destructor: a one-shot sound keeps playing", bang.Flags == 0 && bang.State == 0 && bang.Stamp == 4);
		AudioController::SystemStarted = savedStarted;
	}

	// The locomotor is released.
	{
		Legs * const legs = new Legs;
		legs->AddRef();
		legs->AddRef();
		{
			FakeFoot walker;
			walker.Locomotor = legs;
		}
		Check("destructor: the locomotor is released", legs->RefCount == 1);
		legs->Release(); // the last reference: deletes it
	}
	Game::IsActive = savedActive;
}

// Feet that go on the map without the map's help, and say who found them.
template<class Base>
struct Lander : Base
{
	using Base::Base;
	bool Mark(MarkType mark) override
	{
		if (mark == MarkType::Down) {
			this->IsOnMap = true;
		}
		return true;
	}
	Layer InWhichLayer() const override { return Layer::None; }
	int IsCellOccupied(CellClass *, FacingType, int, CellClass *, bool) const override { return 0; }
	bool DiscoveredBy(HouseClass * house) override
	{
		++Discoveries;
		Discoverer = house;
		return true;
	}
	void MarkAllOccupationBits(CoordStruct const & coords) override
	{
		++Occupations;
		Occupied = coords;
	}
	int Discoveries = 0;
	HouseClass * Discoverer = nullptr;
	int Occupations = 0;
	CoordStruct Occupied{};
};

void TestUnlimbo()
{
	Board board;
	bool const savedActive = Game::IsActive;
	int const savedInit = Unsorted::ScenarioInit;
	int const savedLevelHeight = Unsorted::LevelHeight;
	int const savedBridgeHeight = Unsorted::BridgeHeight;
	RulesClass * const savedRules = RulesClass::Instance;
	TacticalClass * const savedTactical = TacticalClass::Instance;
	RectangleStruct const savedMap = MapClass::Instance.MapRect;
	RectangleStruct const savedVisible = MapClass::Instance.VisibleRect;
	HouseClass ** const savedHouses = HouseClass::ArrayItems;
	int const savedHouseCount = HouseClass::ArrayCount;
	static RulesClass rules;
	static TacticalClass tactical;
	RulesClass::Instance = &rules;
	TacticalClass::Instance = &tactical;
	Game::IsActive = true;
	Unsorted::ScenarioInit = 1;
	Unsorted::LevelHeight = 104;
	Unsorted::BridgeHeight = 416;
	// Usable cells: 24 < x + y <= 66, x - y < 24, y - x < 16.
	MapClass::Instance.MapRect = RectangleStruct(0, 0, 20, 20);
	MapClass::Instance.VisibleRect = RectangleStruct(2, 2, 20, 20);
	rules.LeptonsPerSightIncrease = 100;
	rules.VeteranSight = 0.0;

	static HouseTypeClass country;
	static HouseClass house;
	static HouseClass * houses[1] = {&house};
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 1;
	house.ArrayIndex = 0;
	house.Type = &country;
	RadarClass::Instance.RadarSizeFactor = 0.5f;
	RadarClass::Instance.unknown_1490 = 0;
	RadarClass::Instance.unknown_1498 = 0;
	RadarClass::Instance.unknown_rect_149C = RectangleStruct(0, 0, 100, 100);

	// The cell (20, 20) and the eight around it.
	for (int y = 19; y <= 21; ++y) {
		for (int x = 19; x <= 21; ++x) {
			board.At(x, y);
		}
	}
	CoordStruct const where{20 * 256 + 128, 20 * 256 + 128, 0};

	static UnitTypeClass type;
	type.ArrayIndex = 0; // the house counts its units by type
	type.Sight = 0;
	type.BombSight = 0;
	type.ThreatPosed = 0;
	type.ThreatAvoidanceCoefficient = 0.75;
	type.SensorsSight = 0;
	type.ConsideredAircraft = false;

	// Refused by the base: nothing of FootClass's happens.
	{
		Lander<FakeUnit> unit;
		unit.Type = &type;
		unit.Owner = &house;
		Legs legs;
		unit.Locomotor = &legs;
		unit.PathDirections[0] = 3;
		Check("Unlimbo: refused", !unit.FootClass::Unlimbo(CoordStruct{0, 0, 0}, DirType::East) && legs.Calls.empty()
			&& unit.Discoveries == 0 && unit.PathDirections[0] == 3 && board.At(19, 19).BlockedNeighbours == 0);
		unit.Locomotor = nullptr;
	}
	// Placed on the ground.
	{
		Lander<FakeUnit> unit;
		unit.Type = &type;
		unit.Owner = &house;
		Legs legs;
		unit.Locomotor = &legs;
		unit.PathDirections[0] = 3;
		unit.LastMapCoords = CellStruct{1, 1};
		Check("Unlimbo: placed", unit.FootClass::Unlimbo(where, DirType::East) && !unit.InLimbo);
		// HouseClass::IonSensitivesShouldBeOffline answers no, so the
		// locomotor is not even asked whether it is ion sensitive.
		Check("Unlimbo: the locomotor is told and switched on", legs.Calls == "U1" && legs.Powered);
		Check("Unlimbo: discovered by the owner", unit.Discoveries == 1 && unit.Discoverer == &house);
		Check("Unlimbo: the path is forgotten", unit.PathDirections[0] == -1);
		bool counted = board.At(20, 20).BlockedNeighbours == 0;
		for (int i = 0; i < 8; ++i) {
			CellStruct const around = CellStruct{20, 20} + Unsorted::AdjacentCell[i];
			if (board.At(around.X, around.Y).BlockedNeighbours != 1) {
				counted = false;
			}
		}
		Check("Unlimbo: the eight cells around count it", counted);
		Check("Unlimbo: on the ground the last cell is this one", unit.LastMapCoords == CellStruct{20, 20});
		Check("Unlimbo: the type's threat avoidance is copied", unit.ThreatAvoidanceCoefficient == 0.75);
		Check("Unlimbo: no sensors, no sensor call", unit.SensorsAdded == 0);
		unit.Locomotor = nullptr;
		unit.InLimbo = true;
	}
	// In the air: the last cell is left alone; with sensors the slot is
	// called with the "no cell" value. Without a locomotor the executable
	// raises E_POINTER; FIX FootUnlimboNoLocomotor tells nothing (run
	// without one under Fixes).
	{
		Lander<FakeUnit> unit;
		unit.Type = &type;
		unit.Owner = &house;
		Legs legs;
		if constexpr (!Fixes::Enabled) {
			unit.Locomotor = &legs;
		}
		unit.Height = 208; // two levels: in the air once it is on the map
		unit.LastMapCoords = CellStruct{1, 1};
		type.SensorsSight = 4;
		Check("Unlimbo: in the air", unit.FootClass::Unlimbo(where, DirType::North) && unit.LastMapCoords == CellStruct{1, 1});
		Check("Unlimbo: a type with sensors lays them out", unit.SensorsAdded == 1 && unit.LastSensorsCell == CellStruct{0, 0});
		Check("Unlimbo: the neighbours count again", board.At(19, 19).BlockedNeighbours == 2);
		type.SensorsSight = 0;
		unit.Locomotor = nullptr;
		unit.InLimbo = true;
	}

	// InfantryClass: a free sub-position of the cell; the zero position
	// when there is none.
	static InfantryTypeClass rifle;
	rifle.ArrayIndex = 0;
	rifle.Sight = 5;
	rifle.BombSight = 0;
	rifle.ThreatPosed = 0;
	{
		Lander<FakeInfantry> soldier;
		soldier.Type = &rifle;
		soldier.Owner = &house;
		Legs feet; // FootClass::Unlimbo raises E_POINTER without one
		soldier.Locomotor = &feet;
		soldier.DiscoveredByCurrentPlayer = true;
		soldier.unknown_int_6E8 = 0;
		CoordStruct spot;
		// Asked the same way the function asks (a scenario is being set
		// up: any spot will do).
		board.At(20, 20).FindInfantrySubposition(&spot, where, true, false, false);
		Check("infantry Unlimbo: placed", soldier.InfantryClass::Unlimbo(where, DirType::East) && !soldier.InLimbo);
		Check("infantry Unlimbo: at the sub-position", soldier.Location.X == spot.X && soldier.Location.Y == spot.Y
			&& soldier.Location.Z == 0);
		Check("infantry Unlimbo: the sub-cell bit is taken there", soldier.Occupations == 1 && soldier.Occupied.X == spot.X
			&& soldier.Occupied.Y == spot.Y && soldier.Occupied.Z == 0);
		Check("infantry Unlimbo: the water state is neither", soldier.unknown_int_6E8 == 2);
		Check("infantry Unlimbo: a type with sight stays discovered", soldier.DiscoveredByCurrentPlayer);
		soldier.InLimbo = true;
		soldier.Locomotor = nullptr;
	}
	{
		// Above the ground: put where it was asked, and above bridge
		// height no sub-cell bit; a type without sight is not discovered.
		Lander<FakeInfantry> soldier;
		soldier.Type = &rifle;
		soldier.Owner = &house;
		Legs feet; // FootClass::Unlimbo raises E_POINTER without one
		soldier.Locomotor = &feet;
		soldier.DiscoveredByCurrentPlayer = true;
		rifle.Sight = 0;
		CoordStruct const high{20 * 256 + 7, 20 * 256 + 9, 417};
		Check("infantry Unlimbo: in the air", soldier.InfantryClass::Unlimbo(high, DirType::East)
			&& soldier.Location.X == high.X && soldier.Location.Y == high.Y && soldier.Location.Z == 417);
		Check("infantry Unlimbo: above bridge height no bit is taken", soldier.Occupations == 0);
		Check("infantry Unlimbo: without sight not discovered", !soldier.DiscoveredByCurrentPlayer);
		soldier.InLimbo = true;
		soldier.Locomotor = nullptr;
		rifle.Sight = 5;
	}
	{
		// At bridge height exactly the bit is taken.
		Lander<FakeInfantry> soldier;
		soldier.Type = &rifle;
		soldier.Owner = &house;
		Legs feet; // FootClass::Unlimbo raises E_POINTER without one
		soldier.Locomotor = &feet;
		CoordStruct const bridge{20 * 256 + 7, 20 * 256 + 9, 416};
		Check("infantry Unlimbo: at bridge height", soldier.InfantryClass::Unlimbo(bridge, DirType::East)
			&& soldier.Occupations == 1 && soldier.Occupied.Z == 416);
		soldier.InLimbo = true;
		soldier.Locomotor = nullptr;
	}
	{
		// No room: every sub-position of the cell is taken and the game is
		// under way on a usable cell, so occupied spots do not count.
		Unsorted::ScenarioInit = 0;
		CellClass & full = board.At(20, 20);
		unsigned const savedFlags = full.OccupationFlags;
		full.OccupationFlags = 0xFF;
		Lander<FakeInfantry> soldier;
		soldier.Type = &rifle;
		soldier.Owner = &house;
		Legs feet; // FootClass::Unlimbo raises E_POINTER without one
		soldier.Locomotor = &feet;
		Check("infantry Unlimbo: no room in the cell", !soldier.InfantryClass::Unlimbo(where, DirType::East) && soldier.InLimbo
			&& soldier.Occupations == 0 && soldier.unknown_int_6E8 == 0);
		// While a scenario is set up the spot nearest is taken whatever
		// stands there.
		Unsorted::ScenarioInit = 1;
		Check("infantry Unlimbo: any spot while setting up", soldier.InfantryClass::Unlimbo(where, DirType::East) && !soldier.InLimbo);
		soldier.InLimbo = true;
		soldier.Locomotor = nullptr;
		full.OccupationFlags = savedFlags;
	}

	HouseClass::ArrayItems = savedHouses;
	HouseClass::ArrayCount = savedHouseCount;
	MapClass::Instance.MapRect = savedMap;
	MapClass::Instance.VisibleRect = savedVisible;
	TacticalClass::Instance = savedTactical;
	RulesClass::Instance = savedRules;
	Unsorted::ScenarioInit = savedInit;
	Unsorted::LevelHeight = savedLevelHeight;
	Unsorted::BridgeHeight = savedBridgeHeight;
	Game::IsActive = savedActive;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// The type destructors announce the death (wave 12t), and
	// RulesClass::PointerGotInvalid hears it: rules that outlive every
	// type, never deleted.
	RulesClass::Instance = new RulesClass;
	TestDestructor();
	TestUnlimbo();

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
