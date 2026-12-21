// VERIFIES 0x4415F0 (BuildingClass::Destory, slot 315)
// VERIFIES 0x442D90 (BuildingClass::EjectSurvivors (?))
// VERIFIES 0x451330 (BuildingClass::GetCrewCount, slot 180)
// VERIFIES 0x49F550 (MapClass::AdjacentCoordsAtHeight (?))
// VERIFIES 0x45AD80 (VectorClass<T>::VectorClass(int, T *))
// A destroyed building (wave 13a) on the wave 10a world. Expected values by
// hand from the disassembly; the random draws, and the positions that come
// from them, from a model: the same calls (the converted generator and
// MapClass::GetRandomCoordsNear, verified elsewhere) made in the expected
// order on the scenario's generator, which is then put back before the
// body runs. The fakes record slot 315, so the body is called by its
// qualified name; the building's own answers that are not the subject
// (foundation list, drawing position, remap palette, crew type and count,
// slot 291, UpdateCloak) are the test's. InfantryClass is still abstract
// here (GameNew answers null, the out-of-memory answer), so no survivor
// soldier is made: that branch is pinned only up to the allocation. The
// smoke system is made (ParticleSystemClass is concrete since wave 27c2)
// and deleted again.
#include "alpha3_side.h"
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "object/pointerexpirednotification.h"
#include "overlaytype/overlaytypeclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "types/tiberiumclass.h"
#include "types/warheadtypeclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W10a;

namespace {

World * world = nullptr;

Randomizer & Random()
{
	return ScenarioClass::Instance->Random;
}

// Whether two generators give the same next numbers.
bool SameRandom(Randomizer a, Randomizer b)
{
	for (int i = 0; i < 4; ++i) {
		if (a.Random() != b.Random()) {
			return false;
		}
	}
	return true;
}

bool Alive(AbstractClass const * object)
{
	DynamicVectorClass<AbstractClass *> const & listeners = PointerExpiredNotification::NotifyInvalidObject.Array;
	for (int i = 0; i < listeners.Count; ++i) {
		if (listeners.Items[i] == object) {
			return true;
		}
	}
	return false;
}

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

// Puts the animation list back as it was.
struct Lists
{
	int Anims = AnimClass::Array.Count;
	~Lists()
	{
		while (AnimClass::Array.Count > Anims) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			if (Alive(anim)) {
				// Off the map and out of the display's layers first (a
				// running game's Limbo undoes Unlimbo).
				bool const active = Game::IsActive;
				Game::IsActive = true;
				anim->Limbo();
				Game::IsActive = active;
			}
			--AnimClass::Array.Count;
			if (Alive(anim)) {
				delete anim;
			}
		}
	}
	int Made() const { return AnimClass::Array.Count - Anims; }
	AnimClass * Anim(int index) const { return AnimClass::Array.Items[Anims + index]; }
};

// Three houses lent to HouseClass's array; the first owns the building,
// the second is the player's. A campaign game.
struct Houses
{
	Houses()
	{
		for (int i = 0; i < 3; ++i) {
			House[i].Type = &Country[i];
			House[i].ArrayIndex = i;
			Items[i] = &House[i];
		}
		SavedItems = HouseClass::ArrayItems;
		SavedCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = Items;
		HouseClass::ArrayCount = 3;
		HouseClass::CurrentPlayer = &House[1];
		SessionClass::Instance.GameMode = 0;
	}
	~Houses()
	{
		HouseClass::CurrentPlayer = nullptr;
		HouseClass::ArrayItems = SavedItems;
		HouseClass::ArrayCount = SavedCount;
	}
	HouseTypeClass Country[3];
	HouseClass House[3];
	HouseClass * Items[3];
	HouseClass ** SavedItems;
	int SavedCount;
};

// Animation types lent to AnimTypeClass's array: BOOM1, BOOM2 and FIRE3.
AnimTypeClass * typeItems[3];

struct AnimTypes
{
	AnimTypes() : OldItems(AnimTypeClass::ArrayItems), OldCount(AnimTypeClass::ArrayCount)
	{
		static char const * const names[3] = {"BOOM1", "BOOM2", "FIRE3"};
		for (int i = 0; i < 3; ++i) {
			std::strcpy(Type[i].ID, names[i]);
			Type[i].End = 10;
			Type[i].LoopEnd = 8;
			Type[i].LoopCount = 1;
			Type[i].Rate = 3;
			typeItems[i] = &Type[i];
		}
		AnimTypeClass::ArrayItems = typeItems;
		AnimTypeClass::ArrayCount = 3;
	}
	~AnimTypes()
	{
		AnimTypeClass::ArrayItems = OldItems;
		AnimTypeClass::ArrayCount = OldCount;
	}
	AnimTypeClass Type[3];
	AnimTypeClass ** OldItems;
	int OldCount;
};

// A building whose answers beside the subject are the test's.
class Wreck : public FakeBuilding
{
public:
	CellStruct * GetFoundationData(bool includeBib) const override
	{
		FoundationAsked.push_back(includeBib);
		return Cells;
	}
	CoordStruct * GetRenderCoords(CoordStruct * result) const override
	{
		++RenderAsked;
		*result = Drawn;
		return result;
	}
	void vt_entry_48C(bool outerRingsOnly, bool unused, bool forHouse, HouseClass * house) override
	{
		++SightsTaken;
		LastSight[0] = outerRingsOnly;
		LastSight[1] = unused;
		LastSight[2] = forHouse;
		LastSightHouse = house;
	}
	LightConvertClass * GetRemapColour() const override { return Remap; }
	InfantryTypeClass * GetCrew() const override
	{
		++CrewAsked;
		return CrewType;
	}
	int GetCrewCount() const override { return Crew; }

