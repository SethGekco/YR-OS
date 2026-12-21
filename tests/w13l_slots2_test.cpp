// A building's construction options, a harvester's ore search, the bomb
// list, the font's default glyph, coordinate subtraction and vector
// members (wave 13b, lower range).
// VERIFIES 0x437160 (CoordStruct::operator-)
// VERIFIES 0x434700 (BitFont::MakeDefaultGlyph)
// VERIFIES 0x4349B0 (BitFont::GetCharacterWidth)
// VERIFIES 0x4456D0 (BuildingClass::UpdateConstructionOptions)
// VERIFIES 0x4DCE80 (FootClass::IsHarvestableCell)
// VERIFIES 0x4DD0A0 (FootClass::ScanForTiberium)
// VERIFIES 0x438BF0 (BombListClass::Update)
// VERIFIES 0x439110 (BombListClass::Clear)
// VERIFIES 0x477B60 (VectorClass<int>::VectorClass(VectorClass<int> const &))
// VERIFIES 0x477DB0 (DynamicVectorClass<int>::DynamicVectorClass(int, int *))
// VERIFIES 0x524F20 (DynamicVectorClass<AnimTypeClass const *>::operator=)
// VERIFIES 0x525680 (VectorClass<AnimTypeClass const *>::VectorClass(int, ...))
// VERIFIES 0x525060 (VectorClass<AnimTypeClass const *>::operator=)
// VERIFIES 0x525250 (DynamicVectorClass<AnimTypeClass const *>::DynamicVectorClass(int, ...))
// VERIFIES 0x5255F0 (TypeList<AnimTypeClass const *> copy constructor)
// VERIFIES 0x5253B0 (DynamicVectorClass<AnimTypeClass const *>::AddItem)
// VERIFIES 0x466080 (VectorClass<CoordStruct>::~VectorClass)
// VERIFIES 0x465E10 (VectorClass<CoordStruct>::operator==)
// VERIFIES 0x465E70 (VectorClass<CoordStruct>::SetCapacity)
// VERIFIES 0x465F50 (VectorClass<CoordStruct>::Clear)
// VERIFIES 0x465F80 (VectorClass<CoordStruct>::FindItemIndex)
// VERIFIES 0x465FD0 (VectorClass<CoordStruct>::GetItemIndex)
// VERIFIES 0x465DE0 (VectorClass<CoordStruct>::GetItem)
//
// Expected values by hand from the disassembly. The ore search's ring
// order (top row, bottom row, left column, right column, -ring .. ring) is
// what decides between equal values; the cases below are laid out so each
// answer follows from that order alone.
#include "w12n_common.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "animtype/animtypeclass.h"
#include "bitfont/bitfont.h"
#include "bomb/bombclass.h"
#include "bomb/bomblistclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/library.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "types/tiberiumclass.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

void TestCoordinates()
{
	CoordStruct const a{1000, -20, 7};
	CoordStruct const b{300, 50, -9};
	CoordStruct const d = a - b;
	Check("coords: a - b, each component", d.X == 700 && d.Y == -70 && d.Z == 16);
}

void TestFont()
{
	// A font of 3 rows of 2 bytes, glyphs of 1 + 6 bytes; 'X' is glyph 2,
	// 'A' glyph 1.
	static unsigned short symbols[0x10000];
	symbols[0x58] = 2;
	symbols[0x41] = 1;
	static unsigned char bitmaps[14] = {
		5, 1, 2, 3, 4, 5, 6,        // 'A'
		7, 0x0F, 0xF0, 0x00, 0xFF, 0x81, 0x7E, // 'X'
	};
	BitFont::InternalData data{};
	data.Stride = 2;
	data.FontHeight = 3;
	data.SymbolDataSize = 7;
	data.SymbolTable = symbols;
	data.Bitmaps = bitmaps;

	BitFont font;
	Check("width: no font, 0", font.GetCharacterWidth(u'A') == 0);
	font.MakeDefaultGlyph();
	Check("default glyph: no font, nothing made", font.DefaultGlyph == nullptr);

	font.InternalPTR = &data;
	Check("width: the glyph's first byte", font.GetCharacterWidth(u'A') == 5 && font.GetCharacterWidth(u'X') == 7);
	Check("width: no glyph, 0", font.GetCharacterWidth(u'B') == 0);

	font.MakeDefaultGlyph();
	unsigned char const * glyph = font.DefaultGlyph;
	Check("default glyph: X's width, the rows inverted", glyph != nullptr && glyph[0] == 7 && glyph[1] == 0xF0
		&& glyph[2] == 0x0F && glyph[3] == 0xFF && glyph[4] == 0x00 && glyph[5] == 0x7E && glyph[6] == 0x81);
	std::free(font.DefaultGlyph);

	// Without an 'X' the block is made and left as it is.
	symbols[0x58] = 0;
	font.DefaultGlyph = nullptr;
	font.MakeDefaultGlyph();
	Check("default glyph: no X, a block all the same", font.DefaultGlyph != nullptr);
	std::free(font.DefaultGlyph);
	font.DefaultGlyph = nullptr;
	font.InternalPTR = nullptr;
}

