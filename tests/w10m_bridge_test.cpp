// The low-bridge damage functions of map/mapbridges.cpp:
// VERIFIES 0x57B870 (MapClass::WoodBridgeStateX),
// VERIFIES 0x57B990 (MapClass::WoodBridgeStateY),
// VERIFIES 0x57CAB0 (MapClass::ConcreteBridgeStateX),
// VERIFIES 0x57CBE0 (MapClass::ConcreteBridgeStateY),
// VERIFIES 0x57DD50 (MapClass::AdjustWoodBridgeSectionX),
// VERIFIES 0x57E2A0 (MapClass::AdjustWoodBridgeSectionY),
// VERIFIES 0x57E7A0 (MapClass::AdjustConcreteBridgeSectionX),
// VERIFIES 0x57ED00 (MapClass::AdjustConcreteBridgeSectionY),
// VERIFIES 0x575EE0 (MapClass::RaiseBridgeEvents),
// VERIFIES 0x57C990 (MapClass::RaiseWoodBridgeEventsX),
// VERIFIES 0x57C870 (MapClass::RaiseWoodBridgeEventsY),
// VERIFIES 0x57DC20 (MapClass::RaiseConcreteBridgeEventsX),
// VERIFIES 0x57DAF0 (MapClass::RaiseConcreteBridgeEventsY),
// VERIFIES 0x57BCF0 (MapClass::DestroyWoodBridgeSectionX),
// VERIFIES 0x57C2B0 (MapClass::DestroyWoodBridgeSectionY),
// VERIFIES 0x57CF60 (MapClass::DestroyConcreteBridgeSectionX),
// VERIFIES 0x57D530 (MapClass::DestroyConcreteBridgeSectionY),
// VERIFIES 0x57BAA0 (MapClass::DamageWoodBridge),
// VERIFIES 0x57CCF0 (MapClass::DamageConcreteBridge),
// VERIFIES 0x56EB80 (MapClass::ReplaceTile) and
// VERIFIES 0x56E990 (MapClass::SetTileFlag2000).
// Expected values worked out by hand from the pseudocode and the
// disassembly: the overlay numbers of each of the four families are written
// out here as the executable has them (wood 0x4A.., concrete 0xCD..), not
// computed from a base.
#include "w10a_world.h"

#include "trigger/destroyedobjects.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "unittype/unittypeclass.h"
#include "rules/rulesclass.h"

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

constexpr int OverlayCount = 0xF0;
constexpr int TileCount = 60;

struct Things
{
	OverlayTypeClass Overlays[OverlayCount];
	OverlayTypeClass * OverlayItems[OverlayCount];
	IsometricTileTypeClass Tiles[TileCount];
	IsometricTileTypeClass * TileItems[TileCount];
	TileFile Plain{1};
	TileFile Flagged{1};
	UnitTypeClass Jumpjet;
};
Things * thingsPointer = nullptr;
#define things (*thingsPointer)

// The numbers of one of the four families, as the executable has them.
struct Family
{
	char const * Name;
	bool AlongY;
	bool Concrete;
	int Section;   // picture 0 of the direction's sections
	int End;       // the first end, whole; +1 damaged; +2, +3 the second end
	int Gone;
	int First;     // the kind's first and last overlay
	int Last;
};
Family const Families[4] = {
	{"wood X", false, false, 0x4A, 0x5C, 0x64, 0x4A, 0x65},
	{"wood Y", true, false, 0x53, 0x60, 0x65, 0x4A, 0x65},
	{"concrete X", false, true, 0xCD, 0xDF, 0xE7, 0xCD, 0xE8},
	{"concrete Y", true, true, 0xD6, 0xE3, 0xE8, 0xCD, 0xE8},
};

int State(Family const & family, CellStruct const * cell)
{
	if (family.Concrete) {
		return family.AlongY ? MapClass::ConcreteBridgeStateY(cell) : MapClass::ConcreteBridgeStateX(cell);
	}
	return family.AlongY ? MapClass::WoodBridgeStateY(cell) : MapClass::WoodBridgeStateX(cell);
}

void Adjust(Family const & family, CellStruct const * cell)
{
	MapClass & map = MapClass::Instance;
	if (family.Concrete) {
		family.AlongY ? map.AdjustConcreteBridgeSectionY(cell) : map.AdjustConcreteBridgeSectionX(cell);
	} else {
		family.AlongY ? map.AdjustWoodBridgeSectionY(cell) : map.AdjustWoodBridgeSectionX(cell);
	}
}

