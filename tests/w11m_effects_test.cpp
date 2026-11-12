// The lightning storm's start and strikes, the millisecond clock and the
// light sources' relighting (wave 11b, middle range).
// VERIFIES 0x539EB0 (LightningStorm::Start)
// VERIFIES 0x53A140 (LightningStorm::Strike)
// VERIFIES 0x5CAF70 (MillisecondTimerClass::PerformanceFrequency (?))
// VERIFIES 0x5B1D90 (MillisecondTimerClass::MillisecondTimerClass)
// VERIFIES 0x5B1E40 (MillisecondTimerClass::Milliseconds (?))
// VERIFIES 0x554A60 (LightSourceClass::Activate)
// VERIFIES 0x554A80 (LightSourceClass::Deactivate)
// VERIFIES 0x554AA0 (LightSourceClass::ChangeLevels)
// VERIFIES 0x554AF0 (LightSourceClass::UpdateCells (?))
// VERIFIES 0x554D50 (LightSourceClass::UpdateLightConverts)
// VERIFIES 0x555150 (LightSourceClass::~LightSourceClass)
//
// Expected values by hand from the pseudocode and the disassembly. The
// lighting of the scenario (ScenarioClass::UpdateLighting 0x53C280,
// separately verified) ends in the cells' lighting (0x4AE4C0, a walk over
// the map's cells): a probe cell of the walk counts the relightings
// (tests/w12u_relit.h). What a relit cell holds is worked out by CellClass's own
// (separately verified) lighting: the tests check which cells were relit
// and that the deferred way gives what the immediate one gives. The random
// numbers are drawn from a copy of the scenario's generator; the legal
// cells are asked of MapClass::CoordinatesLegal (separately verified).
#include "w11y_common.h"
#include "w12u_relit.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "housetype/housetypeclass.h"
#include "lighting/lightsourceclass.h"
#include "object/pointerexpirednotification.h"
#include "platform/cpu.h"
#include "platform/time.h"
#include "radar/radareventclass.h"
#include "runtime/millisecondtimerclass.h"
#include "super/lightningstorm.h"
#include "trigger/destroyedobjects.h"

#include <vector>

using namespace W11y;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// --- 0x539EB0 ---------------------------------------------------------------

struct StormHouses
{
	StormHouses()
	{
		for (int i = 0; i < 4; ++i) {
			Houses[i].Type = &Country;
			Houses[i].ArrayIndex = i;
			Items[i] = &Houses[i];
		}
		SavedItems = HouseClass::ArrayItems;
		SavedCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = Items;
		HouseClass::ArrayCount = 4;
		HouseClass::CurrentPlayer = &Houses[0];
	}
	~StormHouses()
	{
		HouseClass::CurrentPlayer = nullptr;
		HouseClass::ArrayItems = SavedItems;
		HouseClass::ArrayCount = SavedCount;
	}
	HouseTypeClass Country;
	HouseClass Houses[4];
	HouseClass * Items[4];
	HouseClass ** SavedItems;
	int SavedCount;
};

void ResetStorm()
{
	LightningStorm::Active = false;
	LightningStorm::Deferment = 0;
	LightningStorm::Duration = -1;
	LightningStorm::StartTime = -1;
	LightningStorm::Owner = nullptr;
}

