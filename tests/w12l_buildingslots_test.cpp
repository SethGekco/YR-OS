// VERIFIES 0x447E90
// VERIFIES 0x449440
// VERIFIES 0x4494C0
// VERIFIES 0x44F5C0
// VERIFIES 0x44D6A0
// VERIFIES 0x456640
// VERIFIES 0x4576F0
// VERIFIES 0x447E00
// VERIFIES 0x459F20
// Expected values by hand from the pseudocode and the disassembly:
// BuildingClass's entries of slots its bases declare. The dock (slot 42)
// and the type's placement question (BuildingTypeClass slot 42) are
// recorders; the cell question of a building that can pack up is the real
// CellClass::CanThisExistHere on the wave 10a ground (yes during scenario
// setup, no with a techno standing there). The radar flash is the real
// RadarClass::RefreshCrd on a 10 x 10 radar. The hijack sweep uses real
// units whose destination point (slot 19) is scripted and whose scatter
// (slot 93) records.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "radar/radarclass.h"
#include "session/sessionclass.h"

#include <cstdio>

using namespace W12n;

namespace {

World * world = nullptr;

// A building type whose placement question records and answers Fits.
class PlacingType : public BuildingTypeClass
{
public:
	bool CanPlaceHere(CellStruct * cell, HouseClass * owner) const override
	{
		++Asked;
		AskedCell = *cell;
		AskedOwner = owner;
		return Fits;
	}
	bool Fits = true;
	mutable int Asked = 0;
	mutable CellStruct AskedCell{-1, -1};
	mutable HouseClass * AskedOwner = nullptr;
};

// A building whose dock (slot 42) is DockAt, recorded.
class Dock : public FakeBuilding
{
public:
	CoordStruct * GetDockCoords(CoordStruct * result, TechnoClass * docker) const override
	{
		++DockAsked;
		LastDocker = docker;
		*result = DockAt;
		return result;
	}
	CoordStruct DockAt{0, 0, 0};
	mutable int DockAsked = 0;
	mutable TechnoClass * LastDocker = nullptr;
};

// A vehicle whose destination point (slot 19) is Going and whose scatter
// records.
struct Hijackee : Vehicle
{
	CoordStruct * GetDestination(CoordStruct * result, TechnoClass * docker) const override
	{
		(void)docker;
		*result = Going;
		return result;
	}
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		ScatteredFrom = coords;
		ScatterFlags = (ignoreMission ? 1 : 0) | (ignoreDestination ? 2 : 0);
	}
	CoordStruct Going{0, 0, 0};
	int Scatters = 0;
	CoordStruct ScatteredFrom{-1, -1, -1};
	int ScatterFlags = -1;
};

// A radar surface of a given size.
class SizedSurface : public Surface
{
public:
	SizedSurface(int width, int height) : Width(width), Height(height) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetWidth() const override { return Width; }
	int GetHeight() const override { return Height; }
	int Width;
	int Height;
};

struct Setup
{
	Setup()
	{
		world->Reset();
		type = new PlacingType();
		type->Strength = 100;
		house = new HouseClass();
		building = new Dock();
		building->Type = type;
		building->Owner = house;
		Place(*building, Centre(5, 5));
	}
	~Setup()
	{
		Retire(*building);
		delete building;
		delete type;
		delete house;
	}
	PlacingType * type;
	HouseClass * house;
	Dock * building;
};

