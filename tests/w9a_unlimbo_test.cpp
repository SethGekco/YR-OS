// VERIFIES 0x737BA0 (UnitClass::Unlimbo, slot 54) and
// VERIFIES 0x414310 (AircraftClass::Unlimbo, slot 54).
// Expected values worked out by hand from the pseudocode and the
// disassembly. The map set-up is the one of tests/w8l_foot_test.cpp
// (FootClass::Unlimbo runs for real underneath); the random stage is
// compared with a second generator on the same seed.
#include "fakes.h"
#include "w12a_typerules.h"
#include "w13a_lastingrules.h"
#include "w24l_standinlocomotor.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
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

// Feet that go on the map without the map's help, on a stand-in
// locomotor (FootClass::Unlimbo asks it; a COM error without one).
template<class Base>
struct Lander : Base
{
	Lander() { this->Locomotor = &Legs; }
	~Lander()
	{
		if (this->Locomotor == &Legs) {
			this->Locomotor = nullptr;
		}
	}
	bool Mark(MarkType mark) override
	{
		if (mark == MarkType::Down) {
			this->IsOnMap = true;
		}
		return true;
	}
	Layer InWhichLayer() const override { return Layer::None; }
	int IsCellOccupied(CellClass *, FacingType, int, CellClass *, bool) const override { return 0; }
	bool DiscoveredBy(HouseClass *) override { return true; }
	void MarkAllOccupationBits(CoordStruct const &) override {}
	void SetSpeedPercentage(double percentage) override
	{
		++SpeedsSet;
		LastSpeed = percentage;
	}
	int SpeedsSet = 0;
	double LastSpeed = -1.0;
	StandInLocomotor Legs;
};

