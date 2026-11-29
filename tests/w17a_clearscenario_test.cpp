// The scenario's game state emptied before a saved game is read
// (ScenarioClass::Clear_Scenario) and the three clears it calls that wave
// 17a converted: the lights, the weather superweapons' state and the
// scenario particle system's particles (wave 17a, foundation pass).
// Expected values by hand from the disassembly; the callees still pending
// are seams whose handlers note when they ran (the object clear, the map's
// Init_Clear and Init_Campaigns, real since wave 17b, are seen through
// their effects and their own pending callees).
//
// VERIFIES 0x6851F0
// VERIFIES 0x5549A0
// VERIFIES 0x539760
// VERIFIES 0x62E650
#include "fakes.h"
#include "w10a_world.h"
#include "w15a_cellmap.h"
#include "w18a_clearprobe.h"
#include "w19l_callbackprobe.h"
#include "w25f_mapbuffers.h"

#include "abstracttype/abstracttypeclass.h"
#include "audio/volumestruct.h"
#include "campaign/campaignclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "layer/logicclass.h"
#include "lighting/lightsourceclass.h"
#include "object/pointerexpirednotification.h"
#include "particle/particleclass.h"
#include "particle/particlesystemclass.h"
#include "planning/planningtokenclass.h"
#include "platform/findfile.h"
#include "power/powerclass.h"
#include "radar/radareventclass.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "super/chronoscreeneffect.h"
#include "super/lightningstorm.h"
#include "super/nukeflash.h"
#include "super/psydom.h"
#include "tactical/tacticalclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::string Order; // one letter per death, release or seam call

// A light that notes its death and whether relighting was off then.
struct Light : LightSourceClass
{
	Light(char name) : LightSourceClass(0, 0, 0, 0, 0, 0, 0, 0), Name(name) {}
	~Light() override
	{
		Order += Name;
		DarkDeath = !LightSourceClass::LightingEnabled;
	}
	char Name;
	static bool DarkDeath;
};
bool Light::DarkDeath = false;

void TestLights()
{
	Order.clear();
	DynamicVectorClass<LightSourceClass *> & lights = LightSourceClass::Array;
	Check("lights: none at the start", lights.Count == 0);
	Light * const first = new Light('1');
	Light * const second = new Light('2');
	Light * const third = new Light('3');
	lights.AddItem(nullptr); // a null entry: only removed
	LightSourceClass::PendingCells.AddItem(new LightSourceClass::PendingCellClass);
	LightSourceClass::PendingCells.AddItem(new LightSourceClass::PendingCellClass);
	(void)first;
	(void)third;

	LightSourceClass::DeleteAll();
	// 1 dies and leaves the list, then the front entry (2) is removed
	// undeleted; 3 dies and leaves, the null behind it is removed.
	Check("lights: every second one only unlisted", Order == "13");
	Check("lights: deleted with relighting off", Light::DarkDeath);
	Check("lights: the lists empty, relighting on again", lights.Count == 0
		&& LightSourceClass::PendingCells.Count == 0 && LightSourceClass::LightingEnabled);
	delete second; // the leaked one (no longer listed)
	Check("lights: the leaked one was still alive", Order == "132");
}

// The weather superweapons' state.
struct Snapshot : BSurface
{
	Snapshot() : BSurface(4, 4) {}
	~Snapshot() override { ++Deaths; }
	static int Deaths;
};
int Snapshot::Deaths = 0;

