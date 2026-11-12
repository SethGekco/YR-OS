// VERIFIES 0x415A50
// VERIFIES 0x4155F0
// VERIFIES 0x4157C0
// The runs off the map (wave 13a): an aircraft's retreat to its house's
// edge and the spy plane's approach and overfly, on the wave 10a ground.
// Expected values by hand from the disassembly. The edge cell comes from
// MapClass::PickCellOnEdge (0x4AA440, not converted), whose seam the test
// answers and records; the sight calls are recorded by the aircraft.
#include "w13f_common.h"

#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/pending.h"
#include "types/weapontypeclass.h"

#include <cstdio>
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

// The edge seam: answers Answer (written to the buffer), records each ask.
struct EdgeSeam
{
	struct Ask
	{
		MapClass const * Self;
		int Edge;
		CellStruct Current;
		CellStruct Fallback;
		int Speed;
		bool Validate;
		int Zone;
	};
	std::vector<Ask> Asks;
	CellStruct Answer{3, 7};
	Pending::Handler Handler{0x4AA440, [this](MapClass const * self, CellStruct * buffer, int edge, CellStruct const * current,
		CellStruct const * fallback, int speedType, bool validate, int zone) -> CellStruct * {
		Asks.push_back(Ask{self, edge, *current, *fallback, speedType, validate, zone});
		*buffer = Answer;
		return buffer;
	}};
	bool Asked(int edge) const
	{
		if (Asks.size() != 1) {
			return false;
		}
		Ask const & ask = Asks[0];
		CellStruct const none{InitialValues::g_889e68, InitialValues::g_889e6a};
		return ask.Self == &MapClass::Instance && ask.Edge == edge && ask.Current.X == none.X && ask.Current.Y == none.Y
			&& ask.Fallback.X == none.X && ask.Fallback.Y == none.Y && ask.Speed == 4 && ask.Validate && ask.Zone == 0;
	}
};