void TestDestinationAndDistance()
{
	Setup s;
	Dock & b = *s.building;
	b.DockAt = CoordStruct{100, 200, 30};
	CoordStruct got{-1, -1, -1};
	FakeTechno docker(AbstractType::Unit);
	CoordStruct * const returned = b.BuildingClass::GetDestination(&got, &docker);
	Check("destination: a plain building, its centre", returned == &got && got.X == 5 * 256 + 128
		&& got.Y == 5 * 256 + 128 && got.Z == 0 && b.DockAsked == 0);
	bool * const kinds[3] = {&s.type->Helipad, &s.type->UnitRepair, &s.type->Bunker};
	char const * const names[3] = {"destination: a helipad, its dock", "destination: a repair bay, its dock",
		"destination: a bunker, its dock"};
	for (int i = 0; i < 3; ++i) {
		*kinds[i] = true;
		b.DockAsked = 0;
		b.LastDocker = nullptr;
		got = CoordStruct{-1, -1, -1};
		b.BuildingClass::GetDestination(&got, &docker);
		Check(names[i], got.X == 100 && got.Y == 200 && got.Z == 30 && b.DockAsked == 1 && b.LastDocker == &docker);
		*kinds[i] = false;
	}

	// The distance to the dock: sqrt(dy^2 + dz^2 + dx^2), chopped.
	FakeTechno visitor(AbstractType::Unit);
	Place(visitor, CoordStruct{1000, 1000, 0});
	b.DockAt = CoordStruct{1400, 1300, 0};
	b.DockAsked = 0;
	CheckIs("distance: 400, 300 -> 500", b.BuildingClass::DistanceToDockingCoord(&visitor), 500);
	Check("distance: the object is the docker", b.DockAsked == 1 && b.LastDocker == &visitor);
	b.DockAt = CoordStruct{1010, 990, 10};
	// sqrt(300) = 17.32: 17.
	CheckIs("distance: chopped", b.BuildingClass::DistanceToDockingCoord(&visitor), 17);
}

void TestCellOccupied()
{
	Setup s;
	Dock & b = *s.building;
	CellClass & cell = world->At(7, 3);
	s.type->Fits = true;
	CheckIs("occupied: the type says it fits: OK", b.BuildingClass::IsCellOccupied(&cell, FacingType{}, 0, nullptr, false), 0);
	Check("occupied: the type was asked about the cell for the owner", s.type->Asked == 1 && s.type->AskedCell.X == 7
		&& s.type->AskedCell.Y == 3 && s.type->AskedOwner == s.house);
	s.type->Fits = false;
	CheckIs("occupied: it does not: No", b.BuildingClass::IsCellOccupied(&cell, FacingType{}, 0, nullptr, false), 7);

	// One that can pack up, off the map: still the type.
	UnitTypeClass mcv;
	s.type->UndeploysInto = &mcv;
	b.IsOnMap = false;
	s.type->Asked = 0;
	CheckIs("occupied: packs up, off the map: the type", b.BuildingClass::IsCellOccupied(&cell, FacingType{}, 0, nullptr, false), 7);
	Check("occupied: packs up, off the map: asked", s.type->Asked == 1);

	// On the map the cell answers: yes during scenario setup...
	b.IsOnMap = true;
	s.type->Asked = 0;
	int const init = Unsorted::ScenarioInit;
	Unsorted::ScenarioInit = 1;
	CheckIs("occupied: packs up, on the map, setup: the cell says yes", b.BuildingClass::IsCellOccupied(&cell, FacingType{}, 0, nullptr, false), 0);
	Unsorted::ScenarioInit = init;
	// ...and no with a techno standing there.
	FakeTechno other(AbstractType::Unit);
	Place(other, Centre(7, 3));
	cell.FirstObject = &other;
	CheckIs("occupied: packs up, on the map, taken: the cell says no", b.BuildingClass::IsCellOccupied(&cell, FacingType{}, 0, nullptr, false), 7);
	cell.FirstObject = nullptr;
	Check("occupied: packs up, on the map: the type not asked", s.type->Asked == 0);
	s.type->UndeploysInto = nullptr;
}

void TestCanBeSold()
{
	Setup s;
	Dock & b = *s.building;
	b.HasBuildUp = true;
	b.BState = 1;
	b.CurrentMission = Mission::Guard;
	Check("sell: built up, in a state, guarding", b.BuildingClass::CanBeSold());
	s.type->Unsellable = true;
	Check("sell: unsellable", !b.BuildingClass::CanBeSold());
	s.type->Unsellable = false;
	FakeTechno drainer(AbstractType::Building);
	b.DrainingMe = &drainer;
	Check("sell: being drained", !b.BuildingClass::CanBeSold());
	b.DrainingMe = nullptr;
	b.CurrentMission = Mission::Selling;
	Check("sell: already selling", !b.BuildingClass::CanBeSold());
	b.CurrentMission = Mission::Construction;
	Check("sell: still being built", !b.BuildingClass::CanBeSold());
	b.CurrentMission = Mission::Guard;
	b.BState = 0;
	Check("sell: state 0", !b.BuildingClass::CanBeSold());
	b.BState = 1;
	b.HasBuildUp = false;
	Check("sell: no build-up", !b.BuildingClass::CanBeSold());
	s.type->FirestormWall = true;
	s.house->FirestormActive = false;
	Check("sell: a firestorm wall, the firestorm off", b.BuildingClass::CanBeSold());
	s.house->FirestormActive = true;
	Check("sell: a firestorm wall, the firestorm on", !b.BuildingClass::CanBeSold());
	s.type->FirestormWall = false;
}

