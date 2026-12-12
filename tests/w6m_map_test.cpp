// VERIFIES 0x489180 (MapClass::GetTotalDamage)
// VERIFIES 0x586780 (MapClass::IsAreaFree)
// VERIFIES 0x578AD0 (MapClass::MakeTraversable)
// VERIFIES 0x577920 (MapClass::PointerGotInvalid)
// VERIFIES 0x5F5C20 (ObjectClass::FindFactory)
// VERIFIES 0x54E3B0 (Kamikaze::Add)
// VERIFIES 0x595710 (MapSeedClass::LoadDescription)
// Expected values by hand from the disassembly: the damage formula with
// exactly representable operands (so chopping does not show), the cell
// tests in their order, the tag bookkeeping and the cell arithmetic of the
// dive.
#include "fakes.h"
#include "w12a_typerules.h"
#include "w13a_lastingrules.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "kamikaze/kamikaze.h"
#include "map/mapclass.h"
#include "mapseed/mapseedclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "text/stringtable.h"
#include "trigger/tagclass.h"
#include "types/warheadtypeclass.h"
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

// The TechnoClass constructor appends to TechnoClass::Array and nothing
// takes a techno out again: each test drops its own.
struct TechnoArrayGuard
{
	int Count = TechnoClass::Array.Count;
	~TechnoArrayGuard()
	{
		while (TechnoClass::Array.Count > Count) {
			TechnoClass::Array.RemoveItem(TechnoClass::Array.Count - 1);
		}
	}
};

// A 0x40000-entry map with cells only where the test puts them.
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
	CellClass & Put(short x, short y)
	{
		CellClass & cell = Storage[static_cast<std::size_t>(Used++)];
		cell.MapCoords = CellStruct{x, y};
		Cells[static_cast<std::size_t>(y * 0x200 + x)] = &cell;
		return cell;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
};