	CellStruct * Cells = nullptr;
	mutable std::vector<bool> FoundationAsked;
	CoordStruct Drawn{0, 0, 0};
	mutable int RenderAsked = 0;
	int SightsTaken = 0;
	bool LastSight[3] = {};
	HouseClass * LastSightHouse = nullptr;
	LightConvertClass * Remap = nullptr;
	InfantryTypeClass * CrewType = nullptr;
	mutable int CrewAsked = 0;
	int Crew = 0;
};

// A passenger recording what it is told.
template<class Fake>
class Rider : public Fake
{
public:
	bool Unlimbo(CoordStruct const & coords, DirType facing) override
	{
		InitWhenPut = Unsorted::ScenarioInit;
		return Fake::Unlimbo(coords, facing);
	}
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		LastScatter = coords;
		LastScatterFlags[0] = ignoreMission;
		LastScatterFlags[1] = ignoreDestination;
	}
	void RegisterDestruction(TechnoClass * destroyer) override
	{
		++Destructions;
		LastDestroyer = destroyer;
	}
	void QueueMission(Mission mission, bool start) override
	{
		++Queued;
		LastQueued = mission;
		LastQueuedStart = start;
	}
	int InitWhenPut = -1;
	int Scatters = 0;
	CoordStruct LastScatter{-1, -1, -1};
	bool LastScatterFlags[2] = {};
	int Destructions = 0;
	TechnoClass * LastDestroyer = nullptr;
	int Queued = 0;
	Mission LastQueued = Mission::None;
	bool LastQueuedStart = true;
};