void TestConstructionOptions()
{
	int const oldMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 5; // a skirmish
	int const oldInit = Unsorted::ScenarioInit;
	Unsorted::ScenarioInit = 1; // no EVA for the new cameos

	// The sidebar shows already: the map's Activate (TabClass's, then
	// SidebarClass's, converted in wave 14b) that AddCameo calls with 1
	// changes nothing.
	bool const oldActive = TabClass::Instance.IsSidebarActive;
	TabClass::Instance.IsSidebarActive = true;
	GadgetClass * const oldButtons = DisplayClass::Buttons;

	// A computer player (CanBuild answers Buildable before the
	// prerequisites) whose country any type allows.
	static HouseTypeClass country;
	static HouseClass player;
	player.Type = &country;
	player.IsHumanPlayer = false;
	HouseClass * const oldPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;

	// The strip sorts its cameos by name (the constructor's empty string
	// is not set by these bare types).
	auto const open = [](TechnoTypeClass & type) {
		type.RequiredHouses = 0xFFFFFFFFu;
		type.TechLevel = 1;
		type.UIName = u"";
	};
	static InfantryTypeClass gi;
	static InfantryTypeClass dog;
	static InfantryTypeClass engineer;
	open(gi);
	open(dog);
	dog.Unbuildable = true;
	open(engineer);
	InfantryTypeClass * infantry[3] = {&gi, &dog, &engineer};
	static UnitTypeClass tank;
	open(tank);
	UnitTypeClass * units[1] = {&tank};
	static AircraftTypeClass harrier;
	static AircraftTypeClass rocketeer;
	open(harrier);
	harrier.TechLevel = 2; // above the house's 1
	open(rocketeer);
	AircraftTypeClass * aircraft[2] = {&harrier, &rocketeer};

	InfantryTypeClass::Array.Items = infantry;
	InfantryTypeClass::Array.Count = 3;
	UnitTypeClass::Array.Items = units;
	UnitTypeClass::Array.Count = 1;
	AircraftTypeClass::Array.Items = aircraft;
	AircraftTypeClass::Array.Count = 2;

	StripClass & soldiers = TabClass::Instance.Tabs[2];
	StripClass & vehicles = TabClass::Instance.Tabs[3];
	int const soldiersBefore = soldiers.CameoCount;
	int const vehiclesBefore = vehicles.CameoCount;
	auto const has = [](StripClass const & strip, AbstractType kind, int index) {
		for (int i = 0; i < strip.CameoCount; ++i) {
			if (strip.Cameos[i].ItemType == kind && strip.Cameos[i].ItemIndex == index) {
				return true;
			}
		}
		return false;
	};

	BuildingTypeClass barracksType;
	barracksType.Factory = AbstractType::InfantryType;
	FakeBuilding barracks;
	barracks.Type = &barracksType;
	barracks.Owner = &player;
	barracks.InLimbo = false;
	barracks.DiscoveredByCurrentPlayer = true;
	barracks.HasPower = true;

	// Each gate alone keeps the strip as it is.
	barracks.Owner = nullptr;
	barracks.BuildingClass::UpdateConstructionOptions();
	barracks.Owner = &player;
	barracks.InLimbo = true;
	barracks.BuildingClass::UpdateConstructionOptions();
	barracks.InLimbo = false;
	barracks.DiscoveredByCurrentPlayer = false;
	barracks.BuildingClass::UpdateConstructionOptions();
	barracks.DiscoveredByCurrentPlayer = true;
	barracks.HasPower = false;
	barracks.BuildingClass::UpdateConstructionOptions();
	barracks.HasPower = true;
	Check("gates: another owner, in limbo, undiscovered or unpowered: no cameo",
		soldiers.CameoCount == soldiersBefore);

	barracks.BuildingClass::UpdateConstructionOptions();
	Check("barracks: the buildable infantry, by index", soldiers.CameoCount == soldiersBefore + 2
		&& has(soldiers, AbstractType::InfantryType, 0) && has(soldiers, AbstractType::InfantryType, 2)
		&& !has(soldiers, AbstractType::InfantryType, 1));

	BuildingTypeClass factoryType;
	factoryType.Factory = AbstractType::UnitType;
	barracks.Type = &factoryType;
	barracks.BuildingClass::UpdateConstructionOptions();
	Check("war factory: the vehicle", vehicles.CameoCount == vehiclesBefore + 1 && has(vehicles, AbstractType::UnitType, 0));

	BuildingTypeClass padType;
	padType.Factory = AbstractType::AircraftType;
	barracks.Type = &padType;
	barracks.BuildingClass::UpdateConstructionOptions();
	Check("air pad: only the aircraft within the tech level", vehicles.CameoCount == vehiclesBefore + 2
		&& has(vehicles, AbstractType::AircraftType, 1) && !has(vehicles, AbstractType::AircraftType, 0));

	BuildingTypeClass plainType; // makes nothing
	barracks.Type = &plainType;
	int const soldiersNow = soldiers.CameoCount;
	int const vehiclesNow = vehicles.CameoCount;
	barracks.BuildingClass::UpdateConstructionOptions();
	Check("no factory: nothing", soldiers.CameoCount == soldiersNow && vehicles.CameoCount == vehiclesNow);

	soldiers.CameoCount = soldiersBefore;
	vehicles.CameoCount = vehiclesBefore;
	InfantryTypeClass::Array.Items = nullptr;
	InfantryTypeClass::Array.Count = 0;
	UnitTypeClass::Array.Items = nullptr;
	UnitTypeClass::Array.Count = 0;
	AircraftTypeClass::Array.Items = nullptr;
	AircraftTypeClass::Array.Count = 0;
	barracks.Type = nullptr;
	barracks.Owner = nullptr;
	Check("the sidebar left as it was", TabClass::Instance.IsSidebarActive && DisplayClass::Buttons == oldButtons);
	TabClass::Instance.IsSidebarActive = oldActive;
	HouseClass::CurrentPlayer = oldPlayer;
	Unsorted::ScenarioInit = oldInit;
	SessionClass::Instance.GameMode = oldMode;
}