void TestStart()
{
	world.Reset();
	StormHouses houses;
	HouseClass & player = houses.Houses[0];
	HouseClass & owner = houses.Houses[1];
	HouseClass & friendOfOwner = houses.Houses[2];
	HouseClass & beaten = houses.Houses[3];
	// The owner is allied with the player and with house 2; house 3 is
	// defeated: no live house is outside the owner's alliance.
	owner.Allies = (1u << 0) | (1u << 2);
	beaten.Defeated = true;
	CellsRelit relit(world.At(5, 5)); // the cells' lighting, 0x4AE4C0
	int const events = RadarEventClass::Array.Count;

	ResetStorm();
	LightningStorm::Start(300, 0, CellStruct{6, 7}, &owner);
	Check("start: under way from this frame for the duration", LightningStorm::Active && LightningStorm::Duration == 300
		&& LightningStorm::StartTime == 100);
	Check("start: the place and the owner", LightningStorm::Coords.X == 6 && LightningStorm::Coords.Y == 7
		&& LightningStorm::Owner == &owner);
	Check("start: a radar event of kind 13 at the cell", RadarEventClass::Array.Count == events + 1
		&& RadarEventClass::Array.Items[events]->Type == 13 && RadarEventClass::Array.Items[events]->MapCoords.X == 6
		&& RadarEventClass::Array.Items[events]->MapCoords.Y == 7);
	Check("start: the owner's allies and the defeated get no radar outage",
		player.RadarBlackoutTimer.TimeLeft == 0 && owner.RadarBlackoutTimer.TimeLeft == 0
			&& friendOfOwner.RadarBlackoutTimer.TimeLeft == 0 && beaten.RadarBlackoutTimer.TimeLeft == 0
			&& !owner.RecheckRadar && !friendOfOwner.RecheckRadar);
	Check("start: the player rechecks the radar", player.RecheckRadar);
	CheckIs("start: the scenario's lighting is updated once", relit.Count(), 1);

	// Quirk kept: a second call during the storm moves its place and owner
	// and does nothing else.
	LightningStorm::Start(50, 0, CellStruct{8, 8}, &beaten);
	Check("start during a storm: place and owner taken, nothing else", LightningStorm::Coords.X == 8
		&& LightningStorm::Coords.Y == 8 && LightningStorm::Owner == &beaten && LightningStorm::Duration == 300
		&& relit.Count() == 1 && RadarEventClass::Array.Count == events + 1);

	// With no owner every house that is not defeated loses its radar
	// (while no super weapon launch is muted).
	ResetStorm();
	player.RecheckRadar = false;
	Unsorted::CurrentFrame = 120;
	LightningStorm::Start(200, 0, CellStruct{5, 5}, nullptr);
	Check("start without an owner: every live house's radar goes", player.RadarBlackoutTimer.TimeLeft == 200
		&& player.RadarBlackoutTimer.StartTime == 120 && owner.RadarBlackoutTimer.TimeLeft == 200
		&& friendOfOwner.RadarBlackoutTimer.TimeLeft == 200 && friendOfOwner.RecheckRadar
		&& beaten.RadarBlackoutTimer.TimeLeft == 0 && player.RecheckRadar);
	ResetStorm();
	friendOfOwner.RadarBlackoutTimer.TimeLeft = 0;
	HouseClass::MuteSWLaunches = 1;
	LightningStorm::Start(250, 0, CellStruct{5, 5}, nullptr);
	Check("start, launches muted: no outage", friendOfOwner.RadarBlackoutTimer.TimeLeft == 0 && LightningStorm::Active);
	HouseClass::MuteSWLaunches = 0;
	Unsorted::CurrentFrame = 100;

	// Deferred: only booked, the sooner start winning; the duration is
	// always the latest.
	ResetStorm();
	relit.Reset();
	LightningStorm::Start(70, 30, CellStruct{5, 5}, nullptr);
	Check("deferred: booked", !LightningStorm::Active && LightningStorm::Deferment == 30 && LightningStorm::Duration == 70
		&& relit.Count() == 0);
	LightningStorm::Start(80, 40, CellStruct{5, 5}, nullptr);
	Check("deferred: a later start does not move it", LightningStorm::Deferment == 30 && LightningStorm::Duration == 80);
	LightningStorm::Start(90, 20, CellStruct{5, 5}, nullptr);
	Check("deferred: a sooner start does", LightningStorm::Deferment == 20 && LightningStorm::Duration == 90);

	// The zero cell: rows then columns are drawn until a legal cell comes
	// up (a model of the loop on a copy of the generator).
	ResetStorm();
	MapClass::Instance.MapCoordBounds = LTRBStruct{0, 0, 15, 15};
	Randomizer copy = world.Scenario.Random;
	CellStruct expected{0, 0};
	int draws = 0;
	while (!MapClass::Instance.CoordinatesLegal(expected)) {
		short const y = static_cast<short>(copy.RandomRanged(0, 15));
		short const x = static_cast<short>(copy.RandomRanged(0, 15));
		expected = CellStruct{x, y};
		++draws;
	}
	LightningStorm::Start(10, 5, CellStruct{0, 0}, nullptr);
	Check("zero cell: a random legal cell", draws > 0 && LightningStorm::Coords.X == expected.X
		&& LightningStorm::Coords.Y == expected.Y && MapClass::Instance.CoordinatesLegal(LightningStorm::Coords));
	ResetStorm();
}