bool Destroy(Family const & family, CellStruct const * cell)
{
	MapClass & map = MapClass::Instance;
	if (family.Concrete) {
		return family.AlongY ? map.DestroyConcreteBridgeSectionY(cell) : map.DestroyConcreteBridgeSectionX(cell);
	}
	return family.AlongY ? map.DestroyWoodBridgeSectionY(cell) : map.DestroyWoodBridgeSectionX(cell);
}

void Events(Family const & family, CellStruct cell)
{
	MapClass & map = MapClass::Instance;
	if (family.Concrete) {
		family.AlongY ? map.RaiseConcreteBridgeEventsY(cell) : map.RaiseConcreteBridgeEventsX(cell);
	} else {
		family.AlongY ? map.RaiseWoodBridgeEventsY(cell) : map.RaiseWoodBridgeEventsX(cell);
	}
}

bool Damage(Family const & family, CellStruct const * cell)
{
	return family.Concrete ? MapClass::Instance.DamageConcreteBridge(cell) : MapClass::Instance.DamageWoodBridge(cell);
}

// The cell `along` steps along the family's bridge and `across` steps
// across it from (7, 7). "Along" counts toward higher coordinates.
CellStruct At(Family const & family, int along, int across)
{
	return family.AlongY ? CellStruct{static_cast<short>(7 + across), static_cast<short>(7 + along)}
		: CellStruct{static_cast<short>(7 + along), static_cast<short>(7 + across)};
}

CellClass & Cell(CellStruct const & at)
{
	return world.At(at.X, at.Y);
}

// Gives the three cells of the section `along` steps from the middle one
// overlay.
void Section(Family const & family, int along, int overlay)
{
	for (int across = -1; across <= 1; ++across) {
		Cell(At(family, along, across)).OverlayTypeIndex = overlay;
	}
}

bool SectionIs(Family const & family, int along, int overlay)
{
	for (int across = -1; across <= 1; ++across) {
		if (Cell(At(family, along, across)).OverlayTypeIndex != overlay) {
			return false;
		}
	}
	return true;
}

// "Ahead" in the overlay numbering: toward higher X, toward lower Y.
int Ahead(Family const & family)
{
	return family.AlongY ? -1 : 1;
}

void Clear()
{
	world.Reset();
	World::Forget();
}

void Say(Family const & family, char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s: %s\n", family.Name, what);
		++failures;
	}
}

void TestState()
{
	for (Family const & family : Families) {
		Clear();
		CellStruct const cell = At(family, 0, 0);
		int const s = family.Section;
		struct Row
		{
			int Overlay;
			int Bits;
		};
		// The section ahead.
		Row const ahead[] = {{s + 4, 1}, {s + 6, 1}, {s + 8, 1}, {family.End + 1, 1}, {s + 7, 2}, {family.Gone, 2},
			{s, 0}, {s + 5, 0}, {family.End, 0}, {family.End + 3, 0}, {-1, 0}};
		for (Row const & row : ahead) {
			Cell(At(family, Ahead(family), 0)).OverlayTypeIndex = row.Overlay;
			Say(family, "state: the section ahead", State(family, &cell) == row.Bits);
		}
		Cell(At(family, Ahead(family), 0)).OverlayTypeIndex = -1;
		// The section behind.
		Row const behind[] = {{s + 5, 4}, {s + 6, 4}, {s + 7, 4}, {family.End + 3, 4}, {s + 8, 8}, {family.Gone, 8},
			{s, 0}, {s + 4, 0}, {family.End + 1, 0}, {family.End + 2, 0}, {-1, 0}};
		for (Row const & row : behind) {
			Cell(At(family, -Ahead(family), 0)).OverlayTypeIndex = row.Overlay;
			Say(family, "state: the section behind", State(family, &cell) == row.Bits);
		}
		// Both.
		Cell(At(family, Ahead(family), 0)).OverlayTypeIndex = s + 7;
		Cell(At(family, -Ahead(family), 0)).OverlayTypeIndex = s + 8;
		Say(family, "state: 2 and 8", State(family, &cell) == 10);
		Cell(At(family, Ahead(family), 0)).OverlayTypeIndex = s + 4;
		Cell(At(family, -Ahead(family), 0)).OverlayTypeIndex = s + 5;
		Say(family, "state: 1 and 4", State(family, &cell) == 5);
		// The other kind's numbers mean nothing.
		int const shift = family.Concrete ? -0x83 : 0x83;
		Cell(At(family, Ahead(family), 0)).OverlayTypeIndex = s + 7 + shift;
		Cell(At(family, -Ahead(family), 0)).OverlayTypeIndex = s + 8 + shift;
		Say(family, "state: the other kind's overlays", State(family, &cell) == 0);
	}
}