// A harvester that finds every cell free but one.
struct Harvester : Vehicle
{
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override
	{
		++Asked;
		LastFacing = static_cast<int>(facing);
		LastLevel = level;
		LastSource = source;
		LastAlt = alt;
		return destination == Blocked ? 2 : 0;
	}
	CellClass * Blocked = nullptr;
	mutable int Asked = 0;
	mutable int LastFacing = 0;
	mutable int LastLevel = 0;
	mutable CellClass * LastSource = reinterpret_cast<CellClass *>(1);
	mutable bool LastAlt = false;
};

void TestOreSearch()
{
	World & w = *world;
	w.Reset();
	int const oldMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 5; // no shroud test

	// Overlay 1 is ore worth 7 a unit.
	static OverlayTypeClass overlays[2];
	for (int i = 0; i < 2; ++i) {
		overlays[i].ArrayIndex = i;
		OverlayTypeClass::Array.AddItem(&overlays[i]);
	}
	overlays[1].Tiberium = true;
	static TiberiumClass ore;
	ore.ArrayIndex = 0;
	ore.Image = &overlays[1];
	ore.NumImages = 1;
	ore.Value = 7;
	TiberiumClass * ores[1] = {&ore};
	TiberiumClass ** const oldOres = TiberiumClass::Array.Items;
	int const oldOreCount = TiberiumClass::Array.Count;
	TiberiumClass::Array.Items = ores;
	TiberiumClass::Array.Count = 1;
	// Ore of `units` units on a cell.
	auto const seed = [&](int x, int y, int units) {
		CellClass & cell = w.At(x, y);
		cell.Land = LandType::Tiberium;
		cell.OverlayTypeIndex = 1;
		cell.OverlayData = static_cast<unsigned char>(units - 1);
	};

	static UnitTypeClass type;
	type.MovementZone = -1; // every zone reaches every other
	Harvester miner;
	miner.Type = &type;
	Place(miner, Centre(5, 5));
	LentLocomotor lent(miner); // the scan asks its destination
	CellStruct const none = Jumpjet_NoCell;
	auto const scan = [&](int range) {
		CellStruct found{-7, -7};
		CellStruct const * const answer = miner.FootClass::ScanForTiberium(&found, range, 99);
		return answer == &found ? found : CellStruct{-9, -9};
	};
	auto const is = [](CellStruct const & cell, int x, int y) { return cell.X == x && cell.Y == y; };

	CellStruct got = scan(4);
	Check("no ore: the no-cell answer", is(got, none.X, none.Y));

	// The foot's own cell, even when the slot would refuse it.
	seed(5, 5, 1);
	miner.Blocked = &w.At(5, 5);
	miner.Asked = 0;
	got = scan(4);
	Check("own cell of ore: that cell, nothing asked", is(got, 5, 5) && miner.Asked == 0);
	w.Reset();
	miner.Blocked = nullptr;

	// The richest cell of the first ring with ore wins.
	seed(4, 4, 1); // 7
	seed(6, 5, 3); // 21
	seed(7, 5, 9); // ring 2, 63
	got = scan(4);
	Check("ring 1: the richest", is(got, 6, 5));
	Check("the slot asked with no facing, level -1, no source, alt", miner.LastFacing == -1 && miner.LastLevel == -1
		&& miner.LastSource == nullptr && miner.LastAlt);

	// Equal values: the first in the walk. (5, 4) is on the top row with
	// i = 0; (6, 6) on the bottom row with i = 1.
	w.Reset();
	seed(6, 6, 2);
	seed(5, 4, 2);
	got = scan(4);
	Check("equal values: the top row's first", is(got, 5, 4));
	// The corner (4, 4) comes before both (top row, i = -1).
	seed(4, 4, 2);
	got = scan(4);
	Check("equal values: the corner first", is(got, 4, 4));
	// A blocked cell is passed over.
	miner.Blocked = &w.At(4, 4);
	got = scan(4);
	Check("a blocked cell is not taken", is(got, 5, 4));
	miner.Blocked = nullptr;

	// Ring 2 only when ring 1 has nothing; `range` excludes its ring.
	w.Reset();
	seed(7, 5, 2);
	got = scan(3);
	Check("ring 2 when ring 1 is bare", is(got, 7, 5));
	got = scan(2);
	Check("range 2: ring 1 only, nothing", is(got, none.X, none.Y));
	got = scan(1);
	Check("range 1: no ring at all", is(got, none.X, none.Y));
	// Ore that is not on Tiberium land is not taken.
	w.At(7, 5).Land = LandType::Clear;
	got = scan(3);
	Check("ore value on other land: not taken", is(got, none.X, none.Y));

	// The test alone.
	w.Reset();
	seed(6, 5, 1);
	CellStruct cell{6, 5};
	Check("harvestable: ore, free", miner.FootClass::IsHarvestableCell(&cell));
	miner.Blocked = &w.At(6, 5);
	Check("harvestable: not when the slot answers", !miner.FootClass::IsHarvestableCell(&cell));
	miner.Blocked = nullptr;
	CellStruct bare{6, 6};
	Check("harvestable: not bare ground", !miner.FootClass::IsHarvestableCell(&bare));

	w.Reset();
	miner.Type = nullptr;
	OverlayTypeClass::Array.Clear();
	TiberiumClass::Array.Items = oldOres;
	TiberiumClass::Array.Count = oldOreCount;
	SessionClass::Instance.GameMode = oldMode;
}