// --- 0x53A140 ---------------------------------------------------------------

// Whether `object` is still alive: ObjectClass's destructor takes it off
// the object listeners.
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

void TestStrike()
{
	world.Reset();
	static Shape bolt(30, 40, 1);
	static AnimTypeClass boltType;
	static AnimTypeClass clouds[2];
	boltType.Image = bolt.Get();
	for (AnimTypeClass & cloud : clouds) {
		cloud.End = 10;
		cloud.LoopEnd = 8;
		cloud.Rate = 3;
	}
	AnimTypeClass * boltItems[1] = {&boltType};
	AnimTypeClass * cloudItems[2] = {&clouds[0], &clouds[1]};
	LentArray<AnimTypeClass *> lentBolts(world.Rules.WeatherConBolts, boltItems, 1);
	LentArray<AnimTypeClass *> lentClouds(world.Rules.WeatherConClouds, cloudItems, 2);
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	int const manifesting = LightningStorm::CloudsManifesting.Count;
	int const present = LightningStorm::CloudsPresent.Count;

	// Half the bolt's 40 pixels, as leptons; a bridge head adds the
	// bridge's height, every level its height.
	int const rise = TacticalClass::HeightFromPixels(20);
	struct Case
	{
		int X, Y;
		bool Bridge;
		int Level;
	};
	Case const cases[] = {{6, 7, false, 0}, {8, 5, true, 2}};
	for (Case const & each : cases) {
		CellClass & cell = world.At(each.X, each.Y);
		cell.Flags = each.Bridge ? static_cast<unsigned>(CellFlag::BridgeHead) : 0u;
		cell.Level = static_cast<char>(each.Level);
		Randomizer copy = world.Scenario.Random;
		AnimTypeClass * const pick = cloudItems[static_cast<unsigned>(copy.Random()) % 2u];
		int const before = AnimClass::Array.Count;
		// The cloud takes its place on the map only in a running game
		// (ObjectClass::Unlimbo, 0x5F4EC0); its Location is what is checked.
		Game::IsActive = true;
		LightningStorm::Strike(CellStruct{static_cast<short>(each.X), static_cast<short>(each.Y)});
		Game::IsActive = false;
		int const z = rise + (each.Bridge ? InitialValues::g_a9fa84 : 0) + each.Level * InitialValues::g_a9fa90;
		AnimClass * const cloud = AnimClass::Array.Count == before + 1 ? AnimClass::Array.Items[before] : nullptr;
		Check("strike: one cloud of the drawn type", cloud != nullptr && cloud->Type == pick);
		Check("strike: above the cell's middle", cloud != nullptr && cloud->Location.X == each.X * 256 + 128
			&& cloud->Location.Y == each.Y * 256 + 128 && cloud->Location.Z == z);
		Check("strike: listed as manifesting and present", cloud != nullptr
			&& LightningStorm::CloudsManifesting.Count > 0
			&& LightningStorm::CloudsManifesting.Items[LightningStorm::CloudsManifesting.Count - 1] == cloud
			&& LightningStorm::CloudsPresent.Items[LightningStorm::CloudsPresent.Count - 1] == cloud);
	}
	CheckIs("strike: two clouds manifesting", LightningStorm::CloudsManifesting.Count, manifesting + 2);
	CheckIs("strike: two clouds present", LightningStorm::CloudsPresent.Count, present + 2);

	LightningStorm::CloudsManifesting.Count = manifesting;
	LightningStorm::CloudsPresent.Count = present;
	while (AnimClass::Array.Count > anims) {
		AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
		--AnimClass::Array.Count;
		if (Alive(anim)) {
			delete anim;
		}
	}
	DestroyedObjects.Count = destroyed;
	world.Reset();
}

// --- 0x5CAF70, 0x5B1D90, 0x5B1E40 ------------------------------------------

unsigned long long counterFrequency = 0;
bool counterPresent = false;

bool TestCounter(unsigned long long * frequency)
{
	*frequency = counterPresent ? counterFrequency : 0;
	return counterPresent;
}

