// VERIFIES 0x684C30 (ScenarioClass::Finish_Start)
//
// The last steps of starting a scenario (wave 19a, foundation pass), on the
// small world of w10a_world.h. Expected values by hand from the
// disassembly: ScenarioInit one higher while the buildings' construction
// options are asked and the tags gathered, back after; the four views at
// the home waypoint (the alternative one when the carried-over record's
// first global is set), only in a campaign outside Armageddon mode, and
// the tactical view where SetTacticalPosition puts that cell's middle (the
// flat world's ground is 0 high); the tag types' instances on MapTags
// (flag 4, event 0x18), LogicTags (flag 0x10, event 0x0D) and the house's
// RelatedTags (flag 8, event 3; the house of the first trigger's house
// type by ArrayIndex); AllowWinBlocks raised by the house type's
// TypeIndex; FillSilos: money 1000, ore worth 300, IncomeMult 1: three
// units (1000, 700, 400 are above 300; 100 is not), each crediting 300
// (HouseClass::GiveTiberium as converted) and 5 points; one twinkle on the
// world's one ore cell with OreTwinkleChance 1 (RandomRanged(0, 0)); the
// scenario particle system, made once (0x62DC50) at (0xA80, 0xA80, 0) for
// nobody, of the type GasCloudSys (FindIndexOrAllocate makes it: the
// world has no particle system types; it stays, types live on); the
// detail rates from the rules. The sidebar is already shown,
// so TabClass::Activate(1) changes nothing (not pinned here).
#include "w10a_world.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "evade/evadeclass.h"
#include "game/fpscounter.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "layer/logicclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggertypeclass.h"
#include "types/tiberiumclass.h"

#include <cstdio>
#include <cstring>

using W10a::Check;

namespace {

// A building whose construction options are counted, with the
// ScenarioInit seen then.
struct Builder : FakeBuilding
{
	void UpdateConstructionOptions() override
	{
		++Calls;
		SeenInit = Unsorted::ScenarioInit;
	}
	int Calls = 0;
	int SeenInit = -1;
};

bool Holds(DynamicVectorClass<TagClass *> const & list, int from, TagTypeClass const * type)
{
	for (int i = from; i < list.Count; ++i) {
		if (list.Items[i] != nullptr && list.Items[i]->Type == type) {
			return true;
		}
	}
	return false;
}

} // namespace