void TotalDamage()
{
	static ScenarioClass scenario;
	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	ScenarioClass::Instance = &scenario;
	RulesClass::Instance = &rules;
	// The rules constructor (0x665650, not converted) stores 1000; the
	// checks below use more room.
	rules.MaxDamage = 100000;

	WarheadTypeClass warhead;
	warhead.Verses[0] = 1.0;
	warhead.Verses[2] = 0.5;
	warhead.Verses[3] = 0.75;
	warhead.Verses[4] = 0.0;

	// The whole damage at any distance while PercentAtMax is 1.
	Check("damage: full", MapClass::GetTotalDamage(100, &warhead, 0, 0) == 100);
	Check("damage: full far away", MapClass::GetTotalDamage(100, &warhead, 0, 5000) == 100);
	Check("damage: half against armor 2", MapClass::GetTotalDamage(100, &warhead, 2, 0) == 50);
	// 101 * 0.75 = 75.75, truncated.
	Check("damage: the product is truncated", MapClass::GetTotalDamage(101, &warhead, 3, 0) == 75);
	Check("damage: nothing against armor 4", MapClass::GetTotalDamage(100, &warhead, 4, 0) == 0);

	// Nothing to do.
	Check("damage: zero stays zero", MapClass::GetTotalDamage(0, &warhead, 0, 0) == 0);
	Check("damage: no warhead", MapClass::GetTotalDamage(100, nullptr, 0, 0) == 0);
	scenario.SpecialFlags = static_cast<unsigned>(ScenarioFlag::Inert);
	Check("damage: an inert scenario", MapClass::GetTotalDamage(100, &warhead, 0, 0) == 0);
	Check("damage: an inert scenario heals nothing", MapClass::GetTotalDamage(-40, &warhead, 0, 0) == 0);
	scenario.SpecialFlags = static_cast<unsigned>(ScenarioFlag::CTFMode);
	Check("damage: other flags do not matter", MapClass::GetTotalDamage(100, &warhead, 0, 0) == 100);
	scenario.SpecialFlags = 0;

	// Healing: unchanged within 8 leptons, nothing beyond; the armor is
	// not looked at.
	Check("heal: at the spot", MapClass::GetTotalDamage(-40, &warhead, 4, 0) == -40);
	Check("heal: 7 leptons away", MapClass::GetTotalDamage(-40, &warhead, 4, 7) == -40);
	Check("heal: 8 leptons away", MapClass::GetTotalDamage(-40, &warhead, 4, 8) == 0);

	// Half the damage at the edge of a two-cell spread (512 leptons):
	// (100 - 50) * (512 - d) / 512 + 50.
	warhead.PercentAtMax = 0.5f;
	warhead.CellSpread = 2.0f;
	Check("spread: the center", MapClass::GetTotalDamage(100, &warhead, 0, 0) == 100);
	Check("spread: half way", MapClass::GetTotalDamage(100, &warhead, 0, 256) == 75);
	Check("spread: the edge", MapClass::GetTotalDamage(100, &warhead, 0, 512) == 50);
	// 50 * 412 / 512 + 50 = 90.234375
	Check("spread: truncated", MapClass::GetTotalDamage(100, &warhead, 0, 100) == 90);
	// Beyond the edge the line goes on down: 50 * -256 / 512 + 50 = 25.
	Check("spread: past the edge it keeps falling", MapClass::GetTotalDamage(100, &warhead, 0, 768) == 25);
	// 50 * -1024 / 512 + 50 = -50, held at 0.
	Check("spread: never below zero", MapClass::GetTotalDamage(100, &warhead, 0, 1536) == 0);
	// Then the armor: 75 * 0.5 = 37.5.
	Check("spread: then the armor", MapClass::GetTotalDamage(100, &warhead, 2, 256) == 37);
	// (3 - 1.5) * 128 / 256 + 1.5 = 2.25
	warhead.CellSpread = 1.0f;
	Check("spread: a small damage", MapClass::GetTotalDamage(3, &warhead, 0, 128) == 2);

	// Quirk: without a spread the fraction is never applied.
	warhead.CellSpread = 0.0f;
	Check("no spread: the fraction is ignored", MapClass::GetTotalDamage(100, &warhead, 0, 4000) == 100);
	// CellSpread * 256 is truncated: 0.003 * 256 = 0.768 is no spread.
	warhead.CellSpread = 0.003f;
	Check("a spread below one lepton is none", MapClass::GetTotalDamage(100, &warhead, 0, 4000) == 100);

	warhead.PercentAtMax = 1.0f;
	warhead.CellSpread = 0.0f;
	// The cap of the result (RulesClass::MaxDamage, +0x16C8); by hand.
	rules.MaxDamage = 60;
	Check("damage: capped at MaxDamage", MapClass::GetTotalDamage(100, &warhead, 0, 0) == 60);
	Check("damage: the cap itself", MapClass::GetTotalDamage(60, &warhead, 0, 0) == 60);
	Check("damage: below the cap", MapClass::GetTotalDamage(59, &warhead, 0, 0) == 59);
	// The cap is not applied to the early returns (negative damage).
	Check("damage: negative damage is not capped", MapClass::GetTotalDamage(-5, &warhead, 0, 0) == -5);
	rules.MaxDamage = 100000;

	ScenarioClass::Instance = nullptr;
	// The rules in place before: the warhead's destructor tells them.
	RulesClass::Instance = savedRules;
}