// A techno of a JumpJet type standing on a cell; it records what damage it
// was dealt.
struct Hoverer : FakeTechno
{
	explicit Hoverer(CellClass & cell) : FakeTechno(AbstractType::Unit), Where(cell)
	{
		TypePtr = &things.Jumpjet;
		Health = 50;
		InLimbo = false;
		Where.FirstObject = this;
	}
	~Hoverer() { Where.FirstObject = nullptr; }
	CellClass & Where;
};

void TestAdjust()
{
	for (Family const & family : Families) {
		int const s = family.Section;
		CellStruct const cell = At(family, 0, 0);
		struct Row
		{
			int Ahead;
			int Behind;
			int Picture;
		};
		// By the state table: 1 -> 5, 2 -> 8, 4 -> 4, 5 -> 6, 6 -> 8,
		// 8 and 9 -> 7, 10 -> gone.
		Row const rows[] = {
			{s + 4, -1, s + 5}, {s + 7, -1, s + 8}, {-1, s + 5, s + 4}, {s + 4, s + 5, s + 6}, {s + 7, s + 5, s + 8},
			{-1, s + 8, s + 7}, {s + 4, s + 8, s + 7}, {s + 7, s + 8, family.Gone},
		};
		for (Row const & row : rows) {
			Clear();
			Section(family, 0, s);
			Cell(At(family, Ahead(family), 0)).OverlayTypeIndex = row.Ahead;
			Cell(At(family, -Ahead(family), 0)).OverlayTypeIndex = row.Behind;
			Hoverer hoverer(Cell(cell));
			Adjust(family, &cell);
			Say(family, "adjust: the section's three cells take the state's picture", SectionIs(family, 0, row.Picture));
			bool const gone = row.Picture == family.Gone;
			Say(family, "adjust: the radar hears of a destroyed section only",
				World::RadarHas(cell.X, cell.Y) == gone && World::RadarHas(At(family, 0, 1).X, At(family, 0, 1).Y) == gone
				&& World::RadarHas(At(family, 0, -1).X, At(family, 0, -1).Y) == gone);
			Say(family, "adjust: jumpjets over it die only when it is destroyed", hoverer.DamagesReceived == (gone ? 1 : 0)
				&& (!gone || hoverer.LastDamage == 50));
		}

		// Nothing: no neighbour says anything; the picture is already the
		// one; the cell has no overlay of the kind.
		Clear();
		Section(family, 0, s);
		Adjust(family, &cell);
		Say(family, "adjust: state 0 changes nothing", SectionIs(family, 0, s) && World::RadarCount() == 0);
		Section(family, 0, s + 5);
		Cell(At(family, Ahead(family), 0)).OverlayTypeIndex = s + 4;
		Cell(At(family, 0, 1)).OverlayTypeIndex = s; // would be overwritten by a change
		Adjust(family, &cell);
		Say(family, "adjust: the right picture already", Cell(At(family, 0, 1)).OverlayTypeIndex == s);
		Clear();
		Cell(At(family, Ahead(family), 0)).OverlayTypeIndex = s + 4;
		Cell(cell).OverlayTypeIndex = family.First - 1;
		Adjust(family, &cell);
		Say(family, "adjust: below the kind's overlays", Cell(cell).OverlayTypeIndex == family.First - 1);
		Cell(cell).OverlayTypeIndex = family.Last + 1;
		Adjust(family, &cell);
		Say(family, "adjust: above the kind's overlays", Cell(cell).OverlayTypeIndex == family.Last + 1);

		// A whole end becomes the damaged one; a damaged end stays; the
		// other direction's ends are not this function's.
		for (int end = 0; end < 4; ++end) {
			Clear();
			Section(family, 0, family.End + end);
			Cell(At(family, Ahead(family), 0)).OverlayTypeIndex = s + 4;
			Adjust(family, &cell);
			int const expected = (end == 0 || end == 2) ? family.End + end + 1 : family.End + end;
			Say(family, "adjust: an end", SectionIs(family, 0, expected));
		}
	}
}