int main()
{
	W10a::World world;
	ScenarioClass & scenario = *ScenarioClass::Instance;
	RulesClass & rules = *RulesClass::Instance;
	TabClass::Instance.IsSidebarActive = true;
	SessionClass::Instance.GameMode = 0;

	// The building.
	Builder * const builder = new Builder;
	int const buildingCount = BuildingClass::Array.Count;
	BuildingClass::Array.AddItem(builder);

	// The waypoints: home 3 at (5, 6), the alternative 4 at (7, 8).
	scenario.HomeCell = 3;
	scenario.AltHomeCell = 4;
	scenario.Waypoints[3] = CellStruct{5, 6};
	scenario.Waypoints[4] = CellStruct{7, 8};

	// The houses: one country (ArrayIndex and TypeIndex 7).
	HouseTypeClass & country = *new HouseTypeClass; // kept: types live on
	country.ArrayIndex = 7;
	country.TypeIndex = 7;
	country.IncomeMult = 1.0f;
	HouseTypeClass & other = *new HouseTypeClass; // kept: types live on
	other.ArrayIndex = 8;
	other.TypeIndex = 7; // AllowWin finds the country of TypeIndex 7: the first house
	other.IncomeMult = 1.0f;
	HouseClass * const rich = new HouseClass();
	rich->Type = &country;
	rich->Balance = 1000;
	rich->TotalStorage = 10;
	HouseClass * const full = new HouseClass();
	full->Type = &other;
	full->Balance = 1000;
	full->TotalStorage = 0; // no room: nothing bought
	HouseClass * houses[2] = {rich, full};
	HouseClass ** const savedHouses = HouseClass::ArrayItems;
	int const savedHouseCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;

	// The ore: one overlay, one tiberium worth 300, on the cell (5, 5).
	static OverlayTypeClass ore;
	ore.Tiberium = true;
	ore.ArrayIndex = OverlayTypeClass::Array.Count;
	OverlayTypeClass::Array.AddItem(&ore);
	static TiberiumClass tiberium;
	tiberium.Image = &ore;
	tiberium.NumImages = 1;
	tiberium.Value = 300;
	int const tiberiumCount = TiberiumClass::Array.Count;
	tiberium.ArrayIndex = tiberiumCount;
	TiberiumClass::Array.AddItem(&tiberium);
	world.At(5, 5).OverlayTypeIndex = ore.ArrayIndex;

	// The tag types: on the map (event 0x18), the logic (0x0D), a house
	// (3, the first trigger's house type `country`), and an AllowWin
	// action (its trigger's house type `other`).
	int const typeCount = TagTypeClass::Array.Count;
	TEventClass * const mapEvent = new TEventClass; // the trigger type deletes it
	mapEvent->EventKind = 0x18;
	TEventClass * const logicEvent = new TEventClass; // the trigger type deletes it
	logicEvent->EventKind = 0x0D;
	TEventClass * const houseEvent = new TEventClass; // the trigger type deletes it
	houseEvent->EventKind = 0x03;
	TActionClass * const winAction = new TActionClass;
	winAction->ActionKind = TActionClass::AllowWin;
	TriggerTypeClass & mapTrigger = *new TriggerTypeClass; // kept: types live on
	mapTrigger.FirstEvent = mapEvent;
	TriggerTypeClass & logicTrigger = *new TriggerTypeClass; // kept: types live on
	logicTrigger.FirstEvent = logicEvent;
	TriggerTypeClass & houseTrigger = *new TriggerTypeClass; // kept: types live on
	houseTrigger.FirstEvent = houseEvent;
	houseTrigger.House = &country;
	TriggerTypeClass & winTrigger = *new TriggerTypeClass; // kept: types live on
	winTrigger.FirstAction = winAction;
	winTrigger.House = &other;
	TagTypeClass & mapType = *new TagTypeClass; // kept: types live on
	mapType.FirstTrigger = &mapTrigger;
	TagTypeClass & logicType = *new TagTypeClass; // kept: types live on
	logicType.FirstTrigger = &logicTrigger;
	TagTypeClass & houseType = *new TagTypeClass; // kept: types live on
	houseType.FirstTrigger = &houseTrigger;
	TagTypeClass & winType = *new TagTypeClass; // kept: types live on
	winType.FirstTrigger = &winTrigger;
	TagTypeClass & orphan = *new TagTypeClass; // kept: types live on // flag 8 without a house type: passed over
	TEventClass * const orphanEvent = new TEventClass; // the trigger type deletes it
	orphanEvent->EventKind = 0x03;
	TriggerTypeClass & orphanTrigger = *new TriggerTypeClass; // kept: types live on
	orphanTrigger.FirstEvent = orphanEvent;
	orphan.FirstTrigger = &orphanTrigger;
	TagTypeClass::Array.AddItem(&mapType);
	TagTypeClass::Array.AddItem(&logicType);
	TagTypeClass::Array.AddItem(&houseType);
	TagTypeClass::Array.AddItem(&winType);
	if constexpr (Fixes::Enabled) {
		// FIX StartTagTypeNoTrigger: the executable reads the missing house
		// through null, so only the fixed build is given the orphan.
		TagTypeClass::Array.AddItem(&orphan);
	}
	Check("the flags as planned", (mapType.GetFlags() & 0x1C) == 4 && (logicType.GetFlags() & 0x1C) == 0x10
		&& (houseType.GetFlags() & 0x1C) == 8 && (winType.GetFlags() & 0x1C) == 0 && winType.HasAllowWinAction());
	int const mapTags = MapClass::MapTags.Count;
	int const logicTags = LogicClass::LogicTags.Count;
	int const relatedTags = rich->RelatedTags.Count;

	// The rules: one twinkle on each ore cell; the detail rates.
	AnimTypeClass & twinkle = *new AnimTypeClass; // kept: types live on
	rules.OreTwinkle = &twinkle;
	rules.OreTwinkleChance = 1;
	rules.DetailMinFrameRateNormal = 17;
	rules.DetailBufferZoneWidth = 6;
	scenario.FillSilos = true;
	int const anims = AnimClass::Array.Count;
	int const systemTypes = ParticleSystemTypeClass::Array.Count;
	int const particleSystems = ParticleSystemClass::Array.Count;
	Game::ScenarioParticleSystem = nullptr;
	Unsorted::ScenarioInit = 0;

	ScenarioClass::Finish_Start();

	Check("ScenarioInit back", Unsorted::ScenarioInit == 0);
	Check("the construction options, ScenarioInit raised", builder->Calls == 1 && builder->SeenInit == 1);
	Check("the sidebar redrawn", (MapClass::Instance.RedrawBitfield & 2) != 0);
	Check("the views at home", scenario.View1 == CellStruct{5, 6} && scenario.View2 == CellStruct{5, 6}
		&& scenario.View3 == CellStruct{5, 6} && scenario.View4 == CellStruct{5, 6});
	Point2D const moved = world.Tactical.TacticalPos;
	CoordStruct const home{5 * 256 + 128, 6 * 256 + 128, 0};
	world.Tactical.TacticalPos = Point2D{-1, -1};
	world.Tactical.SetTacticalPosition(&home);
	Check("the view centred on the home cell", moved == world.Tactical.TacticalPos);
	Check("the map's tags", MapClass::MapTags.Count == mapTags + 1 && Holds(MapClass::MapTags, mapTags, &mapType));
	Check("the logic's tags", LogicClass::LogicTags.Count == logicTags + 1
		&& Holds(LogicClass::LogicTags, logicTags, &logicType));
	Check("the house's tags", rich->RelatedTags.Count == relatedTags + 1
		&& Holds(rich->RelatedTags, relatedTags, &houseType));
	Check("AllowWin: the house by TypeIndex", rich->AllowWinBlocks == 1 && full->AllowWinBlocks == 0);
	Check("FillSilos: three units bought", rich->Balance == 1900 && rich->PointTotal == 15);
	Check("FillSilos: no storage, none", full->Balance == 1000 && full->PointTotal == 0);
	// (Where it stands is AnimClass's business: ObjectClass::Unlimbo in
	// this world leaves it unplaced.)
	Check("one twinkle on the ore", AnimClass::Array.Count == anims + 1
		&& AnimClass::Array.Items[anims]->Type == &twinkle);
	ParticleSystemClass * const gas = static_cast<ParticleSystemClass *>(Game::ScenarioParticleSystem);
	Check("the scenario's particle system, of a new type GasCloudSys", gas != nullptr
		&& ParticleSystemTypeClass::Array.Count == systemTypes + 1
		&& gas->Type == ParticleSystemTypeClass::Array.Items[systemTypes]
		&& std::strcmp(gas->Type->ID, "GasCloudSys") == 0);
	Check("the scenario's particle system: listed, for nobody, aimed nowhere", gas != nullptr
		&& ParticleSystemClass::Array.Count == particleSystems + 1 && ParticleSystemClass::Array.Items[particleSystems] == gas
		&& gas->Owner == nullptr && gas->Target == nullptr && gas->OwnerHouse == nullptr
		&& gas->TargetCoords == CoordStruct{0, 0, 0});
	Check("the detail rates", Detail::MinFrameRate == 17 && Detail::BufferZoneWidth == 6);

	// Again: the instances are found (no second tag), each list gets the
	// same tag once more; the views at the alternative home.
	TagClass * const firstMapTag = MapClass::MapTags.Items[mapTags];
	EvadeClass::Instance.CarryOverGlobals[0] = 1;
	scenario.FillSilos = false;
	rules.OreTwinkle = nullptr;
	builder->Calls = 0;
	ScenarioClass::Finish_Start();
	Check("again: the same tag added again", MapClass::MapTags.Count == mapTags + 2
		&& MapClass::MapTags.Items[mapTags + 1] == firstMapTag);
	Check("again: the alternative home", scenario.View1 == CellStruct{7, 8} && scenario.View4 == CellStruct{7, 8});
	Check("again: AllowWin counted twice", rich->AllowWinBlocks == 2);
	Check("again: no silos filled", rich->Balance == 1900);
	Check("again: no twinkle without the anim type", AnimClass::Array.Count == anims + 1);
	Check("again: the buildings asked", builder->Calls == 1);
	Check("again: the particle system kept, no second", Game::ScenarioParticleSystem == gas
		&& ParticleSystemClass::Array.Count == particleSystems + 1);
	EvadeClass::Instance.CarryOverGlobals[0] = 0;

	// Outside a campaign, and in Armageddon mode: the views stay.
	scenario.View1 = scenario.View4 = CellStruct{1, 1};
	SessionClass::Instance.GameMode = 1;
	ScenarioClass::Finish_Start();
	Check("not a campaign: the views stay", scenario.View1 == CellStruct{1, 1} && scenario.View4 == CellStruct{1, 1});
	SessionClass::Instance.GameMode = 0;
	Unsorted::ArmageddonMode = true;
	ScenarioClass::Finish_Start();
	Check("Armageddon: the views stay", scenario.View1 == CellStruct{1, 1});
	Unsorted::ArmageddonMode = false;

	if constexpr (Fixes::Enabled) {
		// A home waypoint outside the table: the zero cell (FIX
		// FinishStartHomeWaypointBound: the executable reads past it).
		scenario.HomeCell = 5000;
		ScenarioClass::Finish_Start();
		Check("a home outside the table", scenario.View1 == CellStruct{0, 0});
		scenario.HomeCell = 3;
	}

	// The scenario's system goes (deleted: it leaves Array).
	Game::ScenarioParticleSystem = nullptr;
	delete gas;
	W10a::CheckIs("the made system deleted, Array as it was", ParticleSystemClass::Array.Count, particleSystems);

	// The particle system already there is kept.
	AbstractClass * const marker = reinterpret_cast<AbstractClass *>(0x5150);
	Game::ScenarioParticleSystem = marker;
	ScenarioClass::Finish_Start();
	Check("a particle system kept", Game::ScenarioParticleSystem == marker);
	Game::ScenarioParticleSystem = nullptr;

	MapClass::MapTags.Count = mapTags;
	LogicClass::LogicTags.Count = logicTags;
	TagTypeClass::Array.Count = typeCount;
	TiberiumClass::Array.Count = tiberiumCount;
	OverlayTypeClass::Array.Count -= 1;
	world.At(5, 5).OverlayTypeIndex = -1;
	BuildingClass::Array.Count = buildingCount;
	HouseClass::ArrayItems = savedHouses;
	HouseClass::ArrayCount = savedHouseCount;
	rules.OreTwinkle = nullptr;
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w19a_finishstart: all passed\n");
	return 0;
}