CellStruct OneCell[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
CellStruct TwoCells[3] = {{0, 0}, {1, 0}, {0x7FFF, 0x7FFF}};
CellStruct ThreeCells[4] = {{0, 0}, {1, 0}, {0, 1}, {0x7FFF, 0x7FFF}};

void Stand(Wreck & building, BuildingTypeClass & type, HouseClass & house)
{
	building.Type = &type;
	building.Owner = &house;
	building.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	building.Health = 100;
	building.IsAlive = true;
	building.InLimbo = false;
	building.Cells = OneCell;
	building.Drawn = building.Location;
	building.CurrentMission = Mission::Guard;
	building.Animation.Rate = 5;
	building.Animation.Timer.StartTime = 7;
	building.Animation.Timer.TimeLeft = 9;
	type.Shape = Foundation::_1x1;
}

void Leave(Wreck & building)
{
	building.DestroyNthAnim(BuildingAnimSlot::All);
	building.RadioLinks.Items = nullptr;
	building.RadioLinks.Capacity = 0;
	building.BunkerLinkedItem = nullptr;
	building.NaturalParticleSystem = nullptr;
	building.FiringParticleSystem = nullptr;
	Retire(building);
}

void Destroy(Wreck & building, TechnoClass * killer = nullptr, bool noSurvivor = false)
{
	building.BuildingClass::Destory(0, killer, noSurvivor, *building.Cells);
}

// The same in a running game (Game::IsActive): the animations take their
// place on the map (ObjectClass::Unlimbo), so their Location can be read.
void DestroyLive(Wreck & building)
{
	Game::IsActive = true;
	Destroy(building);
	Game::IsActive = false;
}

void Test_CrewCount()
{
	// The refund the type answers, and what it was asked.
	class Refunding : public BuildingTypeClass
	{
	public:
		int GetRefund(HouseClass * house, bool fullPrice) const override
		{
			++Asked;
			LastHouse = house;
			LastFull = fullPrice;
			return Refund;
		}
		int Refund = 0;
		mutable int Asked = 0;
		mutable HouseClass * LastHouse = nullptr;
		mutable bool LastFull = true;
	};
	static Refunding type;
	static HouseClass house;
	FakeBuilding building;
	building.Type = &type;
	building.Owner = &house;
	type.Crewed = true;
	RulesClass & rules = world->Rules;
	rules.AlliedSurvivorDivisor = 200;
	rules.SovietSurvivorDivisor = 100;
	rules.ThirdSurvivorDivisor = 300;

	house.SideIndex = 0;
	type.Refund = 1000;
	CheckIs("crew: 1000 / 200", building.BuildingClass::GetCrewCount(), 5);
	Check("crew: the refund asked for the owner, not the full price", type.Asked == 1 && type.LastHouse == &house
		&& !type.LastFull);
	type.Refund = 600;
	CheckIs("crew: 600 / 200", building.BuildingClass::GetCrewCount(), 3);
	building.HasBeenCaptured = true;
	CheckIs("crew: captured, 600 / 400", building.BuildingClass::GetCrewCount(), 1);
	building.HasBeenCaptured = false;
	type.Refund = 100;
	CheckIs("crew: at least one", building.BuildingClass::GetCrewCount(), 1);
	type.Refund = -50;
	CheckIs("crew: a negative refund still one", building.BuildingClass::GetCrewCount(), 1);
	type.Refund = 5000;
	CheckIs("crew: at most five", building.BuildingClass::GetCrewCount(), 5);
	house.SideIndex = 1;
	type.Refund = 250;
	CheckIs("crew: side 1, 250 / 100", building.BuildingClass::GetCrewCount(), 2);
	house.SideIndex = 2;
	type.Refund = 900;
	CheckIs("crew: side 2, 900 / 300", building.BuildingClass::GetCrewCount(), 3);
	house.SideIndex = 3;
	type.Asked = 0;
	CheckIs("crew: side 3, none", building.BuildingClass::GetCrewCount(), 0);
	Check("crew: side 3, no refund asked", type.Asked == 0);
	// LIBRARY Alpha3 FourthSurvivorDivisor (1.06): side 3's building gives
	// one survivor whatever its refund (the help: the key "is only known to
	// allow one survivor"), a divisor of 0 none, no key gamemd's none.
	Alpha3Side::Choose(nullptr, "100", nullptr, nullptr);
	CheckIs("alpha3: side 3, one survivor", building.BuildingClass::GetCrewCount(), 1);
	building.HasBeenCaptured = true;
	CheckIs("alpha3: side 3 captured, one survivor", building.BuildingClass::GetCrewCount(), 1);
	building.HasBeenCaptured = false;
	building.NoCrew = true;
	CheckIs("alpha3: side 3 NoCrew, none", building.BuildingClass::GetCrewCount(), 0);
	building.NoCrew = false;
	house.SideIndex = 2;
	CheckIs("alpha3: side 2 as before, 900 / 300", building.BuildingClass::GetCrewCount(), 3);
	house.SideIndex = 3;
	Alpha3Side::Choose(nullptr, "0", nullptr, nullptr);
	CheckIs("alpha3: side 3 divisor 0, none", building.BuildingClass::GetCrewCount(), 0);
	Alpha3Side::Choose(nullptr, nullptr, nullptr, nullptr);
	CheckIs("alpha3: side 3 without the key, none", building.BuildingClass::GetCrewCount(), 0);
	Library::Clear();
	type.Asked = 0; // side 2 asked
	house.SideIndex = 0;
	rules.AlliedSurvivorDivisor = 0;
	CheckIs("crew: a 0 divisor, none", building.BuildingClass::GetCrewCount(), 0);
	Check("crew: a 0 divisor, no refund asked", type.Asked == 0);
	rules.AlliedSurvivorDivisor = 200;
	building.NoCrew = true;
	CheckIs("crew: NoCrew, none", building.BuildingClass::GetCrewCount(), 0);
	building.NoCrew = false;
	type.Crewed = false;
	CheckIs("crew: not Crewed, none", building.BuildingClass::GetCrewCount(), 0);
	Retire(building);
}

void Test_Adjacent()
{
	world->Reset();
	world->At(5, 5).Level = 1;
	world->At(6, 5).Level = 3;
	CoordStruct const from{5 * 256 + 128, 5 * 256 + 128, 300};
	CoordStruct result{};
	CoordStruct const * const answer = MapClass::AdjacentCoordsAtHeight(result, from, 2);
	// 196 leptons over the floor at (5, 5) (104), so 312 + 196 east.
	Check("adjacent: east, as high over the ground", answer == &result
		&& Same(result, CoordStruct{6 * 256 + 128, 5 * 256 + 128, 508}));
	MapClass::AdjacentCoordsAtHeight(result, from, 0);
	Check("adjacent: north, level 0", Same(result, CoordStruct{5 * 256 + 128, 4 * 256 + 128, 196}));
	MapClass::AdjacentCoordsAtHeight(result, from, 5);
	Check("adjacent: south-west", Same(result, CoordStruct{4 * 256 + 128, 6 * 256 + 128, 196}));
	world->Reset();
}

void Test_Vector()
{
	VectorClass<ParticleSystemTypeClass *> list(0, nullptr);
	Check("vector: empty, nothing allocated", list.Capacity == 0 && list.Items == nullptr && !list.IsAllocated);
}

void Test_Plain()
{
	world->Reset();
	Lists lists;
	Houses houses;
	static BuildingTypeClass type;
	Wreck building;
	Stand(building, type, houses.House[0]);
	Unsorted::CurrentFrame = 100;

	Randomizer const before = Random();
	Destroy(building);
	Check("plain: health 0, crew kept", building.Health == 0 && !building.NoCrew);
	Check("plain: C4 in 8 frames", building.C4Timer.StartTime == 100 && building.C4Timer.TimeLeft == 8);
	Check("plain: the state animation runs on", building.Animation.Rate == 5 && building.Animation.Timer.StartTime == 7
		&& building.Animation.Timer.TimeLeft == 9);
	Check("plain: nothing drawn", SameRandom(before, Random()));
	Check("plain: no animation", lists.Made() == 0);
	CheckIs("plain: drawing position asked once per cell", building.RenderAsked, 1);
	Check("plain: the foundation without the bib", building.FoundationAsked.size() == 1 && !building.FoundationAsked[0]);
	Check("plain: no sight taken back, no cloak", building.SightsTaken == 0 && building.CloakUpdates == 0);

	// No survivors: NoCrew. The passengers die to the killer.
	Rider<FakeInfantry> rider;
	rider.Owner = &houses.House[0];
	building.Passengers.FirstPassenger = &rider;
	building.Passengers.NumPassengers = 1;
	FakeUnit killer;
	building.Cells = TwoCells;
	building.RenderAsked = 0;
	Destroy(building, &killer, true);
	Check("no survivor: NoCrew", building.NoCrew);
	Check("no survivor: the passenger dies to the killer", rider.Destructions == 1 && rider.LastDestroyer == &killer
		&& rider.UnInits == 1);
	Check("no survivor: out of the building", building.Passengers.FirstPassenger == nullptr
		&& building.Passengers.NumPassengers == 0);
	CheckIs("two cells: drawing position asked twice", building.RenderAsked, 2);
	Leave(building);
}

void Test_FiresAndRadar()
{
	world->Reset();
	Lists lists;
	Houses houses;
	static BuildingTypeClass type;
	static BuildingTypeClass plainType;
	Wreck building;
	Stand(building, type, houses.House[0]);
	FakeAnim fireA;
	FakeAnim fireB;
	building.DamageFireAnims[0] = &fireA;
	building.DamageFireAnims[5] = &fireB;

	// A spy had been in: the owner's radar sight is gathered again from
	// its live Radar buildings (this one has forgotten its houses).
	type.Radar = true;
	plainType.Radar = false;
	FakeBuilding radar;
	FakeBuilding limbo;
	FakeBuilding plain;
	radar.Type = &type;
	radar.InLimbo = false;
	radar.DisplayProductionTo = 0x2;
	limbo.Type = &type;
	limbo.InLimbo = true;
	limbo.DisplayProductionTo = 0x8;
	plain.Type = &plainType;
	plain.InLimbo = false;
	plain.DisplayProductionTo = 0x10;
	BuildingClass * owned[5] = {&radar, nullptr, &limbo, &plain, &building};
	LentArray<BuildingClass *> lent(houses.House[0].Buildings, owned, 5);
	houses.House[0].RadarVisibleTo = 0xFF;
	building.DisplayProductionTo = 0x5;
	MapClass::Instance.RedrawBitfield = 0;
	unsigned char const redraws = MapClass::Instance.Redraws;
	Destroy(building);
	Check("fires: put out and forgotten", fireA.UnInits == 1 && fireB.UnInits == 1
		&& building.DamageFireAnims[0] == nullptr && building.DamageFireAnims[5] == nullptr);
	Check("radar: the houses forgotten", building.DisplayProductionTo == 0);
	CheckIs("radar: the live radar buildings' houses", houses.House[0].RadarVisibleTo, 0x2);
	Check("radar: the sidebar redrawn (mode 2)", MapClass::Instance.RedrawBitfield == 2
		&& MapClass::Instance.Redraws == static_cast<unsigned char>(redraws + 1));

	// Nobody had been in: the owner's sight is left alone.
	houses.House[0].RadarVisibleTo = 0xFF;
	Destroy(building);
	CheckIs("radar: no spy, left alone", houses.House[0].RadarVisibleTo, 0xFF);
	// Not a radar: the houses go, the owner's sight stays.
	building.Type = &plainType;
	building.DisplayProductionTo = 0x5;
	Destroy(building);
	Check("not radar: forgotten, the owner's sight stays", building.DisplayProductionTo == 0
		&& houses.House[0].RadarVisibleTo == 0xFF);
	building.Type = &type;
	Retire(radar);
	Retire(limbo);
	Retire(plain);
	Leave(building);
}

void Test_CloakAndSight()
{
	world->Reset();
	Lists lists;
	Houses houses;
	static BuildingTypeClass type;
	Wreck building;
	Stand(building, type, houses.House[0]);
	type.CloakGenerator = true;
	type.CloakRadiusInCells = 7;
	building.CloakRadius = 0;
	building.HasCloakingData = 0;
	building.NeedsRedraw = false;
	type.RevealToAll = true;
	Destroy(building);
	Check("cloak: taken back", building.HasCloakingData == -1 && building.CloakRadius == 1 && building.NeedsRedraw
		&& building.CloakUpdates == 1);
	// Not the player's: the sight goes for the player.
	Check("reveal: the player's sight taken back", building.SightsTaken == 1 && !building.LastSight[0]
		&& !building.LastSight[1] && building.LastSight[2] && building.LastSightHouse == &houses.House[1]);
	// The player's own (a campaign game: a human house).
	houses.House[0].IsHumanPlayer = true;
	Destroy(building);
	CheckIs("reveal: the player's own building keeps it", building.SightsTaken, 1);
	type.CloakGenerator = false;
	type.RevealToAll = false;
	Leave(building);
}

void Test_Burn()
{
	world->Reset();
	Lists lists;
	Houses houses;
	static BuildingTypeClass type;
	Wreck building;
	Stand(building, type, houses.House[0]);

	// 3 x 3: the two unused draws, then the burn-or-crater roll (no smudge
	// types: nothing more).
	type.Shape = Foundation::_3x3;
	Randomizer const before = Random();
	Random().RandomRanged(0, 1);
	Random().RandomRanged(0, 1);
	Random().RandomRanged(0, 99);
	Randomizer const after = Random();
	Random() = before;
	Destroy(building);
	Check("3 x 3: three draws", SameRandom(after, Random()));

	type.Shape = Foundation::_2x2;
	Randomizer const before2 = Random();
	Random().RandomRanged(0, 99);
	Randomizer const after2 = Random();
	Random() = before2;
	Destroy(building);
	Check("2 x 2: the roll only", SameRandom(after2, Random()));

	type.Shape = Foundation::_2x1;
	Randomizer const before3 = Random();
	Destroy(building);
	Check("2 x 1: no burn", SameRandom(before3, Random()));
	Leave(building);
}

void Test_Explosions()
{
	world->Reset();
	Lists lists;
	Houses houses;
	AnimTypes types;
	static BuildingTypeClass type;
	Wreck building;
	Stand(building, type, houses.House[0]);
	building.Location.Z = 40;
	building.Cells = TwoCells;
	building.Drawn = CoordStruct{3 * 256 + 10, 4 * 256 + 20, 0};
	AnimTypeClass * booms[2] = {&types.Type[0], &types.Type[1]};
	LentArray<AnimTypeClass *> lent(type.Explosion, booms, 2);

	// The model: near each cell's middle, then the delay and the pick.
	Randomizer const before = Random();
	CoordStruct near[2];
	int delay[2];
	unsigned pick[2];
	for (int i = 0; i < 2; ++i) {
		MapClass::GetRandomCoordsNear(near[i], CoordStruct{(3 + i) * 256 + 128, 4 * 256 + 128, 0}, 0x40, false);
		delay[i] = Random().RandomRanged(0, 3);
		pick[i] = static_cast<unsigned>(Random().Random()) % 2u;
	}
	Randomizer const after = Random();
	Random() = before;

	DestroyLive(building);
	Check("explosions: the draws", SameRandom(after, Random()));
	CheckIs("explosions: one per cell", lists.Made(), 2);
	for (int i = 0; i < 2 && lists.Made() == 2; ++i) {
		AnimClass const * const anim = lists.Anim(i);
		Check("explosions: the picked type", anim->Type == booms[pick[i]]);
		Check("explosions: the delay", anim->LoopDelay == delay[i]);
		Check("explosions: near the cell, at the building's height", Same(anim->Location,
			CoordStruct{near[i].X, near[i].Y, near[i].Z + 40}));
	}
	Leave(building);
}

void Test_Explodes()
{
	world->Reset();
	Lists lists;
	Houses houses;
	AnimTypes types;
	static BuildingTypeClass type;
	Wreck building;
	Stand(building, type, houses.House[0]);
	type.Explodes = true;
	world->At(6, 5).Level = 1;
	// East an exploding overlay, south one that does not; north and west
	// bare.
	static OverlayTypeClass barrels;
	static OverlayTypeClass rocks;
	barrels.Explodes = true;
	rocks.Explodes = false;
	OverlayTypeClass * overlays[2] = {&barrels, &rocks};
	LentArray<OverlayTypeClass *> lent(OverlayTypeClass::Array, overlays, 2);
	world->At(6, 5).OverlayTypeIndex = 0;
	world->At(5, 6).OverlayTypeIndex = 1;
	Unsorted::CurrentFrame = 120;

	Randomizer const before = Random();
	int const delay = Random().RandomRanged(1, 3);
	Randomizer const after = Random();
	Random() = before;
	DestroyLive(building);
	Check("explodes: one draw", SameRandom(after, Random()));
	CheckIs("explodes: one fire", lists.Made(), 1);
	if (lists.Made() == 1) {
		AnimClass const * const fire = lists.Anim(0);
		Check("explodes: FIRE3", fire->Type == &types.Type[2]);
		CheckIs("explodes: 3 more frames of delay", fire->LoopDelay, delay + 3);
		// One cell east, as high over the floor (104) as the building is
		// over its own (0).
		Check("explodes: on the cell beside", Same(fire->Location, CoordStruct{6 * 256 + 128, 5 * 256 + 128, 104}));
	}
	Check("explodes: C4 at once", building.C4Timer.StartTime == 120 && building.C4Timer.TimeLeft == 0);
	Check("explodes: the state animation stops", building.Animation.Rate == 0
		&& building.Animation.Timer.StartTime == 120 && building.Animation.Timer.TimeLeft == 0);
	type.Explodes = false;
	world->Reset();
	Leave(building);
}

void Test_Selling()
{
	world->Reset();
	Lists lists;
	Houses houses;
	static BuildingTypeClass type;
	Wreck building;
	Stand(building, type, houses.House[0]);
	building.CurrentMission = Mission::Selling;
	Unsorted::CurrentFrame = 130;
	Destroy(building);
	Check("selling: C4 at once, the animation stops", building.C4Timer.StartTime == 130
		&& building.C4Timer.TimeLeft == 0 && building.Animation.Rate == 0 && building.Animation.Timer.TimeLeft == 0);
	Leave(building);
}

void Test_DestroyAnim()
{
	world->Reset();
	Lists lists;
	Houses houses;
	AnimTypes types;
	static BuildingTypeClass type;
	Wreck building;
	Stand(building, type, houses.House[0]);
	building.Drawn = CoordStruct{4 * 256 + 50, 6 * 256 + 60, 0};
	AnimTypeClass * wrecks[2] = {&types.Type[1], nullptr};
	LentArray<AnimTypeClass *> lent(type.DestroyAnim, wrecks, 2);
	static DynamicVectorClass<ColorScheme *> palette;
	static unsigned char remap;
	building.Remap = reinterpret_cast<LightConvertClass *>(&remap);
	type.Palette = &palette;
	std::strcpy(type.PaletteFile, "UNITTEM.PAL");

	// A seed whose first pick is the type, then one whose pick is the
	// empty entry.
	unsigned seed = 1;
	for (;; ++seed) {
		Randomizer probe(seed);
		if (static_cast<unsigned>(probe.Random()) % 2u == 0) {
			break;
		}
	}
	Random() = Randomizer(seed);
	building.RenderAsked = 0;
	DestroyLive(building);
	CheckIs("destroy anim: made", lists.Made(), 1);
	if (lists.Made() == 1) {
		AnimClass const * const anim = lists.Anim(0);
		Check("destroy anim: the type, no delay", anim->Type == &types.Type[1] && anim->LoopDelay == 0);
		Check("destroy anim: where the building is drawn", Same(anim->Location, building.Drawn));
		Check("destroy anim: in the owner's colours", anim->LightConvert == building.Remap
			&& std::strcmp(anim->PaletteName, "UNITTEM.PAL") == 0);
	}
	CheckIs("destroy anim: the drawing position asked again", building.RenderAsked, 2);

	for (seed = 1;; ++seed) {
		Randomizer probe(seed);
		if (static_cast<unsigned>(probe.Random()) % 2u == 1) {
			break;
		}
	}
	Random() = Randomizer(seed);
	DestroyLive(building);
	CheckIs("destroy anim: the empty entry makes none", lists.Made(), 1);

	// Without a Palette the animation keeps its own.
	type.Palette = nullptr;
	for (seed = 1;; ++seed) {
		Randomizer probe(seed);
		if (static_cast<unsigned>(probe.Random()) % 2u == 0) {
			break;
		}
	}
	Random() = Randomizer(seed);
	DestroyLive(building);
	CheckIs("destroy anim: another", lists.Made(), 2);
	if (lists.Made() == 2) {
		Check("destroy anim: no palette", lists.Anim(1)->LightConvert == nullptr && lists.Anim(1)->PaletteName[0] == '\0');
	}
	type.PaletteFile[0] = '\0';
	Leave(building);
}

void Test_Smoke()
{
	world->Reset();
	Lists lists;
	Houses houses;
	static BuildingTypeClass type;
	Wreck building;
	Stand(building, type, houses.House[0]);
	// The type's INI reader is still pure.
	struct SystemType : ParticleSystemTypeClass
	{
		bool LoadFromINI(INIClass *) override { return false; }
	};
	static SystemType smoke;
	static SystemType gas;
	smoke.BehavesLike = 0;
	gas.BehavesLike = 1;
	ParticleSystemTypeClass * systems[2] = {&gas, &smoke};
	LentArray<ParticleSystemTypeClass *> lent(type.DestroyParticleSystems, systems, 2);
	// One smoke type among the two (BehavesLike 0): the pick among it is
	// drawn (RandomRanged(0, 0)) and a system of it made for the building
	// (0x62DC50: no target but the building's, no house, aimed at the zero
	// coordinates), kept as the firing system. The game is not running, so
	// the system stays in limbo.
	int const listed = ParticleSystemClass::Array.Count;
	Randomizer expected = Random();
	(void)expected.RandomRanged(0, 0);
	Destroy(building);
	ParticleSystemClass * const made = building.FiringParticleSystem;
	Check("smoke: the pick drawn", SameRandom(expected, Random()));
	Check("smoke: a system of the smoke type, the building's", made != nullptr && made->Type == &smoke
		&& made->Owner == &building && made->Target == building.Target && made->OwnerHouse == nullptr
		&& made->TargetCoords == CoordStruct{0, 0, 0});
	Check("smoke: listed", ParticleSystemClass::Array.Count == listed + 1
		&& ParticleSystemClass::Array.Items[listed] == made);
	building.FiringParticleSystem = nullptr;
	delete made;
	CheckIs("smoke: deleted, Array as it was", ParticleSystemClass::Array.Count, listed);
	Leave(building);
}

void Test_Ore()
{
	world->Reset();
	Lists lists;
	Houses houses;
	static BuildingTypeClass type;
	Wreck building;
	Stand(building, type, houses.House[0]);
	// One ore type that no cell takes (NumFrames 1: IncreaseTiberium
	// refuses an amount of 1).
	static TiberiumClass ore;
	ore.NumFrames = 1;
	TiberiumClass * ores[1] = {&ore};
	TiberiumClass ** const savedOres = TiberiumClass::Array.Items;
	TiberiumClass::Array.Items = ores;
	building.Tiberium.AddAmount(2.5f, 0);
	houses.House[0].OwnedTiberium.AddAmount(4.0f, 0);

	Randomizer const before = Random();
	for (int i = 0; i < 2; ++i) {
		int const distance = Random().RandomRanged(0x100, 0x300);
		CoordStruct spill;
		MapClass::GetRandomCoordsNear(spill, building.Location, distance, true);
	}
	Randomizer const after = Random();
	Random() = before;
	Destroy(building);
	Check("ore: two units spilled", SameRandom(after, Random()));
	Check("ore: half a unit left", building.Tiberium.GetAmount(0) == 0.5f);
	Check("ore: the owner's storage loses them too", houses.House[0].OwnedTiberium.GetAmount(0) == 2.0f);
	TiberiumClass::Array.Items = savedOres;
	Leave(building);
}

void Test_Passengers()
{
	world->Reset();
	world->At(5, 5).Level = 2;
	Lists lists;
	Houses houses;
	static BuildingTypeClass type;
	Wreck building;
	Stand(building, type, houses.House[0]);
	type.InfantryAbsorb = true;
	building.Cells = TwoCells;
	building.OnBridge = true;
	building.PrimaryFacing.SetCurrent(DirStruct{0x4000, 0});
	FakeInfantry planter;
	building.C4AppliedBy = &planter;

	// The first comes out, the second cannot be put down and dies to the
	// C4 planter.
	Rider<FakeInfantry> first;
	Rider<FakeUnit> second;
	first.Owner = &houses.House[0];
	second.Owner = &houses.House[0];
	first.Absorbed = true;
	second.UnlimboResult = false;
	first.NextObject = &second;
	building.Passengers.FirstPassenger = &first;
	building.Passengers.NumPassengers = 2;
	houses.House[0].OwnedInfantry = 3;

	// The soldier's spot on its cell is worked out (one draw for the
	// cell's middle) and not used; the vehicle's is the cell's centre.
	Randomizer const before = Random();
	CoordStruct unused;
	world->At(5, 5).FindInfantrySubposition(&unused, CoordStruct{5 * 256 + 0x80, 5 * 256 + 0xA4, 0}, false, false, false);
	Randomizer const after = Random();
	Random() = before;
	Destroy(building);
	CoordStruct const out{5 * 256 + 128, 5 * 256 + 128, 208};
	Check("passenger: out at the building, the cell's height", first.Unlimbos == 1
		&& Same(first.LastUnlimboCoords, out));
	CheckIs("passenger: the building's facing", static_cast<int>(first.LastUnlimboFacing), 64);
	CheckIs("passenger: put down during set-up", first.InitWhenPut, 1);
	Check("passenger: on the bridge as the building", first.OnBridge);
	Check("passenger: counted once", first.CountedAsOwnedSpecial && houses.House[0].OwnedInfantry == 4);
	Check("passenger: no longer absorbed", !first.Absorbed);
	Check("passenger: scatters", first.Scatters == 1 && Same(first.LastScatter, CoordStruct{0, 0, 0})
		&& first.LastScatterFlags[0] && !first.LastScatterFlags[1]);
	Check("passenger: a computer's hunts", first.Queued == 1 && first.LastQueued == Mission::Hunt && !first.LastQueuedStart);
	Check("passenger: alive", first.Destructions == 0 && first.UnInits == 0);
	Check("passenger: the second dies to the planter", second.Unlimbos == 1 && second.Destructions == 1
		&& second.LastDestroyer == &planter && second.UnInits == 1 && second.Scatters == 0);
	Check("passenger: the second not counted", !second.CountedAsOwnedSpecial);
	CheckIs("passenger: set-up over", Unsorted::ScenarioInit, 0);
	Check("passenger: all out", building.Passengers.FirstPassenger == nullptr && building.Passengers.NumPassengers == 0);
	Check("passenger: the soldier's spot only, no survivors", SameRandom(after, Random()) && building.CrewAsked == 0);

	// A human owner's passenger is left to its own mission; counted ones
	// are not counted again.
	houses.House[0].IsHumanPlayer = true;
	first.Queued = 0;
	first.NextObject = nullptr;
	building.Passengers.FirstPassenger = &first;
	building.Passengers.NumPassengers = 1;
	Destroy(building);
	Check("human: no mission queued", first.Unlimbos == 2 && first.Queued == 0);
	CheckIs("human: counted once only", houses.House[0].OwnedInfantry, 4);

	// NoCrew: none comes out; the killer of the passengers is the planter
	// (or nobody without one).
	building.NoCrew = true;
	building.C4AppliedBy = nullptr;
	first.Destructions = 0;
	first.UnInits = 0;
	building.Passengers.FirstPassenger = &first;
	building.Passengers.NumPassengers = 1;
	Destroy(building);
	Check("NoCrew: dies unhelped", first.Unlimbos == 2 && first.Destructions == 1 && first.LastDestroyer == nullptr
		&& first.UnInits == 1);

	// More passengers than cells: the executable steps on past the list's
	// end marker (not run in the default build); FIX
	// BuildingEjectFoundationBound uses the end of the list again.
	building.NoCrew = false;
	building.Cells = OneCell;
	Rider<FakeInfantry> third;
	if constexpr (Fixes::Enabled) {
		third.Owner = &houses.House[0];
		first.NextObject = &third;
		building.Passengers.FirstPassenger = &first;
		building.Passengers.NumPassengers = 2;
		Destroy(building);
		Check("past the list: both out (fixed)", first.Unlimbos == 3 && third.Unlimbos == 1);
	}
	type.InfantryAbsorb = false;
	world->Reset();
	Leave(building);
}

void Test_Survivors()
{
	world->Reset();
	Lists lists;
	Houses houses;
	static BuildingTypeClass type;
	static InfantryTypeClass crew;
	Wreck building;
	Stand(building, type, houses.House[0]);
	building.Cells = ThreeCells;
	// No crew type: InfantryClass is concrete since wave 20b, and a real
	// soldier's Init would track it in this test's house, whose counters
	// are not allocated. The crew is still asked for (GetCrew), as before.
	// With no soldier made the executable reads its type for a debug
	// print (a fault): a draw that asks for the crew runs only with FIX
	// BuildingSurvivorNoSoldier.
	(void)crew;
	building.CrewType = nullptr;
	auto const faults = [](int asked) { return !Fixes::Enabled && asked > 0; };
	int run = 0;

	// The model: for each cell the survivor roll (weight 2: no planter,
	// not captured), the crew asked for on a 1, then for a cell clear to
	// move into the burn-or-crater roll and the spot near its middle (no
	// smudge types: nothing more).
	auto model = [](int weight, int & asked) {
		static int const cells[3][2] = {{5, 5}, {6, 5}, {5, 6}};
		for (auto const & cell : cells) {
			if (Random().RandomRanged(0, weight) == 1) {
				++asked;
			}
			if (world->At(cell[0], cell[1]).IsClearToMove(1, true, true, -1, static_cast<MovementZone>(0), -1, true)) {
				Random().RandomRanged(0, 99);
				CoordStruct near;
				MapClass::GetRandomCoordsNear(near, CoordStruct{cell[0] * 256 + 128, cell[1] * 256 + 128, 0}, 0x80, false);
			}
		}
	};

	building.Crew = 2;
	for (unsigned seed : {11u, 12u, 13u, 14u}) {
		Random() = Randomizer(seed);
		int asked = 0;
		model(2, asked);
		if (faults(asked)) {
			continue;
		}
		++run;
		Randomizer const after = Random();
		Random() = Randomizer(seed);
		building.CrewAsked = 0;
		building.EjectSurvivors(nullptr);
		Check("survivors: the draws", SameRandom(after, Random()));
		CheckIs("survivors: the crew asked on each 1", building.CrewAsked, asked);
	}
	Check("survivors: a seed run", run > 0);

	// A planter: weight 1; captured: 6 more.
	FakeInfantry planter;
	building.C4AppliedBy = &planter;
	Random() = Randomizer(21u);
	int asked = 0;
	model(1, asked);
	Randomizer after = Random();
	if (!faults(asked)) {
		Random() = Randomizer(21u);
		building.EjectSurvivors(&planter);
		Check("survivors: a planter, weight 1", SameRandom(after, Random()));
	}
	building.HasBeenCaptured = true;
	Random() = Randomizer(22u);
	asked = 0;
	model(7, asked);
	after = Random();
	if (!faults(asked)) {
		Random() = Randomizer(22u);
		building.EjectSurvivors(&planter);
		Check("survivors: captured, weight 7", SameRandom(after, Random()));
	}
	building.HasBeenCaptured = false;
	building.C4AppliedBy = nullptr;

	// The owner's game is over: no survivor roll, the marks stay.
	houses.House[0].IsGameOver = true;
	Random() = Randomizer(23u);
	{
		static int const cells[3][2] = {{5, 5}, {6, 5}, {5, 6}};
		for (auto const & cell : cells) {
			if (world->At(cell[0], cell[1]).IsClearToMove(1, true, true, -1, static_cast<MovementZone>(0), -1, true)) {
				Random().RandomRanged(0, 99);
				CoordStruct near;
				MapClass::GetRandomCoordsNear(near, CoordStruct{cell[0] * 256 + 128, cell[1] * 256 + 128, 0}, 0x80, false);
			}
		}
	}
	after = Random();
	Random() = Randomizer(23u);
	building.CrewAsked = 0;
	building.EjectSurvivors(nullptr);
	Check("game over: marks only", SameRandom(after, Random()) && building.CrewAsked == 0);
	houses.House[0].IsGameOver = false;

	// No survivors at all: nothing, not even the marks.
	building.Crew = 0;
	Random() = Randomizer(24u);
	Randomizer const quiet = Random();
	building.EjectSurvivors(nullptr);
	Check("no crew: nothing drawn", SameRandom(quiet, Random()));

	// Library Delta 6 (Phobos 0.5) PreventCrewEscape=: a building held by
	// Begin_Dying has no survivors; nothing drawn, no crew asked.
	{
		WarheadTypeClass & hush = *new WarheadTypeClass("W13ANOCREW"); // kept
		CCINIClass ini;
		ini.WriteString("W13ANOCREW", "PreventCrewEscape", "yes");
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		Library::Read_Warhead_Type(&hush, &ini);
		building.Crew = 2;
		Random() = Randomizer(26u);
		Randomizer const held = Random();
		building.CrewAsked = 0;
		Library::Delta6::Begin_Dying(&building, &hush, nullptr);
		building.EjectSurvivors(nullptr);
		Library::Delta6::End_Dying(&building);
		Check("delta6 PreventCrewEscape: nothing drawn, no crew asked", SameRandom(held, Random())
			&& building.CrewAsked == 0);
		Library::Clear();
		building.Crew = 0;
	}

	// Destory hands the planter on: weight 1 again.
	building.Crew = 2;
	building.C4AppliedBy = &planter;
	Random() = Randomizer(25u);
	asked = 0;
	model(1, asked);
	after = Random();
	if (!faults(asked)) {
		Random() = Randomizer(25u);
		Destroy(building);
		Check("destory: the planter's weight", SameRandom(after, Random()));
	}
	building.C4AppliedBy = nullptr;
	Leave(building);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	Test_CrewCount();
	Test_Adjacent();
	Test_Vector();
	Test_Plain();
	Test_FiresAndRadar();
	Test_CloakAndSight();
	Test_Burn();
	Test_Explosions();
	Test_Explodes();
	Test_Selling();
	Test_DestroyAnim();
	Test_Smoke();
	Test_Ore();
	Test_Passengers();
	Test_Survivors();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