void AreaFree()
{
	TechnoArrayGuard guard;
	Board board;
	MapClass & map = MapClass::Instance;
	RectangleStruct const mapRect = map.MapRect;
	RectangleStruct const visibleRect = map.VisibleRect;
	bool const active = Game::IsActive;
	// The usable area of tests/mapclass_test.cpp: (40, 70) is well inside,
	// row 66 at x 40 is on its top edge.
	map.MapRect = RectangleStruct{0, 0, 100, 0};
	map.VisibleRect = RectangleStruct{2, 3, 40, 50};
	Game::IsActive = true;

	CellClass & a = board.Put(40, 70);
	CellClass & b = board.Put(41, 70);
	CellClass & c = board.Put(40, 71);
	CellClass & d = board.Put(41, 71);
	(void)a; (void)b;

	RectangleStruct const area{40, 70, 2, 2};
	Check("area: free", map.IsAreaFree(&area, -1) && map.IsAreaFree(&area, 3));

	// Each reason, on a different cell of the rectangle.
	d.OverlayTypeIndex = 5;
	Check("area: an overlay", !map.IsAreaFree(&area, -1));
	d.OverlayTypeIndex = 0;
	Check("area: overlay 0 is an overlay", !map.IsAreaFree(&area, -1));
	d.OverlayTypeIndex = -1;

	c.Passability = 1;
	Check("area: not passable", !map.IsAreaFree(&area, -1));
	c.Passability = 0;

	b.SlopeIndex = 2;
	Check("area: a slope", !map.IsAreaFree(&area, -1));
	b.SlopeIndex = 0;

	// A base-spacing cell of house 3.
	a.BaseSpacerOfHouses = 1u << 3;
	Check("area: the house's own spacing cell", !map.IsAreaFree(&area, 3));
	Check("area: another house's spacing cell", map.IsAreaFree(&area, 4));
	Check("area: no house asks", map.IsAreaFree(&area, -1));
	// The shift count is masked to five bits: house 35 is house 3.
	Check("area: the house index wraps at 32", !map.IsAreaFree(&area, 35));
	a.BaseSpacerOfHouses = 0;

	FakeObject tree(AbstractType::Terrain);
	d.FirstObject = &tree;
	Check("area: a terrain object", !map.IsAreaFree(&area, -1));
	FakeObject unit(AbstractType::Unit);
	d.FirstObject = &unit;
	Check("area: a unit does not matter", map.IsAreaFree(&area, -1));
	FakeBuilding building;
	unit.NextObject = &building;
	Check("area: a building behind the unit", !map.IsAreaFree(&area, -1));
	// The cell lookups answer nothing while the game is not active.
	Game::IsActive = false;
	Check("area: lookups are off while the game is inactive", map.IsAreaFree(&area, -1));
	Game::IsActive = true;
	unit.NextObject = nullptr;
	d.FirstObject = nullptr;

	// Free cells outside the usable area (cells that do not exist are the
	// invalid cell, which is free).
	RectangleStruct const edge{40, 66, 2, 2};
	Check("area: free but on the map's edge", !map.IsAreaFree(&edge, -1));
	RectangleStruct const wide{40, 70, 20, 2};
	Check("area: free but too wide", !map.IsAreaFree(&wide, -1));
	// An empty rectangle has no cells to fail; its corners decide.
	RectangleStruct const empty{40, 70, 0, 0};
	Check("area: an empty rectangle asks only the corners", map.IsAreaFree(&empty, -1));

	Game::IsActive = active;
	map.MapRect = mapRect;
	map.VisibleRect = visibleRect;
}