void TestBombList()
{
	int const oldMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 5;
	static HouseTypeClass country;
	static HouseClass player;
	static HouseClass enemy;
	player.Type = &country;
	enemy.Type = &country;
	HouseClass * const oldPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;

	BombListClass list;
	list.UpdateDelay = 100;

	FakeObject held(AbstractType::Building);
	held.InLimbo = true;
	FakeObject seen(AbstractType::Building);
	seen.InLimbo = false;
	seen.Location = CoordStruct{1000, 1000, 0};
	FakeObject far(AbstractType::Unit);
	far.InLimbo = false;
	far.Location = CoordStruct{5000, 1000, 0};

	BombClass * gone = new BombClass; // no target: deleted
	BombClass held_bomb;
	held_bomb.Target = &held;
	held_bomb.TickSound = 3;
	held_bomb.ShouldPlayTickingSound = 1;
	held_bomb.OwnerHouse = &enemy;
	static int dummyType = 0;
	held_bomb.Audio.EventType = reinterpret_cast<AudioEventClassTag *>(&dummyType);
	BombClass quiet; // no ticking sound
	quiet.Target = &seen;
	quiet.TickSound = -1;
	quiet.OwnerHouse = &enemy;
	BombClass ticking;
	ticking.Target = &far;
	ticking.TickSound = 4;
	ticking.ShouldPlayTickingSound = 0;
	ticking.OwnerHouse = &player;

	list.Bombs.AddItem(nullptr);
	list.Bombs.AddItem(gone);
	list.Bombs.AddItem(&held_bomb);
	list.Bombs.AddItem(&quiet);
	list.Bombs.AddItem(nullptr);
	list.Bombs.AddItem(&ticking);

	list.Update();
	Check("update: the empty slots and the bomb without a target leave, the order kept", list.Bombs.Count == 3
		&& list.Bombs.Items[0] == &held_bomb && list.Bombs.Items[1] == &quiet && list.Bombs.Items[2] == &ticking);
	Check("update: a target in limbo stops the ticking, to start again", held_bomb.Audio.EventType == nullptr
		&& held_bomb.ShouldPlayTickingSound == 0);
	Check("update: a target on the map starts it", ticking.ShouldPlayTickingSound == 1);
	Check("update: no sound, untouched", quiet.ShouldPlayTickingSound == 0);
	Check("update: the delay counts down, no sight pass", list.UpdateDelay == 99 && !seen.BombVisible && !far.BombVisible);
	list.Update();
	Check("update: started, kept up to date", ticking.ShouldPlayTickingSound == 1 && list.UpdateDelay == 98);

	// The sight pass: the player's own bomb is seen; another's when a
	// detector of the player's is less than its BombSight cells away.
	static InfantryTypeClass dogType;
	dogType.BombSight = 2; // 512 leptons
	FakeTechno dog(AbstractType::Infantry);
	dog.TypePtr = &dogType;
	dog.Owner = &player;
	dog.Location = CoordStruct{1000 + 300, 1000 + 400, 0}; // 500 from `seen`
	FakeTechno spy(AbstractType::Infantry);
	spy.TypePtr = &dogType;
	spy.Owner = &enemy;
	spy.Location = CoordStruct{1000, 1000, 0};
	list.Detectors.AddItem(&spy);
	list.Detectors.AddItem(&dog);
	held.BombVisible = true;
	held.NeedsRedraw = false;
	seen.NeedsRedraw = false;
	far.NeedsRedraw = false;
	list.UpdateDelay = 0;
	list.Update();
	Check("sight: the delay starts again at 45", list.UpdateDelay == 45);
	Check("sight: the player's own bomb", far.BombVisible && far.NeedsRedraw);
	Check("sight: within the player's detector's range (500 < 512)", seen.BombVisible && seen.NeedsRedraw);
	Check("sight: out of every range, the flag cleared and redrawn", !held.BombVisible && held.NeedsRedraw);

	// 512 is not less than 512.
	dog.Location = CoordStruct{1000, 1000 + 512, 0};
	seen.NeedsRedraw = false;
	list.UpdateDelay = 0;
	list.Update();
	Check("sight: at exactly the range, not seen", !seen.BombVisible && seen.NeedsRedraw);
	// The distance counts the height.
	dog.Location = CoordStruct{1000, 1000 + 400, 300}; // 500
	seen.NeedsRedraw = false;
	list.UpdateDelay = 0;
	list.Update();
	Check("sight: the height counts", seen.BombVisible && seen.NeedsRedraw);
	// Unchanged: no redraw.
	seen.NeedsRedraw = false;
	list.UpdateDelay = 0;
	list.Update();
	Check("sight: unchanged, no redraw", seen.BombVisible && !seen.NeedsRedraw);
	// LIBRARY Delta6 (Phobos 0.6): the observer sees every bomb.
	HouseClass * const oldObserver = HouseClass::Observer;
	HouseClass::Observer = &player;
	list.UpdateDelay = 0;
	list.Update();
	Check("sight: the observer, before Delta 6: an enemy's bomb out of range unseen", !held.BombVisible);
	Library::Select(Library::Id::Delta6);
	held.NeedsRedraw = false;
	list.UpdateDelay = 0;
	list.Update();
	Check("delta6 sight: the observer sees it", held.BombVisible && held.NeedsRedraw);
	HouseClass::Observer = oldObserver;
	list.UpdateDelay = 0;
	list.Update();
	Check("delta6 sight: a player who is not the observer does not", !held.BombVisible);
	Library::Clear();

	// Clear: both lists emptied, the storage kept, the delay at 45.
	int const bombCapacity = list.Bombs.Capacity;
	int const detectorCapacity = list.Detectors.Capacity;
	list.UpdateDelay = 7;
	list.Clear();
	Check("clear: empty lists of the same capacity, delay 45", list.Bombs.Count == 0 && list.Detectors.Count == 0
		&& list.Bombs.Capacity == bombCapacity && list.Detectors.Capacity == detectorCapacity
		&& list.Bombs.Items != nullptr && list.UpdateDelay == 45);

	held_bomb.Target = nullptr;
	quiet.Target = nullptr;
	ticking.Target = nullptr;
	held_bomb.OwnerHouse = quiet.OwnerHouse = ticking.OwnerHouse = nullptr;
	held_bomb.Audio.EventType = nullptr;
	dog.Owner = spy.Owner = nullptr;
	HouseClass::CurrentPlayer = oldPlayer;
	SessionClass::Instance.GameMode = oldMode;
}