// A volatile tag with one trigger waiting for event 0x1F and doing nothing:
// raising the event destroys the trigger, which is what the checks look at.
struct Watch
{
	TagTypeClass TagType;
	TriggerTypeClass Type;
	TEventClass Event;
	TriggerClass Trigger;
	TagClass Tag;
	Watch()
	{
		TagType.Persistence = 0;
		Event.EventKind = 0x1F;
		Type.FirstEvent = &Event;
		Trigger.Type = &Type;
		Trigger.Enabled = true;
		Tag.Type = &TagType;
		Tag.FirstTrigger = &Trigger;
		Tag.InstanceCount = 1;
	}
	bool Heard() const { return Trigger.Destroyed; }
	void Rearm()
	{
		Trigger.Destroyed = false;
		Tag.Destroyed = false;
		Tag.IsExecuting = false;
		Tag.Type = &TagType;
		Tag.FirstTrigger = &Trigger;
	}
	// The type's destructor (wave 12t) deletes its chains: the member is
	// unlinked first.
	~Watch()
	{
		Type.FirstEvent = nullptr;
	}
};

constexpr int WatchSide = 9; // tags on the cells (3..11, 3..11)
Watch * watches = nullptr;

Watch & WatchAt(int x, int y)
{
	return watches[(y - 3) * WatchSide + (x - 3)];
}

void Attach()
{
	for (int y = 3; y < 3 + WatchSide; ++y) {
		for (int x = 3; x < 3 + WatchSide; ++x) {
			WatchAt(x, y).Rearm();
			world.At(x, y).AttachedTag = &WatchAt(x, y).Tag;
		}
	}
}

// Whether exactly the cells of the rectangle heard the event.
bool HeardExactly(int left, int top, int right, int bottom)
{
	bool ok = true;
	for (int y = 3; y < 3 + WatchSide; ++y) {
		for (int x = 3; x < 3 + WatchSide; ++x) {
			bool const inside = x >= left && x <= right && y >= top && y <= bottom;
			if (WatchAt(x, y).Heard() != inside) {
				ok = false;
			}
		}
	}
	return ok;
}

void TestEvents()
{
	int const savedDestroyed = DestroyedObjects.Count;
	MapClass & map = MapClass::Instance;

	// A row from (5, 7) up to but not including (9, 7): each cell, the one
	// below it and the two above.
	Clear();
	Attach();
	map.RaiseBridgeEvents(CellStruct{5, 7}, CellStruct{9, 7});
	Check("events: a row", HeardExactly(5, 5, 8, 8));
	// Given the other way round it is the same walk from the lower end.
	Attach();
	map.RaiseBridgeEvents(CellStruct{9, 7}, CellStruct{5, 7});
	Check("events: a row given from its far end", HeardExactly(5, 5, 8, 8));
	// A column from (7, 5) to (7, 9): each cell, the one east and the two
	// west.
	Attach();
	map.RaiseBridgeEvents(CellStruct{7, 5}, CellStruct{7, 9});
	Check("events: a column", HeardExactly(5, 5, 8, 8));
	Attach();
	map.RaiseBridgeEvents(CellStruct{7, 9}, CellStruct{7, 5});
	Check("events: a column given from its far end", HeardExactly(5, 5, 8, 8));
	// The same cell twice: nothing.
	Attach();
	map.RaiseBridgeEvents(CellStruct{7, 7}, CellStruct{7, 7});
	Check("events: no cells", HeardExactly(1, 1, 0, 0));
	// Two ends in different columns and rows: the executable walks down the
	// column of the lower end for ever (a hang); FIX
	// MapBridgeEventsColumnEnd stops at the far end's row.
	if constexpr (Fixes::Enabled) {
		Attach();
		map.RaiseBridgeEvents(CellStruct{7, 5}, CellStruct{9, 7});
		Check("events: ends that do not line up (fix)", HeardExactly(5, 5, 8, 6));
	}

	// The whole bridge through a cell: the family's overlays from x or y
	// 5 to 9 (the walk passes the cells' whole length but for the last).
	for (Family const & family : Families) {
		Clear();
		Attach();
		for (int along = -2; along <= 2; ++along) {
			Cell(At(family, along, 0)).OverlayTypeIndex = along == 0 ? family.Last : family.First;
		}
		Events(family, At(family, 0, 0));
		Say(family, "events: the whole bridge through the cell",
			family.AlongY ? HeardExactly(5, 5, 8, 8) : HeardExactly(5, 5, 8, 8));
		// A gap ends the bridge.
		Attach();
		Cell(At(family, -1, 0)).OverlayTypeIndex = family.First - 1;
		Cell(At(family, 2, 0)).OverlayTypeIndex = family.Last + 1;
		Events(family, At(family, 0, 0));
		Say(family, "events: only as far as the kind's overlays reach",
			family.AlongY ? HeardExactly(5, 7, 8, 7) : HeardExactly(7, 5, 7, 8));
	}

	for (int y = 3; y < 3 + WatchSide; ++y) {
		for (int x = 3; x < 3 + WatchSide; ++x) {
			world.At(x, y).AttachedTag = nullptr;
		}
	}
	DestroyedObjects.Count = savedDestroyed;
}