void TestControllable()
{
	Setup s;
	Dock & b = *s.building;
	Check("control: nothing to do", !b.BuildingClass::IsControllable());
	s.type->Factory = AbstractType::UnitType;
	Check("control: a vehicle factory", b.BuildingClass::IsControllable());
	b.EMPLockRemaining = 5;
	Check("control: locked by a pulse", !b.BuildingClass::IsControllable());
	b.EMPLockRemaining = 0x80000000u; // negative as a signed number
	Check("control: a negative lock counts as none", b.BuildingClass::IsControllable());
	b.EMPLockRemaining = 0;
	s.type->Factory = AbstractType::None;

	UnitTypeClass mcv;
	s.type->UndeploysInto = &mcv;
	Check("control: packs up", b.BuildingClass::IsControllable());
	s.type->ConstructionYard = true;
	int const mode = SessionClass::Instance.GameMode;
	bool const redeploy = Unsorted::MCVRedeploy;
	SessionClass::Instance.GameMode = 1;
	Unsorted::MCVRedeploy = true;
	s.house->IsHumanPlayer = true;
	Check("control: a yard, human, skirmish, redeploy", b.BuildingClass::IsControllable());
	FakeTechno master(AbstractType::Infantry);
	b.MindControlledBy = &master;
	Check("control: a yard, mind controlled", !b.BuildingClass::IsControllable());
	b.MindControlledBy = nullptr;
	Unsorted::MCVRedeploy = false;
	Check("control: a yard, no redeploy", !b.BuildingClass::IsControllable());
	Unsorted::MCVRedeploy = true;
	SessionClass::Instance.GameMode = 0;
	Check("control: a yard, campaign", !b.BuildingClass::IsControllable());
	SessionClass::Instance.GameMode = 1;
	s.house->IsHumanPlayer = false;
	Check("control: a yard, computer", !b.BuildingClass::IsControllable());
	SessionClass::Instance.GameMode = mode;
	Unsorted::MCVRedeploy = redeploy;
	s.type->ConstructionYard = false;
	s.type->UndeploysInto = nullptr;
}

void TestIdle()
{
	Setup s;
	Dock & b = *s.building;
	int const init = Unsorted::ScenarioInit;
	bool const armageddon = Unsorted::ArmageddonMode;
	Unsorted::ScenarioInit = 0;
	Unsorted::ArmageddonMode = false;
	b.BState = -1;
	b.CurrentMission = Mission::None;
	b.QueuedMission = Mission::None;
	Check("idle: first placed: false", !b.BuildingClass::EnterIdleMode(true, false));
	Check("idle: first placed: building up, construction queued", b.BState == 0 && b.QueuedMission == Mission::Construction);

	b.BState = -1;
	b.QueuedMission = Mission::None;
	Check("idle: not first: false", !b.BuildingClass::EnterIdleMode(false, false));
	Check("idle: not first: idle state, guard queued", b.BState == 1 && b.QueuedMission == Mission::Guard);

	b.BState = -1;
	b.QueuedMission = Mission::None;
	Unsorted::ArmageddonMode = true;
	b.BuildingClass::EnterIdleMode(true, false);
	Check("idle: first placed in armageddon: idle", b.BState == 1 && b.QueuedMission == Mission::Guard);
	Unsorted::ArmageddonMode = false;

	b.BState = -1;
	b.QueuedMission = Mission::None;
	Unsorted::ScenarioInit = 1;
	b.BuildingClass::EnterIdleMode(true, false);
	Check("idle: first placed during setup: idle", b.BState == 1 && b.QueuedMission == Mission::Guard);
	Unsorted::ScenarioInit = init;
	Unsorted::ArmageddonMode = armageddon;
}