void TestWeather(W10a::World & world)
{
	W15aMap::NoCells cells;
	LightningStorm::Active = true;
	LightningStorm::TimeToEnd = true;
	LightningStorm::Coords = CellStruct{10, 11};
	LightningStorm::Owner = reinterpret_cast<HouseClass *>(0x10);
	LightningStorm::Deferment = 5;
	LightningStorm::StartTime = 100;
	LightningStorm::Duration = 200;
	NukeFlash::Status = 2;
	NukeFlash::StartTime = 30;
	NukeFlash::Duration = 40;
	PsyDom::Status = 3;
	PsyDom::Coords = CellStruct{12, 13};
	PsyDom::Anim = reinterpret_cast<AnimClass *>(0x20);
	PsyDom::Owner = reinterpret_cast<HouseClass *>(0x30);
	AnimClass const * const cloud = reinterpret_cast<AnimClass const *>(0x40);
	LightningStorm::CloudsManifesting.AddItem(cloud);
	LightningStorm::CloudsPresent.AddItem(cloud);
	LightningStorm::BoltsPresent.AddItem(cloud);
	world.Scenario.AmbientOriginal = 77;
	world.Scenario.AmbientTarget = 12;
	ChronoScreenEffect::Snapshot = new Snapshot;
	ChronoScreenEffect::Duration = 9;
	ChronoScreenEffect::Status = 2;
	MapClass::Instance.RedrawBitfield = 0;

	LightningStorm::Clear();
	Check("weather: the storm off, its cell zero, no owner, no deferment", !LightningStorm::Active
		&& LightningStorm::Coords.X == 0 && LightningStorm::Coords.Y == 0 && LightningStorm::Owner == nullptr
		&& LightningStorm::Deferment == 0);
	Check("weather: TimeToEnd untouched", LightningStorm::TimeToEnd);
	Check("weather: the four times -1", LightningStorm::StartTime == -1 && LightningStorm::Duration == -1
		&& NukeFlash::StartTime == -1 && NukeFlash::Duration == -1);
	Check("weather: the flash and the dominator idle", NukeFlash::Status == 0 && PsyDom::Status == 0
		&& PsyDom::Coords.X == 0 && PsyDom::Coords.Y == 0 && PsyDom::Anim == nullptr && PsyDom::Owner == nullptr);
	Check("weather: the animation lists emptied, their storage freed",
		LightningStorm::CloudsManifesting.Count == 0 && LightningStorm::CloudsManifesting.Items == nullptr
		&& LightningStorm::CloudsPresent.Count == 0 && LightningStorm::CloudsPresent.Capacity == 0
		&& LightningStorm::BoltsPresent.Count == 0 && LightningStorm::BoltsPresent.Items == nullptr);
	Check("weather: the ambient light's target back to the map's", world.Scenario.AmbientTarget == 77);
	Check("weather: the chronosphere's snapshot deleted, the effect stopped", Snapshot::Deaths == 1
		&& ChronoScreenEffect::Snapshot == nullptr && ChronoScreenEffect::Duration == 0
		&& ChronoScreenEffect::Status == 0);
	Check("weather: relit (the sidebar's redraw 1)", (MapClass::Instance.RedrawBitfield & 1) != 0);

	// No snapshot: nothing deleted.
	LightningStorm::Clear();
	Check("weather: no snapshot, none deleted", Snapshot::Deaths == 1);
	LightningStorm::TimeToEnd = false;
}

// The particle system's particles told they are gone.
struct System : ParticleSystemClass
{
	void Update() override {}
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
	~System() override { ++Deaths; }
	static int Deaths;
};
int System::Deaths = 0;

struct Spark : ParticleClass
{
	Spark(char letter, System * system, bool leaves) : Letter(letter), Home(system), Leaves(leaves) {}
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
	int vt_entry_1E8() override { return 0; }
	void UnInit() override
	{
		Order += Letter;
		if (Leaves) {
			// As an announcement would: out of the system's list.
			ParticleClass * const self = this;
			int const index = Home->Particles.FindItemIndex(self);
			if (index != -1) {
				Home->Particles.RemoveItem(index);
			}
		}
	}
	char Letter;
	System * Home;
	bool Leaves;
};