void Traversable()
{
	TechnoArrayGuard guard;
	Board board;
	MapClass const & map = MapClass::Instance;
	CellClass & cell = board.Put(20, 30);
	CellStruct const at{20, 30};

	static HouseClass own;
	static HouseClass ally;
	static HouseClass enemy;
	own.ArrayIndex = 0;
	ally.ArrayIndex = 1;
	enemy.ArrayIndex = 2;
	own.Allies = 1u << 1;

	BuildingTypeClass gateType;
	gateType.Gate = true;
	BuildingTypeClass wallType;
	wallType.Gate = false;

	FakeObject mine(AbstractType::Unit, &own);
	FakeObject friendly(AbstractType::Unit, &ally);
	FakeObject hostile(AbstractType::Unit, &enemy);

	Check("traversable: an empty cell", map.MakeTraversable(&mine, at));

	FakeBuilding gate;
	gate.Type = &gateType;
	gate.Owner = &own;
	gate.CurrentMission = Mission::Guard;
	cell.FirstObject = &gate;

	// A closed gate of the visitor's side is told to open and says no.
	Check("traversable: an own closed gate says no", !map.MakeTraversable(&mine, at));
	Check("traversable: and is opening", gate.CurrentMission == Mission::Open && gate.QueuedMission == Mission::None);
	gate.CurrentMission = Mission::Guard;
	Check("traversable: an ally's closed gate says no", !map.MakeTraversable(&friendly, at));
	Check("traversable: and is opening for the ally", gate.CurrentMission == Mission::Open);

	// Open (mission Open, timer state 01): yes.
	gate.UnloadTimer.State1 = false;
	gate.UnloadTimer.State2 = true;
	Check("traversable: an open gate", map.MakeTraversable(&mine, at));
	// Still opening (state 11): the mission is kept and the answer is no.
	gate.UnloadTimer.State1 = true;
	gate.MissionStatus = 7;
	Check("traversable: an opening gate says no", !map.MakeTraversable(&mine, at));
	Check("traversable: and is left alone", gate.CurrentMission == Mission::Open && gate.MissionStatus == 7);

	// Quirk: nobody else is ever told no: a closed gate of another side is
	// passed over and the walk ends with yes; the gate is not told to open.
	gate.UnloadTimer.State1 = false;
	gate.UnloadTimer.State2 = false;
	gate.CurrentMission = Mission::Guard;
	Check("traversable: an enemy's closed gate still says yes", map.MakeTraversable(&hostile, at));
	Check("traversable: and stays closed", gate.CurrentMission == Mission::Guard);

	// The visitor itself is skipped, also when it is the gate.
	Check("traversable: the gate asking for itself", map.MakeTraversable(&gate, at) && gate.CurrentMission == Mission::Guard);

	// Buildings that are no gates and other objects are skipped.
	FakeBuilding wall;
	wall.Type = &wallType;
	wall.Owner = &own;
	wall.CurrentMission = Mission::Guard;
	FakeObject crate(AbstractType::Unit, &own);
	cell.FirstObject = &crate;
	crate.NextObject = &wall;
	Check("traversable: a building that is no gate", map.MakeTraversable(&mine, at) && wall.CurrentMission == Mission::Guard);
	wall.NextObject = &gate;
	Check("traversable: the gate behind them is found", !map.MakeTraversable(&mine, at) && gate.CurrentMission == Mission::Open);

	crate.NextObject = nullptr;
	wall.NextObject = nullptr;
	cell.FirstObject = nullptr;
}

void TagGotInvalid()
{
	Board board;
	MapClass & map = MapClass::Instance;
	CellClass & a = board.Put(5, 5);
	CellClass & b = board.Put(6, 5);
	CellClass & c = board.Put(7, 5);
	DynamicVectorClass<CellStruct> & tagged = CellClass::TaggedCells;
	DynamicVectorClass<TagClass *> & tags = MapClass::MapTags;
	int const tagsBefore = tags.Count;
	int const taggedBefore = tagged.Count;

	TagClass one;
	TagClass two;
	a.ReplaceTag(&one);
	b.ReplaceTag(&two);
	c.ReplaceTag(&one);
	tags.AddItem(&one);
	tags.AddItem(&two);
	Check("tags: set up", tagged.Count == taggedBefore + 3 && one.InstanceCount == 2 && two.InstanceCount == 1
		&& tags.Count == tagsBefore + 2);

	// An object that is no tag changes nothing.
	FakeObject thing;
	map.PointerGotInvalid(&thing, true);
	Check("tags: another kind of object", tagged.Count == taggedBefore + 3 && tags.Count == tagsBefore + 2
		&& a.AttachedTag == &one && b.AttachedTag == &two && c.AttachedTag == &one);

	// The invalid cell is told too (its position is whatever cell was
	// last looked up off the map: one that is in no list here).
	MapClass::InvalidCell.MapCoords = CellStruct{100, 100};
	MapClass::InvalidCell.AttachedTag = &one;
	++one.InstanceCount;

	map.PointerGotInvalid(&one, true);
	Check("tags: both cells lose the tag", a.AttachedTag == nullptr && c.AttachedTag == nullptr);
	Check("tags: the other tag stays", b.AttachedTag == &two && two.InstanceCount == 1);
	Check("tags: the invalid cell loses it", MapClass::InvalidCell.AttachedTag == nullptr);
	Check("tags: nothing holds the tag any more", one.InstanceCount == 0);
	Check("tags: their positions leave the list", tagged.Count == taggedBefore + 1
		&& tagged.Items[taggedBefore] == CellStruct{6, 5});
	Check("tags: the tag leaves the map's tags", tags.Count == tagsBefore + 1 && tags.Items[tagsBefore] == &two);

	// Again: nothing left to do.
	map.PointerGotInvalid(&one, false);
	Check("tags: a second time changes nothing", tagged.Count == taggedBefore + 1 && tags.Count == tagsBefore + 1
		&& one.InstanceCount == 0);

	// Quirk: a position listed twice (the same tag attached twice) is
	// taken out once; the second entry stays behind.
	TagClass three;
	a.ReplaceTag(&three);
	a.ReplaceTag(&three);
	Check("tags: attached twice is listed twice", tagged.Count == taggedBefore + 3 && three.InstanceCount == 1);
	map.PointerGotInvalid(&three, true);
	Check("tags: one of the two entries stays", a.AttachedTag == nullptr && three.InstanceCount == 0
		&& tagged.Count == taggedBefore + 2 && tagged.Items[taggedBefore + 1] == CellStruct{5, 5});

	map.PointerGotInvalid(&two, true);
	Check("tags: the last tag", b.AttachedTag == nullptr && two.InstanceCount == 0 && tags.Count == tagsBefore
		&& tagged.Count == taggedBefore + 1);
	tagged.Count = taggedBefore;
}

