// VERIFIES 0x415A50
// VERIFIES 0x4155F0
// VERIFIES 0x4157C0
// The runs off the map (wave 13a): an aircraft's retreat to its house's
// edge and the spy plane's approach and overfly, on the wave 10a ground.
// Expected values by hand from the disassembly. The edge cell comes from
// MapClass::PickCellOnEdge (0x4AA440, converted in wave 13b): the test asks
// the map the same question first (Winged, the zero cell as start and
// fallback, checked, zone 0), with the scenario's generator put back so the
// mission draws the same numbers, and expects that cell; an edge not asked
// leaves the generator where it was. The sight calls are recorded by the
// aircraft.
#include "w13f_common.h"
#include "w12a_typerules.h"

#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "housetype/housetypeclass.h"
#include "library/alpha3.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <new>
#include <vector>

using namespace W13f;

namespace {

World * world = nullptr;

// An aircraft that records its sight taken back (-1 in the log) and given
// anew (the range), its weapon lookups and the missions queued.
struct Spy : Plane
{
	void UpdateSight(bool outerRingsOnly, bool unused, bool forHouse, HouseClass * house, int range) override
	{
		Sight.push_back(range);
		SightFlags += (outerRingsOnly ? 1 : 0) + (unused ? 1 : 0) + (forHouse ? 1 : 0) + (house != nullptr ? 1 : 0);
	}
	void vt_entry_48C(bool outerRingsOnly, bool unused, bool forHouse, HouseClass * house) override
	{
		Sight.push_back(-1);
		SightFlags += (outerRingsOnly ? 1 : 0) + (unused ? 1 : 0) + (forHouse ? 1 : 0) + (house != nullptr ? 1 : 0);
	}
	WeaponStruct * GetWeapon(int index) override
	{
		WeaponsAsked.push_back(index);
		return Plane::GetWeapon(index);
	}
	void QueueMission(Mission mission, bool start) override
	{
		Queued.push_back(mission);
		QueuedStart = QueuedStart || start;
		Plane::QueueMission(mission, start);
	}
	BulletClass * Fire(AbstractClass * target, int weaponIndex) override
	{
		Fired.push_back(weaponIndex);
		FiredAt = target;
		return nullptr;
	}
	std::vector<int> Fired;
	AbstractClass * FiredAt = nullptr;
	std::vector<int> Sight;
	int SightFlags = 0;
	std::vector<int> WeaponsAsked;
	std::vector<Mission> Queued;
	bool QueuedStart = false;
};

struct Things
{
	HouseTypeClass Country;
	HouseClass House;
	AircraftTypeClass Type;
	WeaponTypeClass Camera;
	BulletTypeClass Shell;
	Spy Jet;
	Things()
	{
		House.Type = &Country;
		House.ArrayIndex = 0;
		Camera.Projectile = &Shell;
		Camera.Range = 0x500;
		Camera.Damage = 9;
		Type.Weapon[0].WeaponType = &Camera;
		Jet.Type = &Type;
		Jet.Owner = &House;
		Jet.LastSightRange = 5;
	}
	~Things()
	{
		Jet.Target = nullptr;
		Jet.Destination = nullptr;
		Jet.Type = nullptr;
		Jet.Owner = nullptr;
		Type.Weapon[0].WeaponType = nullptr;
	}
	void Reset()
	{
		Jet.Sight.clear();
		Jet.SightFlags = 0;
		Jet.WeaponsAsked.clear();
		Jet.Queued.clear();
		Jet.QueuedStart = false;
		Jet.QueuedMission = Mission::None;
		Jet.DestinationsSet = 0;
		Jet.LastDestinationSet = nullptr;
		Jet.IsLocked = false;
	}
};

// What the map's search leaves for `edge` (a Winged object, no start, as
// AircraftClass's runs ask), the generator put back afterwards: the cell
// it picks, and the last cell off the map's array it examined (the map
// notes it in InvalidCell, IsWithinUsableArea). On this ground no edge
// cell qualifies and every edge answers the same fallback cell, so the
// edge walked is told by that trail.
struct EdgeAnswer
{
	CellClass * Cell;
	CellStruct Trail;
	bool operator==(EdgeAnswer const & other) const
	{
		return Cell == other.Cell && Trail.X == other.Trail.X && Trail.Y == other.Trail.Y;
	}
};

EdgeAnswer EdgeCell(int edge)
{
	Randomizer const saved = ScenarioClass::Instance->Random;
	CellStruct const none{InitialValues::g_889e68, InitialValues::g_889e6a};
	CellStruct buffer{0, 0};
	CellStruct const cell = *MapClass::Instance.PickCellOnEdge(&buffer, edge, none, none, 4, true, MovementZone::Normal);
	ScenarioClass::Instance->Random = saved;
	return EdgeAnswer{MapClass::Instance.GetCellAt(cell), MapClass::InvalidCell.MapCoords};
}

// The aircraft's destination and the search's trail against `expected`.
bool HeadedFor(Plane const & jet, EdgeAnswer const & expected)
{
	return EdgeAnswer{static_cast<CellClass *>(jet.LastDestinationSet), MapClass::InvalidCell.MapCoords} == expected;
}

// Whether the generator still stands where `before` did (its next draws
// agree), that is no edge was picked.
bool Untouched(Randomizer const & before)
{
	Randomizer a = before;
	Randomizer b = ScenarioClass::Instance->Random;
	for (int i = 0; i < 4; ++i) {
		if (a.RandomRanged(0, 0x7FFFFFFE) != b.RandomRanged(0, 0x7FFFFFFE)) {
			return false;
		}
	}
	return true;
}

void TestEdges()
{
	// The edge checks below tell the edges apart by their cells.
	EdgeAnswer const answers[4] = {EdgeCell(0), EdgeCell(1), EdgeCell(2), EdgeCell(3)};
	bool distinct = true;
	for (int i = 0; i < 4; ++i) {
		for (int j = i + 1; j < 4; ++j) {
			distinct = distinct && !(answers[i] == answers[j]);
		}
	}
	Check("edges: four different answers", distinct);
}

void TestRetreat()
{
	Things t;
	Spy & jet = t.Jet;
	Place(jet, Centre(5, 5, 1500));
	{
		// No destination, starting edge south (2): that edge, then the cell.
		t.House.StartingEdge = 2;
		t.House.Edge = 1;
		EdgeAnswer const edge = EdgeCell(2);
		CheckIs("retreat: 3", jet.AircraftClass::Mission_Retreat(), 3);
		Check("retreat: heads for the starting edge's cell", jet.DestinationsSet == 1 && HeadedFor(jet, edge));
	}
	{
		// A starting edge out of 0..3: the house's edge (GetEdge, east).
		t.Reset();
		t.House.StartingEdge = 4;
		t.House.Edge = 1;
		EdgeAnswer edge = EdgeCell(1);
		jet.AircraftClass::Mission_Retreat();
		Check("retreat: over 3, the house's edge", HeadedFor(jet, edge));
		t.Reset();
		t.House.StartingEdge = -1;
		t.House.Edge = 3;
		edge = EdgeCell(3);
		jet.AircraftClass::Mission_Retreat();
		Check("retreat: below 0, the house's edge", HeadedFor(jet, edge));
		// GetEdge reads an edge out of 0..3 as north.
		t.Reset();
		t.House.Edge = 9;
		edge = EdgeCell(0);
		jet.AircraftClass::Mission_Retreat();
		Check("retreat: both out of range, north", HeadedFor(jet, edge));
	}
	// (The zero cell, "none found", is no longer scripted: the map's search
	// answers a cell on this ground for every edge.)
	{
		// With a destination elsewhere: nothing; on its own cell: none.
		t.Reset();
		FakeObject far;
		jet.Destination = &far;
		Randomizer const before = ScenarioClass::Instance->Random;
		CheckIs("retreat, under way: 3", jet.AircraftClass::Mission_Retreat(), 3);
		Check("retreat, under way: nothing", Untouched(before) && jet.DestinationsSet == 0);
		jet.Destination = jet.GetCell();
		CheckIs("retreat, arrived: 3", jet.AircraftClass::Mission_Retreat(), 3);
		Check("retreat, arrived: the destination dropped", Untouched(before) && jet.DestinationsSet == 1
			&& jet.LastDestinationSet == nullptr);
		jet.Destination = nullptr;
	}
}

void TestApproach()
{
	Things t;
	Spy & jet = t.Jet;
	FakeObject site;
	Place(jet, Centre(2, 2, 1500));
	t.House.Edge = 0; // the opposite edge: south (2)
	jet.CurrentMission = Mission::SpyplaneApproach;
	// The answer is SpyPlaneCameraFrames: the constructor's 16 (the field is
	// read through a MERGE guard until RulesClass declares it).
	{
		// No target: no destination, Retreat queued; the distance is 0, so
		// SpyplaneOverfly is queued after it (quirk), locked, and it heads
		// for the opposite edge.
		EdgeAnswer const south = EdgeCell(2);
		CheckIs("approach, no target: the frames", jet.AircraftClass::Mission_SpyPlaneApproach(), 16);
		Check("approach, no target: Retreat, then SpyplaneOverfly", jet.Queued.size() == 2
			&& jet.Queued[0] == Mission::Retreat && jet.Queued[1] == Mission::SpyplaneOverfly && !jet.QueuedStart);
		Check("approach, no target: dropped, then the south edge's cell", jet.DestinationsSet == 2
			&& HeadedFor(jet, south) && jet.IsLocked);
		Check("approach, no target: no picture", jet.Sight.empty() && jet.WeaponsAsked.empty());
	}
	{
		// A target 8 cells away (2,048 leptons), no destination: heads
		// for it, nothing more.
		t.Reset();
		Randomizer const before = ScenarioClass::Instance->Random;
		Place(site, Centre(10, 2));
		jet.Target = &site;
		CheckIs("approach, no destination: the frames", jet.AircraftClass::Mission_SpyPlaneApproach(), 16);
		Check("approach, no destination: heads for the target", jet.DestinationsSet == 1 && jet.LastDestinationSet == &site
			&& jet.Queued.empty() && Untouched(before) && !jet.IsLocked && jet.Sight.empty());
		// With a destination, beyond the camera's range (0x500): nothing.
		t.Reset();
		jet.Destination = &site;
		jet.AircraftClass::Mission_SpyPlaneApproach();
		Check("approach, far: nothing", jet.DestinationsSet == 0 && jet.Queued.empty() && Untouched(before)
			&& jet.Sight.empty() && jet.WeaponsAsked.size() == 1 && jet.WeaponsAsked[0] == 0);
		// 4 cells (1,024 leptons): within range, over 0x300: the picture
		// (sight taken back, given anew with the Damage 9), nothing queued.
		t.Reset();
		Place(site, Centre(6, 2));
		jet.AircraftClass::Mission_SpyPlaneApproach();
		Check("approach, in range: the picture", jet.Sight.size() == 2 && jet.Sight[0] == -1 && jet.Sight[1] == 9
			&& jet.SightFlags == 0 && jet.WeaponsAsked.size() == 2);
		Check("approach, in range: not yet over", jet.Queued.empty() && Untouched(before) && !jet.IsLocked
			&& jet.DestinationsSet == 0);
		// The range is inclusive: exactly 1,024.
		t.Reset();
		t.Camera.Range = 1024;
		jet.AircraftClass::Mission_SpyPlaneApproach();
		Check("approach, at the range: the picture", jet.Sight.size() == 2);
		t.Reset();
		t.Camera.Range = 1023;
		jet.AircraftClass::Mission_SpyPlaneApproach();
		Check("approach, just beyond: none", jet.Sight.empty());
		t.Camera.Range = 0x500;
		// 3 cells (768 = 0x300): the picture, then over: SpyplaneOverfly,
		// locked, the opposite edge.
		t.Reset();
		Place(site, Centre(5, 2));
		EdgeAnswer const south = EdgeCell(2);
		CheckIs("approach, over: the frames", jet.AircraftClass::Mission_SpyPlaneApproach(), 16);
		Check("approach, over: the picture", jet.Sight.size() == 2 && jet.Sight[1] == 9);
		Check("approach, over: overfly queued, locked, the edge", jet.Queued.size() == 1
			&& jet.Queued[0] == Mission::SpyplaneOverfly && jet.IsLocked
			&& jet.DestinationsSet == 1 && HeadedFor(jet, south));
		// The opposite edge follows the house's edge (east: west).
		t.Reset();
		t.House.Edge = 1;
		EdgeAnswer const west = EdgeCell(3);
		jet.AircraftClass::Mission_SpyPlaneApproach();
		Check("approach, over: the edge opposite east", HeadedFor(jet, west));
		t.House.Edge = 0;
	}
	if constexpr (Fixes::Enabled) {
		// FIX AircraftCameraNoWeapon: no weapon type, no picture (the
		// executable reads through the null).
		t.Reset();
		Place(site, Centre(6, 2));
		t.Type.Weapon[0].WeaponType = nullptr;
		jet.AircraftClass::Mission_SpyPlaneApproach();
		Check("approach, no weapon: no picture", jet.Sight.empty() && jet.WeaponsAsked.size() == 1);
		t.Type.Weapon[0].WeaponType = &t.Camera;
	}
	jet.Target = nullptr;
	jet.Destination = nullptr;
}

void TestOverfly()
{
	Things t;
	Spy & jet = t.Jet;
	FakeObject site;
	Place(jet, Centre(2, 2, 1500));
	t.House.Edge = 2; // the opposite edge: north (0)
	{
		// In range, no destination: the picture, then the opposite edge.
		EdgeAnswer const north = EdgeCell(0);
		Place(site, Centre(6, 2));
		jet.Target = &site;
		CheckIs("overfly: 3", jet.AircraftClass::Mission_SpyPlaneOverfly(), 3);
		Check("overfly: the picture", jet.Sight.size() == 2 && jet.Sight[0] == -1 && jet.Sight[1] == 9
			&& jet.SightFlags == 0 && jet.WeaponsAsked.size() == 2);
		Check("overfly: the opposite edge", jet.DestinationsSet == 1 && HeadedFor(jet, north));
		Check("overfly: nothing queued, not locked", jet.Queued.empty() && !jet.IsLocked);
	}
	{
		// Out of range, under way: nothing.
		t.Reset();
		Randomizer const before = ScenarioClass::Instance->Random;
		Place(site, Centre(10, 2));
		FakeObject far;
		jet.Destination = &far;
		CheckIs("overfly, far: 3", jet.AircraftClass::Mission_SpyPlaneOverfly(), 3);
		Check("overfly, far: nothing", jet.Sight.empty() && Untouched(before) && jet.DestinationsSet == 0
			&& jet.WeaponsAsked.size() == 1);
		// No target: the distance is 0, within range: a picture.
		t.Reset();
		jet.Target = nullptr;
		jet.AircraftClass::Mission_SpyPlaneOverfly();
		Check("overfly, no target: a picture", jet.Sight.size() == 2 && Untouched(before));
		// A negative range: 0 is beyond it.
		t.Reset();
		t.Camera.Range = -1;
		jet.AircraftClass::Mission_SpyPlaneOverfly();
		Check("overfly, no target, negative range: none", jet.Sight.empty());
		t.Camera.Range = 0x500;
		jet.Destination = nullptr;
	}
}

// Library Alpha 3 IsAirstrike (RockPatch 1.06): a plane an airstrike sent
// fires its first weapon at its target once where the spy plane takes its
// picture, and takes none; its tag goes with it.
void TestAirstrike()
{
	FakeObject site;
	{
		Things t;
		Spy & jet = t.Jet;
		Place(jet, Centre(2, 2, 1500));
		Place(site, Centre(6, 2));
		jet.Target = &site;
		jet.Destination = &site;
		Library::Alpha3::Tag_Airstrike(&jet);
		jet.AircraftClass::Mission_SpyPlaneApproach();
		Check("airstrike, in range: fires once at the target, no picture", jet.Fired.size() == 1 && jet.Fired[0] == 0
			&& jet.FiredAt == &site && jet.Sight.empty() && jet.Queued.empty());
		t.Reset();
		jet.AircraftClass::Mission_SpyPlaneApproach();
		Check("airstrike, again: no second shot, no picture", jet.Fired.size() == 1 && jet.Sight.empty());
		t.Reset();
		jet.Destination = nullptr;
		jet.AircraftClass::Mission_SpyPlaneOverfly();
		Check("airstrike, overfly: no shot, no picture", jet.Fired.size() == 1 && jet.Sight.empty()
			&& jet.DestinationsSet == 1);
		// Over (3 cells): the spy plane's way out after the shot.
		t.Reset();
		jet.Fired.clear();
		Library::Alpha3::Untag_Airstrike(&jet);
		Library::Alpha3::Tag_Airstrike(&jet);
		jet.Destination = &site;
		Place(site, Centre(5, 2));
		jet.AircraftClass::Mission_SpyPlaneApproach();
		Check("airstrike, over: the shot, then overfly, locked", jet.Fired.size() == 1 && jet.Sight.empty()
			&& jet.Queued.size() == 1 && jet.Queued[0] == Mission::SpyplaneOverfly && jet.IsLocked);
		// Untagged: the spy plane's picture again.
		Library::Alpha3::Untag_Airstrike(&jet);
		t.Reset();
		Place(site, Centre(6, 2));
		jet.AircraftClass::Mission_SpyPlaneApproach();
		Check("airstrike, untagged: the picture", jet.Fired.size() == 1 && jet.Sight.size() == 2);
		// Tagged again (and fired) when the plane goes: the destructor
		// untags it.
		Library::Alpha3::Tag_Airstrike(&jet);
		Check("airstrike: a tagged plane strikes", Library::Alpha3::Airstrike_Strike(&jet) && jet.Fired.size() == 2);
		jet.Target = nullptr;
		jet.Destination = nullptr;
		AircraftClass * const gone = &jet;
		t.~Things();
		new (&t) Things;
		Check("airstrike: the tag goes with the plane", !Library::Alpha3::Airstrike_Strike(gone));
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World w;
	world = &w;
	TestEdges();
	TestRetreat();
	TestApproach();
	TestOverfly();
	TestAirstrike();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