void TestParticles()
{
	Order.clear();
	System * const system = new System;
	Spark * const a = new Spark('a', system, false);
	Spark * const b = new Spark('b', system, true);
	Spark * const c = new Spark('c', system, false);
	system->Particles.AddItem(a);
	system->Particles.AddItem(b);
	system->Particles.AddItem(c);

	system->UnInit_All_Particles();
	Check("particles: each told, from the last", Order == "cba");
	Check("particles: the list empty", system->Particles.Count == 0);

	// One that takes the one before it out: that one is passed over.
	struct Greedy : Spark
	{
		using Spark::Spark;
		void UnInit() override
		{
			Order += Letter;
			Home->Particles.RemoveItem(0);
		}
	};
	Order.clear();
	Spark * const d = new Spark('d', system, false);
	Greedy * const e = new Greedy('e', system, false);
	system->Particles.AddItem(d);
	system->Particles.AddItem(e);
	system->UnInit_All_Particles();
	// e takes d (index 0) out; the slot at 1 still holds e (RemoveItem
	// leaves the old last word), found at 0 and removed: the list is
	// empty and d, below the count now, is never told.
	Check("particles: the shrunk list re-read, the one passed over not told", Order == "e"
		&& system->Particles.Count == 0);

	for (Spark * spark : {a, b, c, d, static_cast<Spark *>(e)}) {
		delete spark;
	}
	delete system;
}

// The whole clear.
struct Mortal : FakeObject
{
	Mortal(char letter, AbstractType kind) : FakeObject(kind), Letter(letter) {}
	~Mortal() override
	{
		Order += Letter;
		DarkDeath = DarkDeath && !LightSourceClass::LightingEnabled;
	}
	char Letter;
	static bool DarkDeath;
};
bool Mortal::DarkDeath = true;

struct TagType : TagTypeClass
{
	explicit TagType(char const * id) : TagTypeClass(id) {}
	~TagType() override { Order += 't'; }
};

struct ClearSeen
{
	bool TilesOut = false;
	bool RandomOff = false;
	bool GlobalsLeft = false;
	bool MapRectZero = false;
	bool LayersAfter = false; // the sidebar's and power's own steps after the map's
	bool WaypointsCleared = false;
	bool CampaignPattern = false;
	bool LightningCleared = false;
	bool PlanningLeft = false;
	bool PlanningCleared = false;
	int InitAtClear = -1;
};
ClearSeen clearSeen;

bool HoldsTile(DynamicVectorClass<AbstractTypeClass *> const & types)
{
	for (int i = 0; i < types.Count; ++i) {
		if (types.Items[i]->WhatAmI() == AbstractType::IsotileType) {
			return true;
		}
	}
	return false;
}