void TestRetreat()
{
	Things t;
	Spy & jet = t.Jet;
	Place(jet, Centre(5, 5, 1500));
	CellClass * const there = MapClass::Instance.GetCellAt(CellStruct{3, 7});
	{
		// No destination, starting edge south (2): that edge, then the cell.
		EdgeSeam seam;
		t.House.StartingEdge = 2;
		t.House.Edge = 1;
		CheckIs("retreat: 3", jet.AircraftClass::Mission_Retreat(), 3);
		Check("retreat: the starting edge asked, Winged, checked", seam.Asked(2));
		Check("retreat: heads for the cell", jet.DestinationsSet == 1 && jet.LastDestinationSet == there);
	}
	{
		// A starting edge out of 0..3: the house's edge (GetEdge, east).
		t.Reset();
		EdgeSeam seam;
		t.House.StartingEdge = 4;
		t.House.Edge = 1;
		jet.AircraftClass::Mission_Retreat();
		Check("retreat: over 3, the house's edge", seam.Asked(1) && jet.LastDestinationSet == there);
		t.Reset();
		seam.Asks.clear();
		t.House.StartingEdge = -1;
		t.House.Edge = 3;
		jet.AircraftClass::Mission_Retreat();
		Check("retreat: below 0, the house's edge", seam.Asked(3));
		// GetEdge reads an edge out of 0..3 as north.
		t.Reset();
		seam.Asks.clear();
		t.House.Edge = 9;
		jet.AircraftClass::Mission_Retreat();
		Check("retreat: both out of range, north", seam.Asked(0));
	}
	{
		// No cell found (the zero cell): it stays put.
		t.Reset();
		EdgeSeam seam;
		seam.Answer = CellStruct{InitialValues::g_889e68, InitialValues::g_889e6a};
		t.House.StartingEdge = 0;
		CheckIs("retreat, none found: 3", jet.AircraftClass::Mission_Retreat(), 3);
		Check("retreat, none found: no destination set", seam.Asked(0) && jet.DestinationsSet == 0);
	}
	{
		// With a destination elsewhere: nothing; on its own cell: none.
		t.Reset();
		EdgeSeam seam;
		FakeObject far;
		jet.Destination = &far;
		CheckIs("retreat, under way: 3", jet.AircraftClass::Mission_Retreat(), 3);
		Check("retreat, under way: nothing", seam.Asks.empty() && jet.DestinationsSet == 0);
		jet.Destination = jet.GetCell();
		CheckIs("retreat, arrived: 3", jet.AircraftClass::Mission_Retreat(), 3);
		Check("retreat, arrived: the destination dropped", seam.Asks.empty() && jet.DestinationsSet == 1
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
	CellClass * const there = MapClass::Instance.GetCellAt(CellStruct{3, 7});
	t.House.Edge = 0; // the opposite edge: south (2)
	jet.CurrentMission = Mission::SpyplaneApproach;
	// The answer is SpyPlaneCameraFrames: the constructor's 16 (the field is
	// read through a MERGE guard until RulesClass declares it).
	{
		// No target: no destination, Retreat queued; the distance is 0, so
		// SpyplaneOverfly is queued after it (quirk), locked, and it heads
		// for the opposite edge.
		EdgeSeam seam;
		CheckIs("approach, no target: the frames", jet.AircraftClass::Mission_SpyPlaneApproach(), 16);
		Check("approach, no target: Retreat, then SpyplaneOverfly", jet.Queued.size() == 2
			&& jet.Queued[0] == Mission::Retreat && jet.Queued[1] == Mission::SpyplaneOverfly && !jet.QueuedStart);
		Check("approach, no target: dropped, then the edge cell", jet.DestinationsSet == 2 && jet.LastDestinationSet == there
			&& seam.Asked(2) && jet.IsLocked);
		Check("approach, no target: no picture", jet.Sight.empty() && jet.WeaponsAsked.empty());
	}
	{
		// A target 8 cells away (2,048 leptons), no destination: heads
		// for it, nothing more.
		t.Reset();
		EdgeSeam seam;
		Place(site, Centre(10, 2));
		jet.Target = &site;
		CheckIs("approach, no destination: the frames", jet.AircraftClass::Mission_SpyPlaneApproach(), 16);
		Check("approach, no destination: heads for the target", jet.DestinationsSet == 1 && jet.LastDestinationSet == &site
			&& jet.Queued.empty() && seam.Asks.empty() && !jet.IsLocked && jet.Sight.empty());
		// With a destination, beyond the camera's range (0x500): nothing.
		t.Reset();
		jet.Destination = &site;
		jet.AircraftClass::Mission_SpyPlaneApproach();
		Check("approach, far: nothing", jet.DestinationsSet == 0 && jet.Queued.empty() && seam.Asks.empty()
			&& jet.Sight.empty() && jet.WeaponsAsked.size() == 1 && jet.WeaponsAsked[0] == 0);
		// 4 cells (1,024 leptons): within range, over 0x300: the picture
		// (sight taken back, given anew with the Damage 9), nothing queued.
		t.Reset();
		Place(site, Centre(6, 2));
		jet.AircraftClass::Mission_SpyPlaneApproach();
		Check("approach, in range: the picture", jet.Sight.size() == 2 && jet.Sight[0] == -1 && jet.Sight[1] == 9
			&& jet.SightFlags == 0 && jet.WeaponsAsked.size() == 2);
		Check("approach, in range: not yet over", jet.Queued.empty() && seam.Asks.empty() && !jet.IsLocked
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
		CheckIs("approach, over: the frames", jet.AircraftClass::Mission_SpyPlaneApproach(), 16);
		Check("approach, over: the picture", jet.Sight.size() == 2 && jet.Sight[1] == 9);
		Check("approach, over: overfly queued, locked, the edge", jet.Queued.size() == 1
			&& jet.Queued[0] == Mission::SpyplaneOverfly && jet.IsLocked && seam.Asked(2)
			&& jet.DestinationsSet == 1 && jet.LastDestinationSet == there);
		// The opposite edge follows the house's edge (east: west).
		t.Reset();
		seam.Asks.clear();
		t.House.Edge = 1;
		jet.AircraftClass::Mission_SpyPlaneApproach();
		Check("approach, over: the edge opposite east", seam.Asked(3));
		t.House.Edge = 0;
		// No edge cell: locked, no destination set.
		t.Reset();
		seam.Asks.clear();
		seam.Answer = CellStruct{InitialValues::g_889e68, InitialValues::g_889e6a};
		jet.AircraftClass::Mission_SpyPlaneApproach();
		Check("approach, over, no cell: no destination", seam.Asked(2) && jet.IsLocked && jet.DestinationsSet == 0);
	}
	{
		// Deliberate change: no weapon type, no picture (the executable
		// reads through the null).
		t.Reset();
		EdgeSeam seam;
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
	CellClass * const there = MapClass::Instance.GetCellAt(CellStruct{3, 7});
	t.House.Edge = 2; // the opposite edge: north (0)
	{
		// In range, no destination: the picture, then the opposite edge.
		EdgeSeam seam;
		Place(site, Centre(6, 2));
		jet.Target = &site;
		CheckIs("overfly: 3", jet.AircraftClass::Mission_SpyPlaneOverfly(), 3);
		Check("overfly: the picture", jet.Sight.size() == 2 && jet.Sight[0] == -1 && jet.Sight[1] == 9
			&& jet.SightFlags == 0 && jet.WeaponsAsked.size() == 2);
		Check("overfly: the opposite edge", seam.Asked(0) && jet.DestinationsSet == 1 && jet.LastDestinationSet == there);
		Check("overfly: nothing queued, not locked", jet.Queued.empty() && !jet.IsLocked);
	}
	{
		// Out of range, under way: nothing.
		t.Reset();
		EdgeSeam seam;
		Place(site, Centre(10, 2));
		FakeObject far;
		jet.Destination = &far;
		CheckIs("overfly, far: 3", jet.AircraftClass::Mission_SpyPlaneOverfly(), 3);
		Check("overfly, far: nothing", jet.Sight.empty() && seam.Asks.empty() && jet.DestinationsSet == 0
			&& jet.WeaponsAsked.size() == 1);
		// No target: the distance is 0, within range: a picture.
		t.Reset();
		jet.Target = nullptr;
		jet.AircraftClass::Mission_SpyPlaneOverfly();
		Check("overfly, no target: a picture", jet.Sight.size() == 2 && seam.Asks.empty());
		// A negative range: 0 is beyond it.
		t.Reset();
		t.Camera.Range = -1;
		jet.AircraftClass::Mission_SpyPlaneOverfly();
		Check("overfly, no target, negative range: none", jet.Sight.empty());
		t.Camera.Range = 0x500;
		jet.Destination = nullptr;
	}
}

} // namespace

int main()
{
	static World w;
	world = &w;
	TestRetreat();
	TestApproach();
	TestOverfly();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