void TestUnlimbo()
{
	Board board;
	bool const savedActive = Game::IsActive;
	int const savedInit = Unsorted::ScenarioInit;
	int const savedLevelHeight = Unsorted::LevelHeight;
	int const savedBridgeHeight = Unsorted::BridgeHeight;
	int const savedFrame = Unsorted::CurrentFrame;
	RulesClass * const savedRules = RulesClass::Instance;
	TacticalClass * const savedTactical = TacticalClass::Instance;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	RectangleStruct const savedMap = MapClass::Instance.MapRect;
	RectangleStruct const savedVisible = MapClass::Instance.VisibleRect;
	HouseClass ** const savedHouses = HouseClass::ArrayItems;
	int const savedHouseCount = HouseClass::ArrayCount;
	static RulesClass rules;
	static TacticalClass tactical;
	static ScenarioClass scenario;
	RulesClass::Instance = &rules;
	TacticalClass::Instance = &tactical;
	ScenarioClass::Instance = &scenario;
	Game::IsActive = true;
	Unsorted::ScenarioInit = 1;
	Unsorted::LevelHeight = 104;
	Unsorted::BridgeHeight = 416;
	Unsorted::CurrentFrame = 700;
	// Usable cells: 24 < x + y <= 66, x - y < 24, y - x < 16.
	MapClass::Instance.MapRect = RectangleStruct(0, 0, 20, 20);
	MapClass::Instance.VisibleRect = RectangleStruct(2, 2, 20, 20);
	rules.LeptonsPerSightIncrease = 100;
	rules.VeteranSight = 0.0;
	rules.FlightLevel = 1500;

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

	// The cell (20, 20) and the eight around it (inside the usable map),
	// and (5, 5) with its neighbours (outside it).
	for (int y = 19; y <= 21; ++y) {
		for (int x = 19; x <= 21; ++x) {
			board.At(x, y);
		}
	}
	for (int y = 4; y <= 6; ++y) {
		for (int x = 4; x <= 6; ++x) {
			board.At(x, y);
		}
	}
	CoordStruct const where{20 * 256 + 128, 20 * 256 + 128, 0};
	CoordStruct const outside{5 * 256 + 128, 5 * 256 + 128, 0};

	static UnitTypeClass type;
	type.ArrayIndex = 0;
	type.Sight = 0;
	type.BombSight = 0;
	type.ThreatPosed = 0;
	type.SensorsSight = 0;
	type.ConsideredAircraft = false;

	// A vehicle.
	{
		Lander<FakeUnit> unit;
		unit.Type = &type;
		unit.Owner = &house;
		unit.Cloakable = true;
		unit.Animation.Value = 9;
		unit.Animation.Rate = 9;
		Check("unit: refused by the base, nothing set", !unit.UnitClass::Unlimbo(CoordStruct{0, 0, 0}, DirType::East)
			&& unit.SecondaryFacing.DesiredFacing.Raw == 0 && unit.CloakState == 0 && unit.Animation.Value == 9);
		unit.Animation.Timer.Clock = 55;
		Check("unit: placed", unit.UnitClass::Unlimbo(where, DirType::East) && !unit.InLimbo);
		Check("unit: the turret looks the way asked", unit.SecondaryFacing.DesiredFacing.Raw == 0x4000
			&& unit.SecondaryFacing.StartFacing.Raw == 0x4000);
		// TechnoClass::Unlimbo puts a unit inside the usable map in the
		// playfield.
		Check("unit: in the playfield it does not start cloaked", unit.IsInPlayfield && unit.CloakState == 0);
		Check("unit: the animation stands at stage 0", unit.Animation.Value == 0 && unit.Animation.Rate == 0
			&& unit.Animation.Timer.StartTime == 700 && unit.Animation.Timer.TimeLeft == 0
			&& unit.Animation.Timer.Clock == 55);
		unit.InLimbo = true;
		unit.IsOnMap = false;
	}
	{
		Lander<FakeUnit> unit;
		unit.Type = &type;
		unit.Owner = &house;
		unit.Cloakable = true;
		Check("unit: placed outside the usable map", unit.UnitClass::Unlimbo(outside, static_cast<DirType>(0xC1)));
		Check("unit: the facing byte is the word's high half", unit.SecondaryFacing.DesiredFacing.Raw == 0xC100);
		Check("unit: Cloakable and not in the playfield starts cloaked", !unit.IsInPlayfield && unit.CloakState == 2);
		unit.InLimbo = true;
		unit.IsOnMap = false;
		unit.CloakState = 0;
		unit.Cloakable = false;
		Check("unit: not Cloakable, not cloaked", unit.UnitClass::Unlimbo(outside, DirType::North) && unit.CloakState == 0);
		unit.InLimbo = true;
		unit.IsOnMap = false;
	}
	// A visceroid: a random stage 0 .. 29 from the scenario's generator,
	// stepping every frame. The base draws numbers of its own on the way
	// (the same for any unit placed like this), so the generator's state
	// before the stage is drawn is learnt from a plain unit on the same
	// seed.
	for (int which = 0; which < 2; ++which) {
		unsigned const seed = 1234u + static_cast<unsigned>(which);
		type.SmallVisceroid = false;
		type.LargeVisceroid = false;
		scenario.Random = Randomizer(seed);
		{
			Lander<FakeUnit> plain;
			plain.Type = &type;
			plain.Owner = &house;
			plain.Ready = false;
			Check("visceroid: the plain twin is placed", plain.UnitClass::Unlimbo(where, DirType::North));
			plain.InLimbo = true;
			plain.IsOnMap = false;
		}
		Randomizer twin = scenario.Random;
		int const expected = twin.RandomRanged(0, 29);
		type.SmallVisceroid = which == 0;
		type.LargeVisceroid = which == 1;
		scenario.Random = Randomizer(seed);
		Lander<FakeUnit> unit;
		unit.Type = &type;
		unit.Owner = &house;
		unit.Ready = false; // no mission is started on the way
		Check("visceroid: placed", unit.UnitClass::Unlimbo(where, DirType::North));
		Check("visceroid: a random stage, stepping", unit.Animation.Value == expected && unit.Animation.Rate == 1
			&& unit.Animation.Timer.StartTime == 700 && unit.Animation.Timer.TimeLeft == 1);
		Check("visceroid: one number drawn", scenario.Random.RandomRanged(0, 1000) == twin.RandomRanged(0, 1000)
			&& scenario.Random.RandomRanged(0, 1000) == twin.RandomRanged(0, 1000));
		unit.InLimbo = true;
		unit.IsOnMap = false;
	}
	type.SmallVisceroid = false;
	type.LargeVisceroid = false;

	// An aircraft.
	static AircraftTypeClass planeType;
	planeType.ArrayIndex = 0;
	planeType.Sight = 0;
	planeType.BombSight = 0;
	planeType.ThreatPosed = 0;
	planeType.SensorsSight = 0;
	planeType.ConsideredAircraft = false;
	planeType.FlightLevel = 600;
	static WeaponTypeClass camera;
	static WeaponTypeClass gun;
	camera.Camera = true;
	{
		// Inside the usable map and not Spawned: put on the ground. A type
		// that is not Selectable (or not Landable) becomes Spawned.
		Lander<FakeAircraft> plane;
		plane.Type = &planeType;
		plane.Owner = &house;
		plane.Animation.Value = 9;
		// (The zero position is not refused: the height is replaced first.)
		plane.InLimbo = false;
		Check("aircraft: refused by the base", !plane.AircraftClass::Unlimbo(where, DirType::East)
			&& !plane.Spawned && plane.SpeedsSet == 0 && plane.Animation.Value == 9);
		plane.InLimbo = true;
		plane.Height = 600;
		Check("aircraft: placed", plane.AircraftClass::Unlimbo(CoordStruct{where.X, where.Y, 9999}, DirType::South));
		Check("aircraft: on the ground inside the map", plane.Location.X == where.X && plane.Location.Y == where.Y
			&& plane.Location.Z == 0);
		Check("aircraft: not selectable, so Spawned", plane.Spawned);
		Check("aircraft: nobody aboard", !plane.HasPassengers);
		Check("aircraft: the facing", plane.SecondaryFacing.DesiredFacing.Raw == 0x8000);
		Check("aircraft: the animation steps from stage 0", plane.Animation.Value == 0 && plane.Animation.Rate == 1
			&& plane.Animation.Timer.StartTime == 700 && plane.Animation.Timer.TimeLeft == 1);
		Check("aircraft: at flight level, full speed", plane.SpeedsSet == 1 && plane.LastSpeed == 1.0);
		plane.InLimbo = true;
		plane.IsOnMap = false;
	}
	{
		// Spawned already: the flight level on top of the ground, also
		// inside the map. Selectable and Landable: Spawned is left as it
		// is without a weapon or with one that is no camera.
		planeType.Selectable = true;
		planeType.Landable = true;
		Lander<FakeAircraft> plane;
		plane.Type = &planeType;
		plane.Owner = &house;
		plane.Spawned = true;
		plane.Height = 599;
		Check("aircraft: a spawned one", plane.AircraftClass::Unlimbo(where, DirType::North));
		Check("aircraft: at flight level over the ground", plane.Location.Z == 600);
		Check("aircraft: not at flight level, speed zero", plane.SpeedsSet == 1 && plane.LastSpeed == 0.0);
		plane.InLimbo = true;
		plane.IsOnMap = false;
	}
	{
		// Outside the usable map: flight level too. The rules' level for a
		// type with -1.
		planeType.FlightLevel = -1;
		Lander<FakeAircraft> plane;
		plane.Type = &planeType;
		plane.Owner = &house;
		static FakeInfantry rider;
		plane.Passengers.FirstPassenger = &rider;
		plane.Passengers.NumPassengers = 1;
		Check("aircraft: outside the map", plane.AircraftClass::Unlimbo(outside, DirType::North));
		Check("aircraft: the rules' flight level", plane.Location.Z == 1500);
		Check("aircraft: selectable and landable without a weapon stays unspawned", !plane.Spawned);
		Check("aircraft: someone aboard", plane.HasPassengers);
		plane.Passengers.FirstPassenger = nullptr;
		plane.Passengers.NumPassengers = 0;
		plane.InLimbo = true;
		plane.IsOnMap = false;
	}
	planeType.FlightLevel = 600;
	{
		// A camera as weapon 0 makes it Spawned; another weapon does not.
		planeType.Weapon[0].WeaponType = &gun;
		Lander<FakeAircraft> plane;
		plane.Type = &planeType;
		plane.Owner = &house;
		Check("aircraft: with a gun", plane.AircraftClass::Unlimbo(where, DirType::North) && !plane.Spawned);
		plane.InLimbo = true;
		plane.IsOnMap = false;
		planeType.Weapon[0].WeaponType = &camera;
		Check("aircraft: with a camera", plane.AircraftClass::Unlimbo(where, DirType::North) && plane.Spawned);
		plane.InLimbo = true;
		plane.IsOnMap = false;
		planeType.Weapon[0].WeaponType = nullptr;
	}
	{
		// A missile keeps the height it was given.
		planeType.MissileSpawn = true;
		Lander<FakeAircraft> plane;
		plane.Type = &planeType;
		plane.Owner = &house;
		Check("aircraft: a missile", plane.AircraftClass::Unlimbo(CoordStruct{where.X, where.Y, 321}, DirType::North)
			&& plane.Location.Z == 321);
		plane.InLimbo = true;
		plane.IsOnMap = false;
		planeType.MissileSpawn = false;
	}
	{
		// LIBRARY Delta6 IsALoaner= (Phobos 0.5): over gamemd's answer.
		std::strcpy(planeType.ID, "W9ALOAN");
		CCINIClass ini;
		auto loaner = [&](Library::Id id, char const * value) {
			ini.WriteString("W9ALOAN", "IsALoaner", value);
			Library::Clear();
			Library::Select(id);
			Library::Read_Techno_Type(&planeType, &ini);
			Lander<FakeAircraft> plane;
			plane.Type = &planeType;
			plane.Owner = &house;
			bool const placed = plane.AircraftClass::Unlimbo(where, DirType::North);
			bool const answer = plane.Spawned;
			plane.InLimbo = true;
			plane.IsOnMap = false;
			return placed && answer;
		};
		Check("delta5 IsALoaner=yes, selectable and landable: not a loaner (gamemd)", !loaner(Library::Id::Delta5, "yes"));
		Check("delta6 IsALoaner=yes: a loaner", loaner(Library::Id::Delta6, "yes"));
		planeType.Selectable = false;
		Check("delta6 IsALoaner=no, not selectable: not a loaner", !loaner(Library::Id::Delta6, "no"));
		Check("delta6 not given: gamemd's (a loaner)", loaner(Library::Id::Delta6, ""));
		planeType.Selectable = true;
		Library::Clear();
		planeType.ID[0] = '\0';
	}
	planeType.Selectable = false;
	planeType.Landable = false;

	HouseClass::ArrayItems = savedHouses;
	HouseClass::ArrayCount = savedHouseCount;
	MapClass::Instance.MapRect = savedMap;
	MapClass::Instance.VisibleRect = savedVisible;
	ScenarioClass::Instance = savedScenario;
	TacticalClass::Instance = savedTactical;
	RulesClass::Instance = savedRules;
	Unsorted::CurrentFrame = savedFrame;
	Unsorted::BridgeHeight = savedBridgeHeight;
	Unsorted::LevelHeight = savedLevelHeight;
	Unsorted::ScenarioInit = savedInit;
	Game::IsActive = savedActive;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// Type destructors tell the rules (w13a_lastingrules.h).
	W13a::UseLastingRules();
	TestUnlimbo();
	W13a::UseLastingRules();
	if (failures == 0) {
		std::printf("w9a_unlimbo_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