template<class T>
T Fake(unsigned id)
{
	return reinterpret_cast<T>(static_cast<std::uintptr_t>(id));
}

void TestVectors()
{
	using Anim = AnimTypeClass const *;
	Anim const a = Fake<Anim>(0x10);
	Anim const b = Fake<Anim>(0x20);
	Anim const c = Fake<Anim>(0x30);

	// VectorClass(int, T *): a block of its own, or the given one.
	VectorClass<Anim> owned(4, nullptr);
	Check("vector(4): owned storage of 4", owned.Items != nullptr && owned.Capacity == 4 && owned.IsAllocated
		&& owned.IsInitialized);
	Anim given[2] = {a, b};
	VectorClass<Anim> borrowed(2, given);
	Check("vector(2, items): the caller's storage, not owned", borrowed.Items == given && !borrowed.IsAllocated);
	VectorClass<Anim> empty(0, given);
	Check("vector(0, items): no storage at all", empty.Items == nullptr && empty.Capacity == 0 && !empty.IsAllocated);

	// VectorClass::operator=: a copy of the whole capacity.
	owned = borrowed;
	Check("vector =: an owned copy", owned.Items != given && owned.IsAllocated && owned.Capacity == 2 && owned.Items[0] == a
		&& owned.Items[1] == b);
	owned = empty;
	Check("vector = empty: no storage", owned.Items == nullptr && owned.Capacity == 0 && !owned.IsAllocated);

	// DynamicVectorClass(int, T *): no items yet, growing by 10.
	DynamicVectorClass<Anim> list(3, nullptr);
	Check("dynamic(3): capacity 3, none counted, increment 10", list.Capacity == 3 && list.Count == 0
		&& list.CapacityIncrement == 10 && list.IsAllocated);
	DynamicVectorClass<Anim> fixed(2, given);
	Check("dynamic(2, items): borrowed", fixed.Items == given && !fixed.IsAllocated && fixed.Count == 0);

	// AddItem: grows by the increment when its storage is its own.
	list.AddItem(a);
	list.AddItem(b);
	list.AddItem(c);
	bool const grew = list.AddItem(a);
	Check("add: the fourth grows the storage by 10", grew && list.Count == 4 && list.Capacity == 13 && list.Items[3] == a);
	Check("add: borrowed storage never grows", fixed.AddItem(a) && fixed.AddItem(b) && !fixed.AddItem(c) && fixed.Count == 2);
	list.CapacityIncrement = 0;
	while (list.Count < list.Capacity) {
		list.AddItem(b);
	}
	Check("add: full with no increment, refused", !list.AddItem(c) && list.Count == 13);
	list.CapacityIncrement = 5;

	// The copy constructor: storage of its own, the count and increment.
	DynamicVectorClass<Anim> copy(list);
	Check("copy: own storage, same items, count and increment", copy.Items != list.Items && copy.IsAllocated
		&& copy.Capacity == 13 && copy.Count == 13 && copy.CapacityIncrement == 5 && copy.Items[3] == a);

	// DynamicVectorClass::operator=: VectorClass's, then Count and the
	// increment.
	DynamicVectorClass<Anim> target(1, nullptr);
	target.AddItem(c);
	target = fixed;
	Check("dynamic =: the other's capacity, items, count and increment", target.Capacity == 2 && target.Count == 2
		&& target.Items != given && target.Items[1] == b && target.CapacityIncrement == 10);
	target.Count = 1;
	DynamicVectorClass<Anim> & same = target;
	target = same;
	Check("dynamic = itself: kept", target.Count == 1 && target.Capacity == 2 && target.Items[0] == a);

	// The int instantiations.
	DynamicVectorClass<int> numbers(2, nullptr);
	Check("dynamic<int>(2): owned, empty, increment 10", numbers.IsAllocated && numbers.Capacity == 2 && numbers.Count == 0
		&& numbers.CapacityIncrement == 10);
	numbers.AddItem(5);
	numbers.AddItem(6);
	VectorClass<int> const & base = numbers;
	VectorClass<int> plain(base);
	Check("vector<int> copy: the whole capacity, its own", plain.Capacity == 2 && plain.Items != numbers.Items
		&& plain.IsAllocated && plain.Items[0] == 5 && plain.Items[1] == 6);
	// CoordStruct's vector: 12-byte items compared and copied whole.
	auto * coords = new VectorClass<CoordStruct>(0, nullptr);
	Check("coords: nothing stored, not found", coords->FindItemIndex(CoordStruct{1, 2, 3}) == -1);
	Check("coords: grown to 3", coords->SetCapacity(3, nullptr) && coords->Capacity == 3 && coords->IsAllocated);
	coords->Items[0] = CoordStruct{1, 2, 3};
	coords->Items[1] = CoordStruct{1, 2, 4};
	coords->Items[2] = CoordStruct{7, 8, 9};
	Check("coords: found by all three words", coords->FindItemIndex(CoordStruct{1, 2, 4}) == 1
		&& coords->FindItemIndex(CoordStruct{1, 2, 5}) == -1);
	Check("coords: the index of an item's address", coords->GetItemIndex(&coords->Items[2]) == 2);
	CoordStruct const third = coords->GetItem(2);
	Check("coords: an item by value", third.X == 7 && third.Y == 8 && third.Z == 9);
	VectorClass<CoordStruct> twin(0, nullptr);
	twin.SetCapacity(3, nullptr);
	for (int i = 0; i < 3; ++i) {
		twin.Items[i] = coords->Items[i];
	}
	Check("coords: equal vectors", *coords == twin);
	twin.Items[2].Z = 10;
	Check("coords: one word differs", !(*coords == twin));
	Check("coords: shrunk to 2, the first two kept", coords->SetCapacity(2, nullptr) && coords->Capacity == 2
		&& coords->Items[1].Z == 4);
	coords->Clear();
	Check("coords: cleared", coords->Items == nullptr && coords->Capacity == 0 && !coords->IsAllocated);
	coords->SetCapacity(1, nullptr);
	delete coords; // the deleting destructor frees the storage

	VectorClass<int> none(0, nullptr);
	VectorClass<int> noneCopy(none);
	Check("vector<int> copy of an empty one: empty", noneCopy.Items == nullptr && noneCopy.Capacity == 0
		&& !noneCopy.IsAllocated);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World w;
	world = &w;
	TestCoordinates();
	TestFont();
	TestConstructionOptions();
	TestOreSearch();
	TestBombList();
	TestVectors();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