void TestDestroy()
{
	int const savedDestroyed = DestroyedObjects.Count;
	for (Family const & family : Families) {
		int const s = family.Section;
		CellStruct const cell = At(family, 0, 0);
		int const ahead = Ahead(family);

		// A whole section of a whole bridge: half-broken (picture 6); the
		// sections either side adjust to it (the one ahead of it has a
		// broken section behind: picture 4; the one behind: picture 5).
		Clear();
		for (int along = -2; along <= 2; ++along) {
			Section(family, along, s);
		}
		{
			Hoverer hoverer(Cell(cell));
			Say(family, "destroy: a whole section is not destroyed", !Destroy(family, &cell));
			Say(family, "destroy: it becomes the half-broken picture", SectionIs(family, 0, s + 6));
			Say(family, "destroy: the section ahead adjusts", SectionIs(family, ahead, s + 4));
			Say(family, "destroy: the section behind adjusts", SectionIs(family, -ahead, s + 5));
			Say(family, "destroy: the sections further on stay", SectionIs(family, 2, s) && SectionIs(family, -2, s));
			// The quirk of the concrete Y function: jumpjets die whatever
			// happened.
			bool const always = family.Concrete && family.AlongY;
			Say(family, "destroy: jumpjets over a section that still stands", hoverer.DamagesReceived == (always ? 1 : 0));
		}

		// Hit again: destroyed. The neighbours adjust (4 with a gone
		// section behind it becomes ... the state of the section ahead is
		// 8 (behind gone): picture 7; of the one behind 2 (ahead gone):
		// picture 8). The radar, the tags and the zones hear of it.
		World::Forget();
		Attach();
		{
			Hoverer hoverer(Cell(cell));
			Say(family, "destroy: a half-broken section is destroyed", Destroy(family, &cell));
			Say(family, "destroy: its cells are gone", SectionIs(family, 0, family.Gone));
			Say(family, "destroy: the section ahead adjusts again", SectionIs(family, ahead, s + 7));
			Say(family, "destroy: the section behind adjusts again", SectionIs(family, -ahead, s + 8));
			Say(family, "destroy: the radar is told", World::RadarHas(cell.X, cell.Y)
				&& World::RadarHas(At(family, 0, 1).X, At(family, 0, 1).Y)
				&& World::RadarHas(At(family, 0, -1).X, At(family, 0, -1).Y));
			Say(family, "destroy: the bridge's tags hear", WatchAt(cell.X, cell.Y).Heard()
				&& WatchAt(At(family, -2, 0).X, At(family, -2, 0).Y).Heard()
				&& WatchAt(At(family, 1, 0).X, At(family, 1, 0).Y).Heard());
			Say(family, "destroy: jumpjets over a destroyed section die", hoverer.DamagesReceived == 1);
		}
		for (int y = 3; y < 3 + WatchSide; ++y) {
			for (int x = 3; x < 3 + WatchSide; ++x) {
				world.At(x, y).AttachedTag = nullptr;
			}
		}
		// A destroyed section is not destroyed again.
		Say(family, "destroy: nothing left to destroy", !Destroy(family, &cell) && SectionIs(family, 0, family.Gone));

		// Pictures 7 and 8 are destroyed too; anything above 8 is left.
		for (int picture : {s + 7, s + 8}) {
			Clear();
			Section(family, 0, picture);
			Say(family, "destroy: pictures 7 and 8", Destroy(family, &cell) && SectionIs(family, 0, family.Gone));
		}
		Clear();
		Section(family, 0, s + 9);
		Say(family, "destroy: above picture 8", !Destroy(family, &cell) && SectionIs(family, 0, s + 9));

		// The ends: the first end's inner neighbour is the section behind
		// it, the second end's the section ahead.
		Clear();
		Section(family, 0, family.End);
		Section(family, -ahead, s);
		Section(family, ahead, s);
		Say(family, "destroy: a whole first end is only damaged", !Destroy(family, &cell)
			&& SectionIs(family, 0, family.End + 1));
		Say(family, "destroy: the section behind the first end adjusts", SectionIs(family, -ahead, s + 5)
			&& SectionIs(family, ahead, s));
		Clear();
		Section(family, 0, family.End + 2);
		Section(family, -ahead, s);
		Section(family, ahead, s);
		Say(family, "destroy: a whole second end is only damaged", !Destroy(family, &cell)
			&& SectionIs(family, 0, family.End + 3));
		Say(family, "destroy: the section ahead of the second end adjusts", SectionIs(family, ahead, s + 4)
			&& SectionIs(family, -ahead, s));
	}
	DestroyedObjects.Count = savedDestroyed;
}

