// The prototypes of the method cases (prototypes.h): one object per class,
// built the conversion's way, as a test would build it. Each run copies it
// byte for byte (the copy gets vectors of its own), so it is never
// destroyed.
#include "prototypes.h"

#include "locomotion/classfactory.h"
#include "mission/missioncontrolclass.h"
#include "platform/com.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <vector>

namespace Match {

void Techno_Types();

template<>
RulesClass * Prototype<RulesClass>()
{
	static RulesClass * const prototype = [] {
		RulesClass * rules = new RulesClass(); // 0x665650's defaults
		// [General] TeamDelays, one per difficulty (AssignHandicap).
		for (int delay : {1000, 2000, 3000})
			rules->TeamDelays.AddItem(delay);
		// [Radiation] RadApplicationDelay (the constructor leaves 0):
		// FootClass::Update takes the frame modulo it.
		rules->RadApplicationDelay = 16;
		// [General] PadAircraft, the world's aircraft types: a building
		// type's GetCost (0x45ED50) reads the first two unchecked.
		Techno_Types();
		for (int i = 0; i < AircraftTypeClass::Array.Count; ++i)
			rules->PadAircraft.AddItem(AircraftTypeClass::Array.Items[i]);
		// [CombatDamage] C4Warhead, the world's first warhead: the
		// infantry's IronCurtain deals damage with it unchecked.
		if (WarheadTypeClass::Array.Count > 0)
			rules->C4Warhead = WarheadTypeClass::Array.Items[0];
		return rules;
	}();
	return prototype;
}

template<>
ScenarioClass * Prototype<ScenarioClass>()
{
	static ScenarioClass * const prototype = new ScenarioClass(ScenarioClass::InitTag{}); // 0x6832C0
	return prototype;
}

// A real engine has staged 0 to 3 bytes.
template<>
void Sanitize<CRCEngine>(CRCEngine & crc)
{
	crc.Index &= 3;
}

// The types the world has, made once and kept in their arrays: four
// tiberiums (TiberiumClass::Array) of the values the game's rules give.
std::vector<TiberiumClass *> const & Tiberiums()
{
	static std::vector<TiberiumClass *> const all = [] {
		std::vector<TiberiumClass *> made;
		char const * const ids[] = {"Riparius", "Cruentus", "Vinifera", "Aboreus"};
		int const values[] = {25, 50, 25, 100};
		for (int i = 0; i < 4; ++i) {
			TiberiumClass * tiberium = new TiberiumClass(ids[i]);
			tiberium->Value = values[i];
			made.push_back(tiberium);
		}
		return made;
	}();
	return all;
}

// The techno types the world has, made once the conversion's way and kept
// (each joins its own array, TechnoTypeClass's, ObjectTypeClass's and
// AbstractTypeClass's): a few of each kind with their constructors'
// values; the ids are only names. Each is armed with two weapons (each a
// warhead and a projectile of the world): with none, the code that fires
// read a null weapon type and the executable faulted every time.
void Techno_Types()
{
	static bool const made = [] {
		WarheadTypeClass * const warhead = new WarheadTypeClass("AP");
		BulletTypeClass * const bullet = new BulletTypeClass("Cannon");
		WeaponTypeClass * const cannon = new WeaponTypeClass("105mm");
		cannon->Warhead = warhead;
		cannon->Projectile = bullet;
		cannon->Damage = 65;
		cannon->ROF = 50;
		cannon->Range = 5 * 256;
		WeaponTypeClass * const gun = new WeaponTypeClass("M60");
		gun->Warhead = new WarheadTypeClass("SA");
		gun->Projectile = new BulletTypeClass("Invisible");
		gun->Damage = 15;
		gun->ROF = 20;
		gun->Range = 4 * 256;
		std::vector<TechnoTypeClass *> types;
		for (char const * id : {"GACNST", "GAPOWR", "GAPILE", "GAWEAP", "NAPOWR", "GAAIRC"})
			types.push_back(new BuildingTypeClass(id));
		BuildingTypeClass * const pad = static_cast<BuildingTypeClass *>(types.back());
		for (char const * id : {"AMCV", "MTNK", "HARV"})
			types.push_back(new UnitTypeClass(id));
		// Infantry walk and aircraft fly (the constructor stores
		// Teleport's class id, which the vehicles keep): each foot
		// class's prototype has a locomotor class of its own in a scene.
		ClassID const walk{0x4A582744u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
		ClassID const fly{0x4A582746u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
		for (char const * id : {"E1", "ENGINEER", "DOG"}) {
			InfantryTypeClass * const soldier = new InfantryTypeClass(id);
			soldier->Locomotor = walk;
			types.push_back(soldier);
		}
		// Aircraft dock at the pad (Dock: a building type's GetCost reads
		// the pad aircraft's first dock unchecked).
		for (char const * id : {"ORCA", "BPLN"}) {
			AircraftTypeClass * const plane = new AircraftTypeClass(id);
			plane->Locomotor = fly;
			plane->Dock.AddItem(pad);
			types.push_back(plane);
		}
		for (TechnoTypeClass * type : types) {
			type->Weapon[0].WeaponType = cannon;
			type->EliteWeapon[0].WeaponType = cannon;
			type->Weapon[1].WeaponType = gun;
			type->EliteWeapon[1].WeaponType = gun;
		}
		return true;
	}();
	(void)made;
}

// Makes a game object the conversion's way and takes back what its
// constructors list it in (FactoryClass::Array, BuildingClass::Array,
// TechnoClass::Array, FootClass::Array, the pointer-expiry lists): the
// runs walk those arrays, where a prototype has no place.
template<class Make>
auto Unlisted(Make make)
{
	std::vector<std::function<void()>> restores;
	Fields::Keep_Vectors keep{restores};
	Fields::Visit_Globals(keep);
	auto made = make();
	for (auto i = restores.rbegin(); i != restores.rend(); ++i)
		(*i)();
	return made;
}

// The house the game objects' prototypes are built for: their
// constructors register them with it (AddTracking), which the house
// prototype must not count. Each prototype's Owner then names the house
// prototype, which a scene's house copy stands for.
// The map: its 512 x 512 cell table (GetCellAt reads it unchecked inside
// that layout: without one the executable faulted in every method that
// looks a cell up), empty but for a 4 x 4 block of real cells at the
// origin, where the prototypes stand (adopted: a CellClass pointer
// argument names one); elsewhere a lookup answers MapClass::InvalidCell
// on both sides. And one zone: a single level/passability entry, which
// GetLevelAndPassabilityIndex's clamp makes every cell's, and zone 1 in
// every movement zone's table (empty tables faulted the path finder's
// zone lookups). Set for each scene, the map's own put back when it ends.
void Install_Map(Scene & s)
{
	int constexpr cells = 0x200 * 0x200;
	int constexpr side = 4;
	static CellClass ** const table = new CellClass *[cells]();
	static std::vector<CellClass *> const block = [] {
		std::vector<CellClass *> made;
		for (short y = 0; y < side; ++y)
			for (short x = 0; x < side; ++x) {
				CellClass * const cell = Unlisted([] { return new CellClass(); });
				cell->MapCoords = CellStruct{x, y};
				made.push_back(cell);
			}
		return made;
	}();
	static CellLevelPassabilityStruct level{};
	static LevelAndPassabilityStruct2 level2{};
	static unsigned short zones[13][1] = {{1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}};
	level.ZoneArrayIndex = 0;
	std::fill(table, table + cells, nullptr);
	for (int i = 0; i < side * side; ++i) {
		table[(i / side) * 0x200 + i % side] = block[static_cast<std::size_t>(i)];
		s.Adopt<CellClass>(block[static_cast<std::size_t>(i)]);
	}
	s.Adopt<CellLevelPassabilityStruct>(&level);
	s.Adopt<LevelAndPassabilityStruct2>(&level2);

	MapClass & map = MapClass::Instance;
	CellClass ** const items = map.Cells.Items;
	int const capacity = map.Cells.Capacity;
	unsigned short * saved[13];
	std::copy(std::begin(map.MovementZones), std::end(map.MovementZones), saved);
	CellLevelPassabilityStruct * const levels = map.LevelAndPassability;
	int const count = map.ValidMapCellCount;
	LevelAndPassabilityStruct2 * const levels2 = map.LevelAndPassabilityStruct2pointer_70;
	RectangleStruct const rect = map.MapRect;
	map.Cells.Items = table;
	// A map 2 cells wide: the cell iterator (CellIteratorReset/Next) walks
	// six of the block's cells and ends at a null one inside the table.
	// Width 0 (none set) walked off the table's start: the conversion read
	// our heap there and faulted, the executable read zeros (12-08,
	// TiberiumClass::InitSpreadLogic).
	map.MapRect = RectangleStruct{0, 0, 2, 2};
	map.Cells.Capacity = cells;
	for (int i = 0; i < 13; ++i)
		map.MovementZones[i] = zones[i];
	map.LevelAndPassability = &level;
	map.ValidMapCellCount = 1;
	map.LevelAndPassabilityStruct2pointer_70 = &level2;
	s.On_End([&map, items, capacity, saved = std::to_array(saved), levels, count, levels2, rect] {
		map.MapRect = rect;
		map.Cells.Items = items;
		map.Cells.Capacity = capacity;
		std::copy(saved.begin(), saved.end(), map.MovementZones);
		map.LevelAndPassability = levels;
		map.ValidMapCellCount = count;
		map.LevelAndPassabilityStruct2pointer_70 = levels2;
	});
}

// The colour schemes the world has: eight made by the plain constructor
// (black, no LightConvert), kept in ColorScheme::Array, where GetRemapColour
// reads a house's scheme (an empty array faulted every remapped draw).
std::vector<ColorScheme *> const & Color_Schemes()
{
	static std::vector<ColorScheme *> const all = [] {
		std::vector<ColorScheme *> made;
		for (int i = 0; i < 8; ++i)
			made.push_back(new ColorScheme());
		return made;
	}();
	return all;
}

// The radar's surface (RadarClass +0x121C, 0x880A04) for the run: a
// 256 x 256 buffer surface. TechnoClass::RadarTrackingUpdate asks it its
// rectangle (slot 30) unchecked: without one the executable faulted in
// every UnitClass::Update. (RefreshCrd needs the radar's queued bits too,
// +0x1274, a raw block both sides would share: none is given.)
void Install_Radar_Surface(Scene & s)
{
	Pair<BSurface> const radar = s.Add<BSurface, XSurface, Surface>();
	if (!radar.Ours)
		return;
	Surface * const saved = RadarClass::Instance.unknown_121C;
	RadarClass::Instance.unknown_121C = radar.Ours;
	s.On_End([saved] { RadarClass::Instance.unknown_121C = saved; });
}

// The world's once-made objects, made before any scene looks at the
// globals' vectors (Scene's Keep_Vectors): each type joins its arrays when
// made, and one made inside a scene came after that look (12-08: the types
// suite's first case made the techno types in its first scene; the vectors
// they filled had no storage at the look, kept no restore, and kept the
// scene's copies the rebase put there, freed with the scene: run 1 copied
// garbage and faulted).
void Prepare_World()
{
	static bool const made = [] {
		(void)Prototype<RulesClass>();
		(void)Prototype<TacticalClass>();
		(void)Color_Schemes();
		(void)Prototype<BSurface>();
		(void)Prototype<ScenarioClass>();
		(void)Prototype<HouseClass>();
		(void)Tiberiums();
		Techno_Types();
		return true;
	}();
	(void)made;
}

void Install_World(Scene & s)
{
	Trace_Step("world: rules");
	s.Install(RulesClass::Instance);
	Trace_Step("world: tactical");
	s.Install(TacticalClass::Instance);
	Trace_Step("world: color schemes");
	for (ColorScheme * scheme : Color_Schemes())
		s.Adopt<ColorScheme>(scheme);
	Trace_Step("world: map");
	Install_Map(s);
	Trace_Step("world: radar");
	Install_Radar_Surface(s);
	Trace_Step("world: scenario");
	s.Install(ScenarioClass::Instance);
	s.Point(HouseClass::CurrentPlayer);
	Trace_Step("world: types");
	Tiberiums();
	Techno_Types();
	// Every type in AbstractTypeClass::Array, adopted as its kind: the
	// globals sync then names their images in every type array (which the
	// headers place), and a pointer argument to a type may name one.
	for (int i = 0; i < AbstractTypeClass::Array.Count; ++i) {
		AbstractTypeClass * const type = AbstractTypeClass::Array.Items[i];
		switch (type->WhatAmI()) {
		case AbstractType::BuildingType:
			s.Adopt<BuildingTypeClass, TechnoTypeClass, ObjectTypeClass, AbstractTypeClass>(static_cast<BuildingTypeClass *>(type));
			break;
		case AbstractType::UnitType:
			s.Adopt<UnitTypeClass, TechnoTypeClass, ObjectTypeClass, AbstractTypeClass>(static_cast<UnitTypeClass *>(type));
			break;
		case AbstractType::InfantryType:
			s.Adopt<InfantryTypeClass, TechnoTypeClass, ObjectTypeClass, AbstractTypeClass>(static_cast<InfantryTypeClass *>(type));
			break;
		case AbstractType::AircraftType:
			s.Adopt<AircraftTypeClass, TechnoTypeClass, ObjectTypeClass, AbstractTypeClass>(static_cast<AircraftTypeClass *>(type));
			break;
		case AbstractType::Tiberium:
			s.Adopt<TiberiumClass, AbstractTypeClass>(static_cast<TiberiumClass *>(type));
			break;
		case AbstractType::WeaponType:
			s.Adopt<WeaponTypeClass, AbstractTypeClass>(static_cast<WeaponTypeClass *>(type));
			break;
		case AbstractType::WarheadType:
			s.Adopt<WarheadTypeClass, AbstractTypeClass>(static_cast<WarheadTypeClass *>(type));
			break;
		case AbstractType::BulletType:
			s.Adopt<BulletTypeClass, ObjectTypeClass, AbstractTypeClass>(static_cast<BulletTypeClass *>(type));
			break;
		default:
			break;
		}
	}
	Trace_Step("world: tokens");
	// Each techno's planning token (TechnoClass::Init makes one): a copy
	// in the scene, which the techno's PlanningToken and the token's
	// OwnerUnit are rebased to (without one the executable got a poison
	// token and faulted in TryNextPlanningTokenNode and the token's
	// Destroy).
	for (TechnoClass * techno : s.Pairs.All<TechnoClass>())
		if (PlanningTokenClass * const token = techno->PlanningToken; token && !s.Copied(token))
			s.Add_From<PlanningTokenClass>(token);
}

// The rules' SpeakDelay (minutes) stays from 0 to 1000: the frames it makes
// go to GameOptionsClass::GetAnimSpeed, where a negative count (or one
// Ftol overflows) reads the executable's image far from the table, which
// the conversion holds only around it (Modelling, gameoptionsclass.cpp).
// RadApplicationDelay is never 0: FootClass::Update divides by it.
template<>
void Sanitize<RulesClass>(RulesClass & rules)
{
	if (rules.RadApplicationDelay == 0)
		rules.RadApplicationDelay = 16; // a divisor (FootClass::Update)
	double const delay = rules.SpeakDelay;
	if (!(delay >= 0.0 && delay <= 1000.0))
		rules.SpeakDelay = delay == delay ? std::fmod(std::fabs(delay), 1000.0) : 2.0;
	// AircraftClass::Good_Landing_Spot (0x418E20) searches LandingSearchRange
	// / 256 rings of 8 cells: a random range made millions of rings, which
	// the unoptimized conversion could not finish in the watchdog's 4 s
	// (12-09 night: Good_Landing_Spot and Mission_Move_Carryall timed out
	// and matched with 60 s). At most 256 rings.
	if (rules.LandingSearchRange > 0x10000)
		rules.LandingSearchRange %= 0x10001;
}

// The scenario's random generator walks its 250 words by Next1 and Next2,
// which Randomizer::Random (0x65C780) reads and writes the table by
// unchecked: random ones wrote its next number into other objects.
template<>
void Sanitize<ScenarioClass>(ScenarioClass & scenario)
{
	int constexpr words = static_cast<int>(sizeof scenario.Random.Table / sizeof scenario.Random.Table[0]);
	for (int * index : {&scenario.Random.Next1, &scenario.Random.Next2})
		if (*index < 0 || *index >= words)
			*index = static_cast<int>(static_cast<unsigned>(*index) % static_cast<unsigned>(words));
}

// The tactical view's selectables: at most 500 (AddSelectable writes
// TacticalSelectables[SelectableCount] once the count is not 500, so a
// random count wrote past the array, each side elsewhere: ours faulted in
// ObjectClass::DrawAgain, 12-09).
template<>
void Sanitize<TacticalClass>(TacticalClass & view)
{
	if (view.SelectableCount < 0 || view.SelectableCount > 500)
		view.SelectableCount = static_cast<int>(static_cast<unsigned>(view.SelectableCount) % 501u);
}

// A house's indexes into the type arrays name a type there or none (-1),
// and its planning path index one of its paths: the code reads them
// unchecked.
template<>
void Sanitize<HouseClass>(HouseClass & house)
{
	auto keep = [](int & index, int count) {
		if (index < -1 || index >= count)
			index = count > 0 ? static_cast<int>(static_cast<unsigned>(index) % static_cast<unsigned>(count)) : -1;
	};
	keep(house.ProducingBuildingTypeIndex, BuildingTypeClass::Array.Count);
	keep(house.ProducingUnitTypeIndex, UnitTypeClass::Array.Count);
	keep(house.ProducingInfantryTypeIndex, InfantryTypeClass::Array.Count);
	keep(house.ProducingAircraftTypeIndex, AircraftTypeClass::Array.Count);
	// the enemy: a house of the array or none (AI_Think reads
	// HouseClass::Array by it unchecked)
	keep(house.EnemyHouseIndex, HouseClass::Array.Count);
	// the AI difficulty: one of the rules' three (Become_Computer hands
	// 2 - it to AssignHandicap, which indexes Difficulties[3] unchecked;
	// Update indexes TeamDelays by it)
	keep(house.AIDifficulty, 3);
	if (house.AIDifficulty < 0)
		house.AIDifficulty = 0;
	// the planning path being edited: one of the twelve (0x502290 indexes
	// PlanningPaths with it unchecked)
	int constexpr paths = static_cast<int>(sizeof house.PlanningPaths / sizeof house.PlanningPaths[0]);
	if (house.SelectedPathIndex < 0 || house.SelectedPathIndex >= paths)
		house.SelectedPathIndex = static_cast<int>(static_cast<unsigned>(house.SelectedPathIndex) % paths);
	// the house colour: one of the world's schemes (GetRemapColour reads
	// ColorScheme::Array by it unchecked)
	keep(house.ColorSchemeIndex, ColorScheme::Array.Count);
	if (house.ColorSchemeIndex < 0)
		house.ColorSchemeIndex = 0;
	// its own index: one of the houses', and of a cell's 24 per-house
	// sensor counters, which Sensors_AddOfHouse / RemOfHouse index by it
	// unchecked (a random one counted down words of the executable's
	// globals past InvalidCell: 12-08, SensorArrayDeactivate)
	keep(house.ArrayIndex, std::min(HouseClass::Array.Count, 24));
	if (house.ArrayIndex < 0)
		house.ArrayIndex = 0;
}

// A mission object's missions: the current one among the 32, the
// suspended and queued ones too or none. GetMissionControl (0x5B3A00)
// indexes MissionControlClass::Array by the current one unchecked: a
// random one read far outside it (the conversion faulted in
// UnitClass::Mission_Repair, 12-08), and None (a prototype's, in limbo)
// the entry before it, each side its own memory (AircraftClass::Scatter
// read the executable's scatter flag set there). An object on the map
// always has a mission: None becomes Guard.
void Sanitize_Mission(MissionClass & object)
{
	unsigned constexpr count = static_cast<unsigned>(MissionControlClass::Count);
	if (object.CurrentMission == Mission::None)
		object.CurrentMission = Mission::Guard;
	for (Mission * mission : {&object.CurrentMission, &object.SuspendedMission, &object.QueuedMission}) {
		int const value = static_cast<int>(*mission);
		if (value < -1 || value >= MissionControlClass::Count)
			*mission = static_cast<Mission>(static_cast<unsigned>(value) % count);
	}
}

// A techno type's SpeedType is one of the eight the ground costs have a
// column for (GroundType::Cost[8], read unchecked by CellClass::
// IsClearToMove). Its ArrayIndex stays small: the houses' counters
// (OwnedBuildingTypes ...) take it unchecked and grow to it (a random one
// had the executable allocate 750 MB, where ours failed: 12-08,
// BuildingTypeClass::SpawnAtMapCoords).
template<class T>
void Sanitize_Techno(T & type)
{
	if (type.SpeedType < 0 || type.SpeedType > 7)
		type.SpeedType = static_cast<int>(static_cast<unsigned>(type.SpeedType) % 8u);
	if (type.ArrayIndex < 0 || type.ArrayIndex > 63)
		type.ArrayIndex = static_cast<int>(static_cast<unsigned>(type.ArrayIndex) % 64u);
}

// A building type's foundation is one the parser lists (0 to 21): the
// size tables (0x8192B8, 0x819310) are read unchecked.
template<>
void Sanitize<BuildingTypeClass>(BuildingTypeClass & type)
{
	Sanitize_Techno(type);
	int const shape = static_cast<int>(type.Shape);
	if (shape < 0 || shape > static_cast<int>(Foundation::_0x0))
		type.Shape = static_cast<Foundation>(static_cast<unsigned>(shape) % 22u);
}

// A building's placed upgrades: GetWeapon walks Upgrades[3] by the count
// unchecked in the executable (the conversion stops at the three,
// Modelling). Its firing occupant is checked only against the count:
// a negative index reads before Occupants' items.
// A techno's current weapon: one of its type's 18 (GetWeapon, slot 254,
// indexes Weapon[] by it unchecked: a random one read past the array, each
// side its own memory, and the conversion faulted in ReceiveDamage's
// Suicide test after the cases before had left other words there, 12-09
// InfantryClass::IronCurtain run 255).
void Sanitize_Weapon(TechnoClass & techno)
{
	int constexpr weapons = TechnoTypeClass::MaxWeapons;
	if (techno.CurrentWeaponNumber < 0 || techno.CurrentWeaponNumber >= weapons)
		techno.CurrentWeaponNumber = static_cast<int>(static_cast<unsigned>(techno.CurrentWeaponNumber) % weapons);
	// A gattling stage's weapons are the pair 2 * stage and 2 * stage + 1
	// (GattlingRateDown asks GetWeapon(stage * 2) unchecked: stage 58 read
	// past the array, 12-09).
	if (techno.CurrentGattlingStage < 0 || techno.CurrentGattlingStage >= weapons / 2)
		techno.CurrentGattlingStage = static_cast<int>(static_cast<unsigned>(techno.CurrentGattlingStage) % (weapons / 2));
}

template<>
void Sanitize<BuildingClass>(BuildingClass & building)
{
	Sanitize_Mission(building);
	Sanitize_Weapon(building);
	if (building.UpgradeLevel > 3)
		building.UpgradeLevel = static_cast<unsigned char>(building.UpgradeLevel % 4u);
	if (building.FiringOccupantIndex < 0)
		building.FiringOccupantIndex = static_cast<int>(static_cast<unsigned>(building.FiringOccupantIndex) % 8u);
	// The state animation: none (-1) or one of the type's six frame sets
	// (BuildingAnimFrame[6], indexed by the state unchecked: a random one
	// read each side's own memory in UpdateAnimations, 12-08).
	for (int * state : {&building.BState, &building.QueueBState})
		if (*state < -1 || *state > 5)
			*state = static_cast<int>(static_cast<unsigned>(*state) % 6u);
}

// A foot object's planning path: one of the current player's 12 or none
// (-1). FootClass::UpdatePosition reads PlanningPaths by it unchecked: a
// random one read each side's own word past the array (12-09: the
// conversion faulted in WaypointPathClass::GetWaypoint, UnitClass run 298).
void Sanitize_Foot(FootClass & foot)
{
	Sanitize_Mission(foot);
	Sanitize_Weapon(foot);
	int constexpr paths = static_cast<int>(sizeof HouseClass::PlanningPaths / sizeof HouseClass::PlanningPaths[0]);
	if (foot.PlanningPathIdx < -1 || foot.PlanningPathIdx >= paths)
		foot.PlanningPathIdx = static_cast<int>(static_cast<unsigned>(foot.PlanningPathIdx) % paths);
}

// A locomotor holds a reference for the foot it moves: RefCount 1 at
// least. The executable takes and lets go of interfaces on it (FootClass::
// SetDestination's IPersist pointer, 0x45AEA0 ... 0x4D966D), which the
// conversion asks of the locomotor itself; from a random count of 0 that
// pair deleted the executable's locomotor alone (12-09: Mission_Hunt run
// 222, the fly locomotor's LinkedTo cleared by its destructor), a count the
// game never has.
// Owner and LinkedTo name the foot it moves (Link_To_Object): a random one
// of another kind (a building) had each side read its own layout's byte
// through it (WalkLocomotionClass::Is_Ok_To_End reads LinkedTo's
// IsAttackedByLocomotor, +0x6AD, unchecked: 12-09 InfantryClass::
// Mission_Move run 233 ended a piggyback on one side only). One that is no
// foot becomes the other if that one is, else none.
void Sanitize_Locomotor(LocomotionClass & locomotor)
{
	if (locomotor.RefCount < 1)
		locomotor.RefCount = 1 + static_cast<int>(static_cast<unsigned>(locomotor.RefCount) % 4);
	auto const foot = [](ObjectClass * object) {
		return object != nullptr && reinterpret_cast<std::uintptr_t>(object) != ~std::uintptr_t{0}
			&& dynamic_cast<FootClass *>(object) != nullptr;
	};
	if (!foot(locomotor.LinkedTo))
		locomotor.LinkedTo = foot(locomotor.Owner) ? locomotor.Owner : nullptr;
	if (!foot(locomotor.Owner))
		locomotor.Owner = locomotor.LinkedTo;
}

template<>
void Sanitize<TeleportLocomotionClass>(TeleportLocomotionClass & locomotor)
{
	Sanitize_Locomotor(locomotor);
}

template<>
void Sanitize<WalkLocomotionClass>(WalkLocomotionClass & locomotor)
{
	Sanitize_Locomotor(locomotor);
}

template<>
void Sanitize<FlyLocomotionClass>(FlyLocomotionClass & locomotor)
{
	Sanitize_Locomotor(locomotor);
}

template<>
void Sanitize<UnitClass>(UnitClass & unit)
{
	Sanitize_Foot(unit);
}

template<>
void Sanitize<InfantryClass>(InfantryClass & soldier)
{
	Sanitize_Foot(soldier);
}

template<>
void Sanitize<AircraftClass>(AircraftClass & plane)
{
	Sanitize_Foot(plane);
}

template<>
void Sanitize<UnitTypeClass>(UnitTypeClass & type)
{
	Sanitize_Techno(type);
}

template<>
void Sanitize<InfantryTypeClass>(InfantryTypeClass & type)
{
	Sanitize_Techno(type);
}

template<>
void Sanitize<AircraftTypeClass>(AircraftTypeClass & type)
{
	Sanitize_Techno(type);
}

// A type class's prototype: the first of its kind the world made, which
// each run copies (the copy is in no array; the original is adopted with
// the others).
template<>
BuildingTypeClass * Prototype<BuildingTypeClass>()
{
	Techno_Types();
	return BuildingTypeClass::Array.Count > 0 ? BuildingTypeClass::Array.Items[0] : nullptr;
}

template<>
UnitTypeClass * Prototype<UnitTypeClass>()
{
	Techno_Types();
	return UnitTypeClass::Array.Count > 0 ? UnitTypeClass::Array.Items[0] : nullptr;
}

template<>
InfantryTypeClass * Prototype<InfantryTypeClass>()
{
	Techno_Types();
	return InfantryTypeClass::Array.Count > 0 ? InfantryTypeClass::Array.Items[0] : nullptr;
}

template<>
AircraftTypeClass * Prototype<AircraftTypeClass>()
{
	Techno_Types();
	return AircraftTypeClass::Array.Count > 0 ? AircraftTypeClass::Array.Items[0] : nullptr;
}

template<>
TiberiumClass * Prototype<TiberiumClass>()
{
	return Tiberiums().front();
}

template<>
HouseTypeClass * Prototype<HouseTypeClass>()
{
	static HouseTypeClass * const prototype = new HouseTypeClass();
	return prototype;
}

template<>
HouseClass * Prototype<HouseClass>()
{
	static HouseClass * const prototype = [] {
		HouseClass * house = new HouseClass();
		house->Type = Prototype<HouseTypeClass>();
		return house;
	}();
	return prototype;
}

// The tactical view: made once (its constructor makes it Instance, put
// back to none); each scene installs a copy.
template<>
BSurface * Prototype<BSurface>()
{
	static BSurface * const prototype = new BSurface(256, 256);
	return prototype;
}

template<>
TacticalClass * Prototype<TacticalClass>()
{
	static TacticalClass * const prototype = [] {
		TacticalClass * const saved = TacticalClass::Instance;
		TacticalClass * const view = Unlisted([] { return new TacticalClass(); });
		TacticalClass::Instance = saved;
		return view;
	}();
	return prototype;
}

HouseClass * Builder_House()
{
	static HouseClass * const house = Unlisted([] {
		HouseClass * made = new HouseClass();
		made->Type = Prototype<HouseTypeClass>();
		return made;
	});
	return house;
}

// The locomotors' classes in our class registry, as WinMain registers
// them (src/game/winmain.cpp; only in our registry, never the system's,
// so the executable's CoCreateInstance never makes one of ours): a
// foot's constructor asks for its type's Locomotor
// (LocomotionClass::CreateInstance) and raises a ComError without one.
void Register_Locomotors()
{
	static bool const done = [] {
		Platform_RegisterComClass({0x4A582741u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, &TClassFactory<DriveLocomotionClass>::Create_Instance);
		Platform_RegisterComClass({0x92612C46u, 0xF71F, 0x11D1, {0xAC, 0x9F, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, &TClassFactory<JumpjetLocomotionClass>::Create_Instance);
		Platform_RegisterComClass({0x4A582742u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, &TClassFactory<HoverLocomotionClass>::Create_Instance);
		Platform_RegisterComClass({0xB7B49766u, 0xE576, 0x11D3, {0x9B, 0xD9, 0x00, 0x10, 0x4B, 0x97, 0x2F, 0xE8}}, &TClassFactory<RocketLocomotionClass>::Create_Instance);
		Platform_RegisterComClass({0x4A582743u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, &TClassFactory<TunnelLocomotionClass>::Create_Instance);
		Platform_RegisterComClass({0x4A582744u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, &TClassFactory<WalkLocomotionClass>::Create_Instance);
		Platform_RegisterComClass({0x4A582745u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, &TClassFactory<DropPodLocomotionClass>::Create_Instance);
		Platform_RegisterComClass({0x4A582746u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, &TClassFactory<FlyLocomotionClass>::Create_Instance);
		Platform_RegisterComClass({0x4A582747u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, &TClassFactory<TeleportLocomotionClass>::Create_Instance);
		Platform_RegisterComClass({0x55D141B8u, 0xDB94, 0x11D1, {0xAC, 0x98, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, &TClassFactory<MechLocomotionClass>::Create_Instance);
		Platform_RegisterComClass({0x2BEA74E1u, 0x7CCA, 0x11D3, {0xBE, 0x14, 0x00, 0x10, 0x4B, 0x62, 0xA1, 0x6C}}, &TClassFactory<ShipLocomotionClass>::Create_Instance);
		return true;
	}();
	(void)done;
}

template<>
FactoryClass * Prototype<FactoryClass>()
{
	static FactoryClass * const prototype = [] {
		HouseClass * const owner = Prototype<HouseClass>();
		FactoryClass * const factory = Unlisted([] { return new FactoryClass(); });
		factory->Owner = owner;
		// in production: a vehicle (a scene with the factory has one)
		factory->Object = Prototype<UnitClass>();
		return factory;
	}();
	return prototype;
}

template<>
BuildingClass * Prototype<BuildingClass>()
{
	static BuildingClass * const prototype = [] {
		HouseClass * const owner = Prototype<HouseClass>();
		BuildingTypeClass * const type = Prototype<BuildingTypeClass>();
		HouseClass * const builder = Builder_House();
		BuildingClass * const building = Unlisted([&] { return new BuildingClass(type, builder); });
		building->Owner = owner;
		return building;
	}();
	return prototype;
}

template<>
UnitClass * Prototype<UnitClass>()
{
	static UnitClass * const prototype = [] {
		Register_Locomotors();
		HouseClass * const owner = Prototype<HouseClass>();
		UnitTypeClass * const type = Prototype<UnitTypeClass>();
		HouseClass * const builder = Builder_House();
		UnitClass * const unit = Unlisted([&] { return new UnitClass(type, builder); });
		unit->Owner = owner;
		return unit;
	}();
	return prototype;
}

// Runs a constructor with the rules prototype as RulesClass::Instance
// (a scene installs a copy; outside one there are none):
// AircraftClass::Init reads the rules' flight level.
template<class Make>
auto With_Rules(Make make)
{
	RulesClass * const saved = RulesClass::Instance;
	RulesClass::Instance = Prototype<RulesClass>();
	auto made = make();
	RulesClass::Instance = saved;
	return made;
}

template<>
InfantryClass * Prototype<InfantryClass>()
{
	static InfantryClass * const prototype = [] {
		Register_Locomotors();
		HouseClass * const owner = Prototype<HouseClass>();
		InfantryTypeClass * const type = Prototype<InfantryTypeClass>();
		HouseClass * const builder = Builder_House();
		InfantryClass * const soldier = Unlisted([&] { return With_Rules([&] { return new InfantryClass(type, builder); }); });
		soldier->Owner = owner;
		return soldier;
	}();
	return prototype;
}

template<>
AircraftClass * Prototype<AircraftClass>()
{
	static AircraftClass * const prototype = [] {
		Register_Locomotors();
		HouseClass * const owner = Prototype<HouseClass>();
		AircraftTypeClass * const type = Prototype<AircraftTypeClass>();
		HouseClass * const builder = Builder_House();
		AircraftClass * const plane = Unlisted([&] { return With_Rules([&] { return new AircraftClass(type, builder); }); });
		plane->Owner = owner;
		return plane;
	}();
	return prototype;
}

// Each foot prototype's locomotor (its type's Locomotor: the vehicle's
// Teleport, the soldier's Walk, the aircraft's Fly): in the scene, the
// foot's Locomotor names the copy, and the copy's LinkedTo the first foot
// of that class.
template<>
TeleportLocomotionClass * Prototype<TeleportLocomotionClass>()
{
	UnitClass * const unit = Prototype<UnitClass>();
	return unit ? dynamic_cast<TeleportLocomotionClass *>(unit->Locomotor) : nullptr;
}

template<>
WalkLocomotionClass * Prototype<WalkLocomotionClass>()
{
	InfantryClass * const soldier = Prototype<InfantryClass>();
	return soldier ? dynamic_cast<WalkLocomotionClass *>(soldier->Locomotor) : nullptr;
}

template<>
FlyLocomotionClass * Prototype<FlyLocomotionClass>()
{
	AircraftClass * const plane = Prototype<AircraftClass>();
	return plane ? dynamic_cast<FlyLocomotionClass *>(plane->Locomotor) : nullptr;
}

} // namespace Match