// A processor of family 6 (CPUID leaf 1: EAX 0x600) whose time stamp is
// what the test says.
unsigned long long stamp = 0;
int cpuidCalls = 0;
unsigned AllFlags(unsigned mask) { return mask; }
void Family6(unsigned leaf, Platform::CpuidRegisters * out)
{
	++cpuidCalls;
	*out = Platform::CpuidRegisters{0, 0, 0, 0};
	if (leaf == 0) {
		out->eax = 1;
	} else if (leaf == 1) {
		out->eax = 0x600;
	}
}
unsigned long long Stamp() { return stamp; }

void TestClock()
{
	bool (*const savedCounter)(unsigned long long *) = Platform::PerformanceFrequency;
	Platform::PerformanceFrequency = TestCounter;

	long high = -7;
	counterPresent = false;
	Check("frequency: no counter, 0 and 0", MillisecondTimerClass::PerformanceFrequency(&high) == 0 && high == 0);
	counterPresent = true;
	counterFrequency = 0x100000005ull;
	Check("frequency: low half answered, high half stored", MillisecondTimerClass::PerformanceFrequency(&high) == 5
		&& high == 1);

	counterPresent = false;
	MillisecondTimerClass const plain;
	Check("clock: no counter, 1.0", plain.TicksPerMillisecond == 1.0);
	counterPresent = true;
	counterFrequency = 3000000;
	MillisecondTimerClass const fast;
	Check("clock: 3 MHz is 3000 ticks a millisecond", fast.TicksPerMillisecond == 3000.0);
	counterFrequency = 0x100000005ull;
	MillisecondTimerClass const wide;
	// 4294967301 x 0.001, chopped (the nearest double here too).
	Check("clock: both halves of the frequency", wide.TicksPerMillisecond == 4294967.301);

	// Milliseconds: the processor is asked once, while the family is -1.
	Platform::ProcessorShim const savedProcessor = Platform::Processor;
	Platform::Processor = Platform::ProcessorShim{AllFlags, Family6, Stamp};
	int const savedFamily = MillisecondTimerClass::ProcessorFamily;
	MillisecondTimerClass::ProcessorFamily = -1;
	cpuidCalls = 0;
	stamp = 0x100000000ull + 21000;
	long double const ms = fast.Milliseconds();
	Check("milliseconds: the processor's family asked", MillisecondTimerClass::ProcessorFamily == 6 && cpuidCalls > 0);
	Check("milliseconds: the time stamp over the ticks", ms == 4294988296.0L / 3000.0L);
	cpuidCalls = 0;
	stamp = 6000;
	Check("milliseconds: asked only once", fast.Milliseconds() == 2.0L && cpuidCalls == 0);
	// A clock of exactly 1.0, or a processor before family 5: timeGetTime.
	unsigned const before = Platform_TimeGetTime();
	long double const plainMs = plain.Milliseconds();
	MillisecondTimerClass::ProcessorFamily = 4;
	long double const oldMs = fast.Milliseconds();
	unsigned const after = Platform_TimeGetTime();
	Check("milliseconds: no counter, timeGetTime", plainMs >= before && plainMs <= after);
	Check("milliseconds: a 486, timeGetTime", oldMs >= before && oldMs <= after);

	MillisecondTimerClass::ProcessorFamily = savedFamily;
	Platform::Processor = savedProcessor;
	Platform::PerformanceFrequency = savedCounter;
}

// --- 0x554A60 .. 0x555150 ---------------------------------------------------

unsigned short const Unlit = 7777;

void Darken()
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).Intensity_Normal = Unlit;
		}
	}
}

// The cells relit since Darken.
std::vector<std::pair<int, int>> Relit()
{
	std::vector<std::pair<int, int>> cells;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			if (world.At(x, y).Intensity_Normal != Unlit) {
				cells.emplace_back(x, y);
			}
		}
	}
	return cells;
}

// The five cells a light in the middle of (x, y) with visibility 300
// reaches (reach 2 cells; within 300 leptons: the cell and its four
// straight neighbours), in the order Relit lists them.
std::vector<std::pair<int, int>> Plus(int x, int y)
{
	return {{x, y - 1}, {x - 1, y}, {x, y}, {x + 1, y}, {x, y + 1}};
}