void TestDamage()
{
	for (Family const & family : Families) {
		int const s = family.Section;
		// The hit may land on any of the three cells across the bridge;
		// the middle one is found each time.
		for (int across = -1; across <= 1; ++across) {
			Clear();
			for (int along = -1; along <= 1; ++along) {
				Section(family, along, s);
			}
			CellStruct const hit = At(family, 0, across);
			Say(family, "damage: a whole section is damaged, not destroyed", !Damage(family, &hit));
			Say(family, "damage: the section under the hit, whichever cell was hit", SectionIs(family, 0, s + 6));
			Say(family, "damage: a second hit destroys it", Damage(family, &hit) && SectionIs(family, 0, family.Gone));
		}
		// The ends and a destroyed section are of the direction too.
		Clear();
		Section(family, 0, family.End);
		CellStruct const middle = At(family, 0, 0);
		Say(family, "damage: an end", !Damage(family, &middle) && SectionIs(family, 0, family.End + 1));
		Clear();
		Section(family, 0, family.Gone);
		Say(family, "damage: a destroyed section", !Damage(family, &middle) && SectionIs(family, 0, family.Gone));
		// No overlay of the kind: nothing.
		Clear();
		Cell(middle).OverlayTypeIndex = family.First - 1;
		Say(family, "damage: below the kind", !Damage(family, &middle) && Cell(middle).OverlayTypeIndex == family.First - 1);
		Cell(middle).OverlayTypeIndex = family.Last + 1;
		Say(family, "damage: above the kind", !Damage(family, &middle) && Cell(middle).OverlayTypeIndex == family.Last + 1);
	}
}