void TestClearScenario(W10a::World & world)
{
	W15aMap::NoCells cells;
	// The object clear (Game::Clear_All_Objects, 0x534450) is real since
	// wave 17b: it is seen at the probe it deletes first (W18aClear: after
	// the destroyed list and the SHP references' clear, 0x69E210, real
	// since wave 18a, before any other deletion), with the "scenario is
	// being set up" counter raised; then by the deaths of what it deletes.
	W18aClear::Watch all([] {
		Order += 'O';
		clearSeen.InitAtClear = Unsorted::ScenarioInit;
		clearSeen.TilesOut = !HoldsTile(AbstractTypeClass::Array);
		clearSeen.RandomOff = ScenarioClass::Instance->Random.Disabled;
		clearSeen.GlobalsLeft = ScenarioClass::Instance->GlobalVariables[3].Value; // cleared after
		clearSeen.PlanningLeft = PlanningNodeClass::PlanningModeActive && Planning::PendingRefusal == 2;
	});
	// The planning mode's clear (0x6370B0) is real since wave 17b: it ran
	// once the map's Init_Clear runs. The map's Init_Clear (0x5BDF50) and
	// Init_Campaigns (0x52CB90) are real too since wave 17b (no longer
	// seams): the first through the sidebar's Init_Clear it calls first
	// (0x6A5030, real since wave 18g), which goes down the layers to the
	// map's own Init_Clear (0x5659F0), whose first step is the game's idle
	// work (Game::CallBack 0x48D080, real since wave 19a, seen at its
	// in-game movie question through tests/w19l_callbackprobe.h since its
	// audio service 0x406F70 is real: its first call marks the map's
	// Init_Clear), the layers' own steps after it (the tab
	// showing 0 and the power layer's output -1, 3 and 7 until then), and
	// its cursor fields; the second through its search for "BATTLEMD*.INI"
	// (answered with no match, so that only the missing BATTLEMD.INI is
	// read: no campaign).
	int idle = 0;
	CallBackProbe::Probe map([&idle] {
		if (idle++ != 0) {
			return;
		}
		Order += 'M';
		clearSeen.LightningCleared = LightningStorm::StartTime == -1;
		clearSeen.PlanningCleared = !PlanningNodeClass::PlanningModeActive && Planning::PendingRefusal == -1;
		clearSeen.LayersAfter = ScrollClass::Instance.ActiveTabIndex == 3 && PowerClass::Instance.PowerOutput == 7;
		RectangleStruct const & rect = MapClass::Instance.MapRect;
		clearSeen.MapRectZero = rect.X == 0 && rect.Y == 0 && rect.Width == 0 && rect.Height == 0;
	});
	ScrollClass::Instance.ActiveTabIndex = 3; // +0x539C
	PowerClass::Instance.PowerOutput = 7;     // +0x153C
	auto const savedFirst = Platform::FindFirstHandler;
	Platform::FindFirstHandler = [](char const * pattern, Platform::FindData *) {
		Order += 'C';
		clearSeen.CampaignPattern = std::strcmp(pattern, "BATTLEMD*.INI") == 0;
		clearSeen.WaypointsCleared = ScenarioClass::Instance->Waypoints[5].X == UndefinedWaypointCell.X
			&& ScenarioClass::Instance->Waypoints[5].Y == UndefinedWaypointCell.Y;
		return Platform::Find_Invalid();
	};
	DisplayClass::Instance.MouseCursorIsMini = true;
	DisplayClass::Instance.MouseCursorLastIndex = 7;
	int const campaignsBefore = CampaignClass::Array.Count;

	ScenarioClass & scenario = world.Scenario;
	Order.clear();
	clearSeen = ClearSeen{};
	DynamicVectorClass<AbstractClass *> & objects = PointerExpiredNotification::NotifyInvalid_A8E360.Array;
	Check("clear: the object list starts empty", objects.Count == 0);
	DynamicVectorClass<AbstractTypeClass *> & types = AbstractTypeClass::Array;
	int const typesBefore = types.Count;

	// The volume, the player, a few scenario values.
	AudioLevelsTag levels{};
	AudioLevelsTag * const savedLevels = SessionClass::PausedLevels;
	SessionClass::PausedLevels = &levels;
	ScenarioClass::VolumeBeforePause = 0x1000;
	HouseClass * const player = new HouseClass();
	HouseClass::CurrentPlayer = player;
	scenario.UniqueID = 55;
	scenario.HomeCell = 3;
	scenario.Random.Disabled = false;
	scenario.GlobalVariables[3].Value = true;
	scenario.GlobalVariables[49].Value = true;
	scenario.VariablesChanged = false;
	scenario.ParTimeEasy = 1;
	scenario.ParTimeMedium = 2;
	scenario.ParTimeDifficult = 3;
	std::strcpy(scenario.UnderParTitle, "Under");
	std::strcpy(scenario.OverParMessage, "Over");
	UndefinedWaypointCell = CellStruct{-1, -1};
	scenario.Waypoints[5] = CellStruct{3, 4};

	// Two isometric tile types among the types: out during the deletion
	// of everything, back at the end afterwards.
	IsometricTileTypeClass * const clear = new IsometricTileTypeClass;
	IsometricTileTypeClass * const road = new IsometricTileTypeClass;
	int const tilesBefore = IsometricTileTypeClass::Array.Count;
	IsometricTileTypeClass::Array.AddItem(clear);
	IsometricTileTypeClass::Array.AddItem(road);
	types.AddItem(clear);
	TagType * const tagType = new TagType("W17ATAG"); // in both type lists
	types.AddItem(road);
	if constexpr (Fixes::Enabled) {
		// A null tag type: only removed (FIX ClearScenarioStuckTagType: the
		// executable loops forever on it).
		TagTypeClass::Array.AddItem(nullptr);
	}

	// The map's zone connections, the tags lists, the logic layer, the
	// current selection.
	MapClass::Instance.ZoneConnections.AddItem(ZoneConnectionClass{});
	TagClass * const fakeTag = reinterpret_cast<TagClass *>(0x50);
	MapClass::MapTags.AddItem(fakeTag);
	LogicClass::LogicTags.AddItem(fakeTag);
	MapClass::Instance.MapRect = RectangleStruct{0, 0, 4, 11};

	// The objects: a unit and an object of the bullet kind (not in the
	// bullets' list), both deleted by the object clear, the list's front
	// entry until it is empty (slot 8: the bullet kind is not released
	// there). (A null entry would hang that loop, as in the executable;
	// Clear_Scenario's own loop, whose guard removes one, then finds the
	// list empty.)
	Mortal * const unit = new Mortal('u', AbstractType::Unit);
	Mortal * const bullet = new Mortal('b', AbstractType::Bullet);
	(void)bullet;
	LogicClass::Instance.AddItem(unit);
	ObjectClass::CurrentObjects.AddItem(unit);

	// A tactical view of the heap's (the world's own is a member).
	TacticalClass * const oldView = new TacticalClass;
	oldView->EndGameGraphicsFrame = 4321;

	// The scenario's particle system, not in the object list (so that the
	// last step is the one to reach it).
	System * const system = new System;
	int const at = objects.FindItemIndex(system);
	if (at != -1) {
		objects.RemoveItem(at);
	}
	Game::ScenarioParticleSystem = system;
	int const systemDeaths = System::Deaths;

	LightningStorm::StartTime = 5;
	PlanningNodeClass::PlanningModeActive = true;
	Planning::PendingRefusal = 2;
	TechnoClass::TeamSelectNumber = 4;
	TechnoClass::SidebarTabObjects[1] = reinterpret_cast<TechnoClass *>(0x60);
	RadarEventClass::LastEventIndex = 2;

	int const initBefore = Unsorted::ScenarioInit;
	all.Arm();
	ScenarioClass::Clear_Scenario();

	Check("clear: the seams in order (objects, map, campaigns), the objects and the tag type deleted by the "
		"object clear", Order == "OubtMC");
	Check("clear: the object clear with the setup counter raised, lowered again",
		clearSeen.InitAtClear == initBefore + 1 && Unsorted::ScenarioInit == initBefore);
	Check("clear: the planning mode cleared (0x6370B0) after the objects, before the map's Init_Clear",
		clearSeen.PlanningLeft && clearSeen.PlanningCleared);
	// Clear_Scenario switches relighting off for its own deletion loop
	// only, which finds the list empty after the object clear.
	Check("clear: the objects deleted by the object clear, relighting on", !Mortal::DarkDeath
		&& LightSourceClass::LightingEnabled);
	Check("clear: the object list empty", objects.Count == 0);
	Check("clear: the unique id 1,000,000, the random generator on again (off meanwhile)",
		scenario.UniqueID == 1000000 && !scenario.Random.Disabled && clearSeen.RandomOff);
	Check("clear: the volume asked for at full", ScenarioClass::VolumeBeforePause == 0x4000
		&& levels.Volume.GetTarget() == 0x4000);
	Check("clear: no player", HouseClass::CurrentPlayer == nullptr);
	Check("clear: the defaults set", scenario.HomeCell == 699);
	Check("clear: the tiles out while everything is deleted, then back at the end", clearSeen.TilesOut
		&& types.Count >= 2 && types.Items[types.Count - 2] == clear && types.Items[types.Count - 1] == road);
	Check("clear: the tag type deleted, the null one removed", TagTypeClass::Array.Count == 0
		&& types.Count == typesBefore + 2);
	Check("clear: the zone connections emptied, their storage freed", MapClass::Instance.ZoneConnections.Count == 0
		&& MapClass::Instance.ZoneConnections.Items == nullptr && MapClass::Instance.ZoneConnections.Capacity == 0);
	Check("clear: the globals cleared after the deletion, marked changed", clearSeen.GlobalsLeft
		&& !scenario.GlobalVariables[3].Value && !scenario.GlobalVariables[49].Value && scenario.VariablesChanged);
	Check("clear: a new tactical view", TacticalClass::Instance != nullptr
		&& TacticalClass::Instance->EndGameGraphicsFrame != 4321);
	Check("clear: the tags lists emptied", MapClass::MapTags.Count == 0 && MapClass::MapTags.Items == nullptr
		&& LogicClass::LogicTags.Count == 0 && LogicClass::LogicTags.Capacity == 0);
	Check("clear: the par times 3,600 and no par texts", scenario.ParTimeEasy == 3600 && scenario.ParTimeMedium == 3600
		&& scenario.ParTimeDifficult == 3600 && scenario.UnderParTitle[0] == '\0' && scenario.OverParMessage[0] == '\0'
		&& std::strcmp(scenario.UnderParTitle + 1, "nder") == 0);
	Check("clear: the weather cleared before the map's Init_Clear", clearSeen.LightningCleared);
	Check("clear: the map's rectangle zero for its Init_Clear", clearSeen.MapRectZero);
	Check("clear: the layers above the map cleared after it", clearSeen.LayersAfter
		&& ScrollClass::Instance.ActiveTabIndex == 0 && PowerClass::Instance.PowerOutput == -1);
	Check("clear: the logic layer and the selection emptied", LogicClass::Instance.Count == 0
		&& ObjectClass::CurrentObjects.Count == 0 && ObjectClass::CurrentObjects.Items == nullptr);
	Check("clear: the waypoints undefined before the campaigns", clearSeen.WaypointsCleared);
	Check("clear: the map's Init_Clear (0x5BDF50) reset the cursor after the sidebar's",
		!DisplayClass::Instance.MouseCursorIsMini && DisplayClass::Instance.MouseCursorLastIndex == 0);
	Check("clear: Init_Campaigns (0x52CB90) searched for BATTLEMD*.INI, no campaign read",
		clearSeen.CampaignPattern && CampaignClass::Array.Count == campaignsBefore);
	Platform::FindFirstHandler = savedFirst;
	Check("clear: the particle system deleted and forgotten", System::Deaths == systemDeaths + 1
		&& Game::ScenarioParticleSystem == nullptr);
	Check("clear: hotkeys, tab objects and the ring reset", TechnoClass::TeamSelectNumber == -1
		&& TechnoClass::SidebarTabObjects[1] == nullptr && RadarEventClass::LastEventIndex == -1);

	// Tidy up.
	IsometricTileTypeClass::Array.Count = tilesBefore;
	types.RemoveItem(types.Count - 1);
	types.RemoveItem(types.Count - 1);
	delete clear;
	delete road;
	delete TacticalClass::Instance;
	TacticalClass::Instance = &world.Tactical;
	MapClass::Instance.MapRect = RectangleStruct{0, 0, 4, 11};
	SessionClass::PausedLevels = savedLevels;
	UndefinedWaypointCell = CellStruct{0, 0};
	(void)tagType;
	(void)player; // left alive: houses are not the clear's
}

} // namespace

int main()
{
	W10a::World world;
	TestLights();
	TestWeather(world);
	TestParticles();
	TestClearScenario(world);
	failures += W10a::failures;
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w17a_clearscenario: all passed\n");
	return 0;
}
