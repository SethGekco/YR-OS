// CellClass: bridges blown up and laid down. 0x47E040 and 0x47E470 are
// converted from the disassembly (the pseudocode's flag arithmetic was
// checked against it instruction by instruction); the two are the same
// instructions twice.
#include "cell/cellclass.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "game/globals.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "pending/seams_lower.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"

namespace {

// MapClass +0xD4 (YRpp: CellStructs1), a DynamicVectorClass<CellStruct>
// the bridge code appends blown-up cells to: map/mapclass.h (the middle
// range's) does not declare it yet. MERGE: the append takes effect once it
// does.
template<class Map>
void Note_Blown_Bridge_Cell(Map & map, CellStruct const & cell)
{
	if constexpr (requires { map.CellStructs1.AddItem(cell); }) {
		map.CellStructs1.AddItem(cell);
	} else {
		(void)map;
		(void)cell;
	}
}

// 1 / 0x7FFFFFFE as the executable holds it (0x7E3570).
constexpr double RandomScale = 4.656612877414201e-10;

} // namespace

// gamemd 0x47DD70 CellClass::BlowUpBridge()
void CellClass::BlowUpBridge()
{
	if (Unsorted::ArmageddonMode) { // 0xA8ED6B
		return;
	}
	// What stands under the bridge takes its own health in damage: the
	// health field itself is handed over as the amount.
	ObjectClass * next = FirstObject;
	while (ObjectClass * const object = next) {
		next = object->NextObject;
		object->ReceiveDamage(&object->Health, 0, RulesClass::Instance->C4Warhead, nullptr, true, true, nullptr); // slot 91
	}
	// What stood on it falls (slot 59).
	next = AltObject;
	while (ObjectClass * const object = next) {
		next = object->NextObject;
		Seam::ObjectClass_DropAsBomb(object);
	}
	Note_Blown_Bridge_Cell(MapClass::Instance, MapCoords);

	RulesClass const & rules = *RulesClass::Instance;
	Randomizer & random = ScenarioClass::Instance->Random;
	if (rules.BridgeExplosions.Count <= 0) { // +0x168
		return;
	}
	// 95 times in 100.
	if (!(FPU::Chop_Multiply(random.RandomRanged(0, 0x7FFFFFFE), RandomScale) < 0.95)) {
		return;
	}
	// The cell's centre at bridge height, moved up to 25 leptons either
	// way in X and Y.
	CoordStruct at{MapCoords.X * 256 + 0x80, MapCoords.Y * 256 + 0x80,
		Level * Unsorted::LevelHeight + Unsorted::BridgeHeight}; // 0x89E7C0, 0x89E7B4
	auto const jitter = [&random](int base) {
		double const unit = FPU::Chop_Multiply(random.RandomRanged(0, 0x7FFFFFFE), RandomScale);
		return FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Subtract(unit, 0.5), 50.0), base));
	};
	at.X = jitter(at.X);
	at.Y = jitter(at.Y);
	// Every second time a piece of metallic debris as well.
	if (FPU::Chop_Multiply(random.RandomRanged(0, 0x7FFFFFFE), RandomScale) < 0.5) {
		// Deliberate: with an empty debris list nothing is drawn or made
		// (the original picks from the empty list).
		if (rules.MetallicDebris.Count > 0 && GameNewWorks<AnimClass>) { // +0x14C
			int const pick = random.RandomRanged(0, rules.MetallicDebris.Count - 1);
			GameNew<AnimClass>(rules.MetallicDebris.Items[pick], at, 0, 1, 0x600u, 0, false);
		}
	}
	if (GameNewWorks<AnimClass>) {
		int const delay = random.RandomRanged(1, 5);
		int const pick = random.RandomRanged(0, rules.BridgeExplosions.Count - 1);
		GameNew<AnimClass>(rules.BridgeExplosions.Items[pick], at, delay, 1, 0x600u, 0, false);
	}
}