void TestTiles()
{
	MapClass & map = MapClass::Instance;
	Clear();
	// Tile 30 on an L of cells, and on one cell that touches it only
	// diagonally (which counts) and one apart from it.
	for (CellStruct const at : {CellStruct{5, 5}, CellStruct{6, 5}, CellStruct{7, 5}, CellStruct{7, 6}, CellStruct{8, 7},
			CellStruct{10, 10}}) {
		world.At(at.X, at.Y).IsoTileTypeIndex = 30;
	}
	world.At(6, 6).IsoTileTypeIndex = 31;
	CellStruct const start{5, 5};
	map.ReplaceTile(&start, 40, 0, -1, false);
	Check("replace tile: every connected cell with the old tile", world.At(5, 5).IsoTileTypeIndex == 40
		&& world.At(6, 5).IsoTileTypeIndex == 40 && world.At(7, 5).IsoTileTypeIndex == 40
		&& world.At(7, 6).IsoTileTypeIndex == 40 && world.At(8, 7).IsoTileTypeIndex == 40);
	Check("replace tile: other tiles and unconnected cells stay", world.At(6, 6).IsoTileTypeIndex == 31
		&& world.At(10, 10).IsoTileTypeIndex == 30);
	Check("replace tile: the radar hears of each", World::RadarHas(5, 5) && World::RadarHas(8, 7) && !World::RadarHas(10, 10)
		&& World::RadarCount() == 5);
	Check("replace tile: the first cell's place is redrawn", World::DirtyCount() >= 1);
	// The same tile again: nothing but the redraw.
	World::Forget();
	map.ReplaceTile(&start, 40, 0, -1, false);
	Check("replace tile: the tile it has already", World::RadarCount() == 0);

	// The flag: only from a cell whose tile cell has flag 4; it spreads
	// over the neighbours on the same tile.
	Clear();
	things.Flagged.Images[0].Flags = 4;
	things.Tiles[41].Image = things.Flagged.AsImage();
	things.Tiles[42].Image = things.Plain.AsImage();
	for (CellStruct const at : {CellStruct{5, 5}, CellStruct{6, 6}, CellStruct{7, 7}, CellStruct{10, 10}}) {
		world.At(at.X, at.Y).IsoTileTypeIndex = 41;
	}
	world.At(6, 5).IsoTileTypeIndex = 42;
	map.SetTileFlag2000(&start, true, false);
	Check("tile flag: set on the connected cells of the tile", (world.At(5, 5).Flags & 0x2000) != 0
		&& (world.At(6, 6).Flags & 0x2000) != 0 && (world.At(7, 7).Flags & 0x2000) != 0);
	Check("tile flag: not elsewhere", (world.At(6, 5).Flags & 0x2000) == 0 && (world.At(10, 10).Flags & 0x2000) == 0);
	Check("tile flag: the radar hears of each", World::RadarCount() == 3);
	World::Forget();
	map.SetTileFlag2000(&start, true, false);
	Check("tile flag: already set", World::RadarCount() == 0);
	world.At(5, 5).Flags |= 0x40;
	map.SetTileFlag2000(&start, false, false);
	Check("tile flag: cleared again, the other flags kept", world.At(5, 5).Flags == 0x40 && (world.At(7, 7).Flags & 0x2000) == 0);
	// A tile cell without flag 4, and the two "no tile" numbers.
	CellStruct const plain{6, 5};
	map.SetTileFlag2000(&plain, true, false);
	Check("tile flag: a tile without flag 4", (world.At(6, 5).Flags & 0x2000) == 0);
	world.At(6, 5).IsoTileTypeIndex = 0xFFFF;
	map.SetTileFlag2000(&plain, true, false);
	world.At(6, 5).IsoTileTypeIndex = 0xFF;
	map.SetTileFlag2000(&plain, true, false);
	Check("tile flag: no tile", (world.At(6, 5).Flags & 0x2000) == 0);
	// When it spreads the tile's flag is not asked.
	world.At(6, 5).IsoTileTypeIndex = 42;
	map.SetTileFlag2000(&plain, true, true);
	Check("tile flag: spreading sets it whatever the tile", (world.At(6, 5).Flags & 0x2000) != 0);
	Clear();
}

} // namespace

int main()
{
	// The type destructors announce the death (wave 12t), and
	// RulesClass::PointerGotInvalid hears it: rules that outlive every
	// type, never deleted.
	RulesClass::Instance = new RulesClass;
	static World theWorld;
	worldPointer = &theWorld;
	static Things theThings;
	thingsPointer = &theThings;
	for (int i = 0; i < OverlayCount; ++i) {
		things.Overlays[i].ArrayIndex = i;
		things.Overlays[i].Land = LandType::Clear;
		things.OverlayItems[i] = &things.Overlays[i];
	}
	for (int i = 0; i < TileCount; ++i) {
		things.Tiles[i].ArrayIndex = i;
		things.TileItems[i] = &things.Tiles[i];
		things.Tiles[i].Image = things.Plain.AsImage();
	}
	things.Jumpjet.JumpJet = true;
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, things.OverlayItems, OverlayCount);
	LentArray<IsometricTileTypeClass *> lentTiles(IsometricTileTypeClass::Array, things.TileItems, TileCount);
	static Watch theWatches[WatchSide * WatchSide];
	watches = theWatches;

	TestState();
	TestAdjust();
	TestEvents();
	TestDestroy();
	TestDamage();
	TestTiles();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