// A type that says which factory search it was asked for.
class SpyType : public UnitTypeClass
{
public:
	BuildingClass * FindFactory(bool allowOccupied, bool requirePower, bool requireCanBuild,
		HouseClass const * house) const override
	{
		++Asked;
		AllowOccupied = allowOccupied;
		RequirePower = requirePower;
		RequireCanBuild = requireCanBuild;
		House = house;
		return Answer;
	}
	mutable int Asked = 0;
	mutable bool AllowOccupied = false;
	mutable bool RequirePower = false;
	mutable bool RequireCanBuild = true;
	mutable HouseClass const * House = nullptr;
	BuildingClass * Answer = nullptr;
};

void Factory()
{
	TechnoArrayGuard guard;
	int const typesBefore = TechnoTypeClass::Array.Count;
	{
		static HouseClass house;
		SpyType type;
		FakeBuilding factory;
		type.Answer = &factory;

		FakeObject object(AbstractType::Unit, &house);
		object.TypePtr = &type;
		Check("factory: the type's answer", object.ObjectClass::FindFactory(true, false) == &factory);
		Check("factory: asked once, for the owner, without the build test", type.Asked == 1 && type.AllowOccupied
			&& !type.RequirePower && !type.RequireCanBuild && type.House == &house);
		type.Answer = nullptr;
		Check("factory: none", object.ObjectClass::FindFactory(false, true) == nullptr);
		Check("factory: the flags are passed on", type.Asked == 2 && !type.AllowOccupied && type.RequirePower
			&& !type.RequireCanBuild);
	}
	while (TechnoTypeClass::Array.Count > typesBefore) {
		TechnoTypeClass::Array.RemoveItem(TechnoTypeClass::Array.Count - 1);
	}
}

void KamikazeAdd()
{
	TechnoArrayGuard guard;
	int const typesBefore = TechnoTypeClass::Array.Count;
	{
		Board board;
		CellClass & under = board.Put(40, 41);
		CellClass & corner = board.Put(0, 1);
		CellClass & home = board.Put(10, 12);
		CellClass & east = board.Put(11, 12);
		(void)home;

		AircraftTypeClass plane;
		plane.MissileSpawn = false;
		AircraftTypeClass missile;
		missile.MissileSpawn = true;

		Kamikaze list;

		// Not a spawned missile: it crashes and gets no node.
		FakeAircraft bomber;
		bomber.Type = &plane;
		bomber.Ammo = 5;
		FakeObject target;
		target.Location = CoordStruct{40 * 256 + 17, 41 * 256 + 250, 0};
		list.Add(&bomber, &target);
		Check("add: an aircraft crashes", bomber.Crashes == 1 && bomber.LastCrashKiller == nullptr);
		Check("add: and is not listed", list.Nodes.Count == 0 && !bomber.IsKamikaze && bomber.Ammo == 5);

		// A missile with a target: the cell under it.
		FakeAircraft first;
		first.Type = &missile;
		first.Ammo = 5;
		list.Add(&first, &target);
		Check("add: a missile is listed", list.Nodes.Count == 1 && list.Nodes.Items[0]->Item == &first && first.Crashes == 0);
		Check("add: aimed at the cell under the target", list.Nodes.Items[0]->Cell == &under);
		Check("add: flagged, with one round", first.IsKamikaze && first.Ammo == 1);

		// The coordinates are divided toward zero: -255 is cell 0, not -1.
		FakeAircraft second;
		second.Type = &missile;
		target.Location = CoordStruct{-255, 300, 0};
		list.Add(&second, &target);
		Check("add: negative leptons round toward zero", list.Nodes.Count == 2 && list.Nodes.Items[1]->Cell == &corner);

		// No target: the neighbour of its cell it faces now. Facing 0x4000:
		// (4 + 1) >> 1 = 2, east of cell (10, 12). ROT 0: Current() answers
		// the desired facing.
		FakeAircraft third;
		third.Type = &missile;
		third.Location = CoordStruct{10 * 256 + 17, 12 * 256 + 250, 300};
		third.PrimaryFacing.DesiredFacing.Raw = 0x4000;
		list.Add(&third, nullptr);
		Check("add: without a target the cell ahead", list.Nodes.Count == 3 && list.Nodes.Items[2]->Item == &third
			&& list.Nodes.Items[2]->Cell == &east);
		Check("add: flagged as well", third.IsKamikaze && third.Ammo == 1);
	}
	while (TechnoTypeClass::Array.Count > typesBefore) {
		TechnoTypeClass::Array.RemoveItem(TechnoTypeClass::Array.Count - 1);
	}
}