// The body of 0x47E040 and 0x47E470.
void CellClass::LayBridgeSpan(int direction, bool intact)
{
	// The flag bits a standing bridge sets, by cell (see the header).
	unsigned const owner7 = intact ? 0x80u : 0u;       // BridgeOwner
	unsigned const head8 = intact ? 0x100u : 0u;       // BridgeHead
	unsigned const bit9 = intact ? 0x200u : 0u;        // YRpp: Unknown_200
	unsigned const body10 = intact ? 0u : 0x400u;      // BridgeBody: set for a span that is down
	unsigned const dir11 = direction == 0 ? 0x800u : 0u; // YRpp: BridgeDir
	unsigned const bit12 = intact ? 0x1000u : 0u;      // YRpp: PixelFX
	unsigned const air16 = intact ? 0x10000u : 0u;     // DrawDarkenIfInAir
	unsigned char const frame = static_cast<unsigned char>(direction != 0 ? 9 : 0);
	CellClass * const owner = intact ? this : nullptr;

	auto const step = [](CellClass * from, unsigned facing) {
		CellStruct const & offset = Unsorted::AdjacentCell[facing & 7]; // 0x89F688
		CellStruct const where{static_cast<short>(from->MapCoords.X + offset.X),
			static_cast<short>(from->MapCoords.Y + offset.Y)};
		return MapClass::Instance.GetCellAt(where);
	};
	// The overlay frame of a standing span; a span that is down shows
	// frame 0 and blows up.
	auto const finish = [intact, frame](CellClass * cell) {
		if (intact) {
			cell->OverlayData = frame;
		} else {
			cell->OverlayData = 0;
			cell->BlowUpBridge();
		}
		RadarClass::Instance.QueueCell(&cell->MapCoords);
	};

	OverlayData = frame;
	Flags = (Flags & ~0x11F80u) | owner7 | head8 | bit9 | body10 | dir11 | bit12 | air16;
	finish(this);

	// Two more cells along the direction. (A direction of 8 or more
	// stays on the same cell.)
	bool const steps = static_cast<unsigned>(direction) < 8;
	CellClass * const second = steps ? step(this, static_cast<unsigned>(direction)) : this;
	second->BridgeOwnerCell = owner; // +0x2C
	second->Flags = (second->Flags & ~0x11F00u) | head8 | bit9 | body10 | dir11 | bit12 | air16;
	finish(second);

	CellClass * const third = steps ? step(second, static_cast<unsigned>(direction)) : second;
	third->BridgeOwnerCell = owner;
	// Bit 0x200 is cleared here and not set again.
	third->Flags = (third->Flags & ~0x11F00u) | head8 | body10 | dir11 | bit12 | air16;
	finish(third);

	// The cell after those only takes bit 0x1000.
	CellClass * const beyond = steps ? step(third, static_cast<unsigned>(direction)) : third;
	beyond->Flags = (beyond->Flags & ~0x1000u) | bit12;

	// The cell behind this one: as the second, without bit 0x1000.
	CellClass * const behind = step(this, static_cast<unsigned>(direction - 4) & 7);
	behind->BridgeOwnerCell = owner;
	behind->Flags = (behind->Flags & ~0x11F00u) | head8 | bit9 | body10 | dir11 | air16;
	finish(behind);

	// For direction 6 the cell east of that one joins.
	if (direction == 6) {
		CellClass * const side = step(behind, 2);
		side->BridgeOwnerCell = owner;
		side->Flags = (side->Flags & ~0x10000u) | air16;
	}
}

// gamemd 0x47E040 CellClass::LayBridge(int, bool) (?)
void CellClass::LayBridge(int direction, bool intact)
{
	LayBridgeSpan(direction, intact);
}

// gamemd 0x47E470 CellClass::LayWoodBridge(int, bool) (?)
void CellClass::LayWoodBridge(int direction, bool intact)
{
	LayBridgeSpan(direction, intact);
}