struct CellLight
{
	unsigned Intensity;
	unsigned short Ambient, Normal, Terrain, Up, Red, Green, Blue;
	bool operator==(CellLight const &) const = default;
};

CellLight LightOf(int x, int y)
{
	CellClass const & cell = world.At(x, y);
	return CellLight{cell.Intensity, cell.Ambient, cell.Intensity_Normal, cell.Intensity_Terrain, cell.Color1_Blue,
		cell.Color2_Red, cell.Color2_Green, cell.Color2_Blue};
}

bool Queued(std::vector<std::pair<int, int>> const & cells, int from = 0)
{
	if (LightSourceClass::PendingCells.Count != from + static_cast<int>(cells.size())) {
		return false;
	}
	for (std::size_t i = 0; i < cells.size(); ++i) {
		LightSourceClass::PendingCellClass const * const pending = LightSourceClass::PendingCells.Items[from + static_cast<int>(i)];
		if (pending->Cell.X != cells[i].first || pending->Cell.Y != cells[i].second || pending->Convert != nullptr) {
			return false;
		}
	}
	return true;
}

void TestLights()
{
	world.Reset();
	int const savedDetail = GameOptionsClass::Instance.DetailLevel;
	GameOptionsClass::Instance.DetailLevel = 2;
	LightSourceClass::Array.Clear();
	// Never deleted (the destructor is tested on a light of its own).
	LightSourceClass * const light = new LightSourceClass(6 * 256 + 128, 6 * 256 + 128, 0, 300, 100, 1000, 1000, 1000);

	// Switched on now: the cells within reach are relit at once.
	Darken();
	light->Activate(false);
	Check("activate: on", light->Activated);
	Check("activate: the five cells within 300 leptons relit at once", Relit() == Plus(6, 6)
		&& LightSourceClass::PendingCells.Count == 0);
	CellLight const immediate = LightOf(6, 6);
	Darken();
	light->Activate(false);
	Check("activate: already on, nothing", Relit().empty());

	// Switched off later: the five cells are queued, none relit yet.
	light->Deactivate(true);
	Check("deactivate: off", !light->Activated);
	Check("deactivate deferred: queued in order, nothing relit", Queued(Plus(6, 6)) && Relit().empty());
	Darken();
	light->Deactivate(true);
	Check("deactivate: already off, nothing", Relit().empty() && LightSourceClass::PendingCells.Count == 5);

	// The queue applied whole: forced, with no time at all.
	unsigned const count = LightSourceClass::UpdateCount;
	LightSourceClass::UpdateLightConverts(0, true);
	Check("update forced: every queued cell relit, the queue gone", Relit() == Plus(6, 6)
		&& LightSourceClass::PendingCells.Count == 0 && LightSourceClass::PendingCells.Items == nullptr
		&& !LightSourceClass::ScanDone && LightSourceClass::UpdateCount == count + 1);
	CellLight const deferred = LightOf(6, 6);
	Darken();
	light->UpdateCells(false);
	Check("update: the deferred light is the immediate one", LightOf(6, 6) == deferred);
	// The light's share at its own cell while on: all of its intensity
	// (100 x 1000 / 1000); nothing once it is off.
	Check("update: on, the light's share; off, none", immediate.Ambient == 100 && deferred.Ambient == 0);

	// ChangeLevels. Quirk kept: green is not compared and blue is compared
	// with the stored red.
	Darken();
	light->ChangeLevels(100, 1000, 500, 1000, false);
	Check("levels: same intensity, red and 'blue': unchanged", light->LightTint[1] == 1000 && Relit().empty());
	light->ChangeLevels(100, 1000, 500, 900, false);
	Check("levels: a blue unlike the stored red: taken", light->LightTint[0] == 1000 && light->LightTint[1] == 500
		&& light->LightTint[2] == 900);
	Check("levels: a light that is off relights nothing", Relit().empty());
	light->ChangeLevels(100, 1000, 600, 1000, false);
	Check("levels: blue changed back, unnoticed", light->LightTint[1] == 500 && light->LightTint[2] == 900);
	light->Activate(false);
	Darken();
	light->ChangeLevels(200, 1000, 500, 900, false);
	Check("levels: a light that is on relights its cells", light->LightIntensity == 200 && Relit() == Plus(6, 6));

	// Nothing with the lighting off or above the game's detail level.
	Darken();
	LightSourceClass::LightingEnabled = false;
	light->UpdateCells(false);
	light->UpdateCells(true);
	LightSourceClass::LightingEnabled = true;
	light->DetailLevel = 3;
	light->UpdateCells(false);
	light->DetailLevel = 2;
	Check("update: lighting off or too detailed, nothing", Relit().empty() && LightSourceClass::PendingCells.Count == 0);

	// A deferred update with a queue applies the old queue first.
	LightSourceClass * const other = new LightSourceClass(9 * 256 + 128, 9 * 256 + 128, 0, 300, 100, 1000, 1000, 1000);
	Darken();
	light->UpdateCells(true);
	Check("deferred: queued", Queued(Plus(6, 6)) && Relit().empty());
	other->UpdateCells(true);
	Check("deferred with a queue: the old queue applied, the new one queued", Relit() == Plus(6, 6)
		&& Queued(Plus(9, 9)));

	// Not forced: applied while (budget - 1) milliseconds are left; an
	// offer every OfferInterval updates (the answer is always "no more",
	// so the pause stays 50).
	Darken();
	LightSourceClass::UpdateCount = 100;
	LightSourceClass::LastOfferCount = 0;
	LightSourceClass::OfferInterval = 50;
	LightSourceClass::UpdateLightConverts(1000, false);
	Check("update with time: applied", Relit() == Plus(9, 9) && LightSourceClass::PendingCells.Count == 0);
	Check("update with time: the offer made", LightSourceClass::UpdateCount == 101 && LightSourceClass::LastOfferCount == 101
		&& LightSourceClass::OfferInterval == 50);
	LightSourceClass::UpdateLightConverts(1000, false);
	Check("update with time: no offer within the interval", LightSourceClass::UpdateCount == 102
		&& LightSourceClass::LastOfferCount == 101);

	// Without time the scan stops at the first 16th position it reaches
	// (index 15 of 20) and nothing is applied; a forced call goes on from
	// there.
	Darken();
	LightSourceClass::ScanIndex = 0;
	for (int i = 0; i < 20; ++i) {
		LightSourceClass::PendingCellClass * const pending = new LightSourceClass::PendingCellClass;
		pending->Cell = CellStruct{static_cast<short>(3 + i % 10), static_cast<short>(5 + i / 10)};
		LightSourceClass::PendingCells.AddItem(pending);
	}
	LightSourceClass::UpdateLightConverts(0, false);
	Check("update without time: four scanned, none applied", LightSourceClass::ScanIndex == 15
		&& LightSourceClass::ScanRemaining == 16 && !LightSourceClass::ScanDone && LightSourceClass::PendingCells.Count == 20
		&& Relit().empty());
	LightSourceClass::UpdateLightConverts(0, true);
	Check("update forced after: the rest scanned, all applied", LightSourceClass::ScanIndex == -1
		&& LightSourceClass::ScanRemaining == 0 && LightSourceClass::PendingCells.Count == 0 && Relit().size() == 20);

	// The destructor: off the list, and a light that was on relights its
	// cells at once.
	Darken();
	LightSourceClass * const doomed = new LightSourceClass(9 * 256 + 128, 6 * 256 + 128, 0, 300, 100, 1000, 1000, 1000);
	doomed->Activated = true;
	int const listed = LightSourceClass::Array.Count;
	delete doomed;
	bool gone = true;
	for (int i = 0; i < LightSourceClass::Array.Count; ++i) {
		gone = gone && LightSourceClass::Array.Items[i] != doomed;
	}
	Check("destructor: off the list", gone && LightSourceClass::Array.Count == listed - 1);
	Check("destructor: a light that was on relights its cells", Relit() == Plus(9, 6));
	Darken();
	LightSourceClass * const dark = new LightSourceClass(9 * 256 + 128, 6 * 256 + 128, 0, 300, 100, 1000, 1000, 1000);
	delete dark;
	Check("destructor: a light that was off relights nothing", Relit().empty()
		&& LightSourceClass::Array.Count == listed - 1);

	GameOptionsClass::Instance.DetailLevel = savedDetail;
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	TestStart();
	TestStrike();
	TestClock();
	TestLights();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