bool WideEquals(WideChar const * a, WideChar const * b)
{
	for (;; ++a, ++b) {
		if (*a != *b) {
			return false;
		}
		if (*a == 0) {
			return true;
		}
	}
}

void Description()
{
	static MapSeedClass seed;

	// No table: the string table's fatal text is what is copied.
	for (WideChar & c : seed.DescriptionBuffer) {
		c = u'#';
	}
	seed.LoadDescription();
	Check("description: no table gives the fatal text", WideEquals(seed.DescriptionBuffer, StringTable::FatalText));

	// A table with the label; the text is 150 characters long.
	CSFLabel * const labels = new CSFLabel[1];
	std::memset(labels, 0, sizeof(CSFLabel));
	std::strcpy(labels[0].Name, "TXT_RANDOM_MAP_DESCRIPTION");
	labels[0].NumValues = 1;
	labels[0].FirstValueIndex = 0;
	WideChar ** const values = new WideChar *[1];
	values[0] = new WideChar[151];
	for (int i = 0; i < 150; ++i) {
		values[0][i] = static_cast<WideChar>(u'a' + i % 26);
	}
	values[0][150] = 0;
	char ** const extras = new char *[1];
	extras[0] = nullptr;
	StringTable::Labels = labels;
	StringTable::Values = values;
	StringTable::ExtraValues = extras;
	StringTable::LabelCount = 1;
	StringTable::ValueCount = 1;
	StringTable::MaxLabelLen = 26;
	StringTable::IsLoaded = true;

	// The executable's wcscpy runs past the 128 characters (into the
	// fields after them); under Fixes the copy stops at 127 and ends the
	// text. By default the text is cut to 127 here, so the copy stays in
	// the buffer, with the same answer.
	if constexpr (!Fixes::Enabled) {
		values[0][0x7F] = 0;
	}
	seed.LoadDescription();
	bool same = true;
	for (int i = 0; i < 0x7F; ++i) {
		same = same && seed.DescriptionBuffer[i] == values[0][i];
	}
	Check("description: the first 127 characters", same);
	Check("description: ended in the last place", seed.DescriptionBuffer[0x7F] == 0);

	// A short text: copied with its end, the rest of the buffer is kept.
	values[0][5] = 0;
	seed.LoadDescription();
	Check("description: a short text", WideEquals(seed.DescriptionBuffer, u"abcde"));
	Check("description: the rest is not cleared", seed.DescriptionBuffer[6] == u'g' && seed.DescriptionBuffer[0x7E] == values[0][0x7E]);

	StringTable::Unload();
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// Type destructors tell the rules (w13a_lastingrules.h).
	W13a::UseLastingRules();
	TotalDamage();
	AreaFree();
	Traversable();
	TagGotInvalid();
	Factory();
	KamikazeAdd();
	Description();

	W13a::UseLastingRules();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