void TestRadarFlash()
{
	Setup s;
	Dock & b = *s.building;
	RadarClass & radar = RadarClass::Instance;
	SizedSurface surface(10, 10);
	unsigned char bits[16] = {};
	Surface * const oldSurface = radar.unknown_121C;
	unsigned char * const oldBits = radar.unknown_1274;
	int const queued = radar.unknown_points_125C.Count;
	radar.unknown_121C = &surface;
	radar.unknown_1274 = bits;
	DynamicVectorClass<Point2D> & pixels = radar.FoundationTypePixels[static_cast<int>(s.type->Shape)];
	pixels.AddItem(Point2D{0, 0});
	pixels.AddItem(Point2D{1, 0});
	pixels.AddItem(Point2D{9, 9}); // off the 10 x 10 radar once moved
	b.RadarPosition = Point2D{3, 4};
	b.BuildingClass::RadarTrackingFlash();
	Check("radar flash: the two foundation pixels refreshed", radar.unknown_points_125C.Count == queued + 2
		&& radar.unknown_points_125C.Items[queued].X == 3 && radar.unknown_points_125C.Items[queued].Y == 4
		&& radar.unknown_points_125C.Items[queued + 1].X == 4 && radar.unknown_points_125C.Items[queued + 1].Y == 4);
	pixels.Clear();
	radar.unknown_points_125C.Count = queued;
	radar.unknown_bool_14D9 = false;
	radar.unknown_121C = oldSurface;
	radar.unknown_1274 = oldBits;
}

void TestHijacked()
{
	Setup s;
	Dock & b = *s.building;
	world->At(5, 5).FirstObject = &b;
	UnitTypeClass carType;
	carType.Strength = 100;
	Hijackee here;   // heading for the building, nowhere in particular
	Hijackee docking; // heading for the building, its destination the building
	Hijackee other;  // heading for the building, its destination something else
	Hijackee away;   // heading elsewhere
	Hijackee dead;   // heading for the building, not alive
	FakeTechno elsewhere(AbstractType::Unit);
	Hijackee * const all[5] = {&here, &docking, &other, &away, &dead};
	for (Hijackee * unit : all) {
		unit->Type = &carType;
		unit->Owner = s.house;
		unit->IsAlive = true;
		unit->Going = CoordStruct{5 * 256 + 20, 5 * 256 + 200, 0};
	}
	// (The default constructor lists nothing; they are lent to the array.)
	int const units = UnitClass::Array.Count;
	for (Hijackee * unit : all) {
		UnitClass::Array.AddItem(unit);
	}
	docking.Destination = &b;
	other.Destination = &elsewhere;
	away.Going = CoordStruct{8 * 256, 8 * 256, 0};
	dead.IsAlive = false;
	Game::IsActive = true;
	b.BuildingClass::GotHijacked();
	Game::IsActive = false;
	Check("hijacked: one going nowhere scatters, from no position, ignoring both", here.Scatters == 1
		&& here.ScatteredFrom.X == 0 && here.ScatteredFrom.Y == 0 && here.ScatteredFrom.Z == 0 && here.ScatterFlags == 3);
	Check("hijacked: one docking here scatters", docking.Scatters == 1);
	Check("hijacked: one with another destination does not", other.Scatters == 0);
	Check("hijacked: one heading elsewhere does not", away.Scatters == 0);
	Check("hijacked: a dead one does not", dead.Scatters == 0);
	world->At(5, 5).FirstObject = nullptr;
	UnitClass::Array.Count = units;
	for (Hijackee * unit : all) {
		unit->Type = nullptr;
		unit->Owner = nullptr;
		unit->Destination = nullptr;
	}
}

void TestDelete()
{
	world->Reset();
	BuildingClass * const building = new FakeBuilding();
	// (Listed as the full constructor would.)
	int const count = BuildingClass::Array.Count;
	BuildingClass::Array.AddItem(building);
	Retire(*building);
	delete building; // the deleting destructor, through the base
	CheckIs("delete: unlisted", BuildingClass::Array.Count, count);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	TestDestinationAndDistance();
	TestCellOccupied();
	TestCanBeSold();
	TestControllable();
	TestIdle();
	TestRadarFlash();
	TestHijacked();
	TestDelete();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
