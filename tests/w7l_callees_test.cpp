// VERIFIES 0x4A9720 (DisplayClass::Submit),
// VERIFIES 0x487D50 (CellClass::GetLevel),
// VERIFIES 0x49FB60 (CounterClass::GetTotal),
// VERIFIES 0x4E0E80 (VectorClass<AbstractClass *> constructor),
// VERIFIES 0x4E0410 (VectorClass<AbstractClass *>::Clear),
// VERIFIES 0x45A270 (VectorClass<ParticleSystemTypeClass const *>::Clear),
// VERIFIES 0x5251C0 (VectorClass<AnimTypeClass const *>::Clear),
// VERIFIES 0x4E0ED0 (DynamicVectorClass<FootClass *>::RemoveItem),
// VERIFIES 0x4CC680 (TrajectoryHelper::IsCliffHit),
// VERIFIES 0x4CC360 (TrajectoryHelper::GetObstacle),
// VERIFIES 0x4CC100 (TrajectoryHelper::FindFirstObstacle),
// VERIFIES 0x48AB90 (Ballistics::SpeedForRange),
// VERIFIES 0x48ABC0 (Ballistics::CanReach),
// VERIFIES 0x431060 (BeaconManagerClass::DeselectAll),
// VERIFIES 0x431090 (BeaconManagerClass::BeaconAt),
// VERIFIES 0x431170 (BeaconManagerClass::SelectedBeacon),
// VERIFIES 0x4068F0 (Runtime::ConstructArray),
// VERIFIES 0x4109C0 (AbstractTypeClass destructor),
// VERIFIES 0x410C30 (AbstractTypeClass deleting destructor) and
// VERIFIES 0x406060 (AudioController::EndLooping).
// Expected values worked out by hand from the pseudocode and the
// disassembly; the numbers of the two ballistics functions are chosen so
// that every product is exact (see the comments there).
#include "fakes.h"

#include "abstracttype/abstracttypeclass.h"
#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "beacon/beaconclass.h"
#include "beacon/beaconmanagerclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/arrayconstruct.h"
#include "runtime/vectorclass.h"
#include "trajectory/ballistics.h"
#include "trajectory/trajectoryhelper.h"
#include "w12a_typerules.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <new>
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

// An object that says which layer it belongs in and how it sorts.
class Layered : public FakeObject
{
public:
	Layered(Layer layer, int key) : Where(layer), Key(key) {}
	Layer InWhichLayer() const override { return Where; }
	int GetYSort() const override { return Key; }
	Layer Where;
	int Key;
};

class PlainType : public AbstractTypeClass
{
public:
	PlainType() = default;
	explicit PlainType(char const * id) : AbstractTypeClass(id) {}
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

void * Built[8];
int BuiltCount = 0;

void Build(void * object)
{
	Built[BuiltCount++] = object;
}

int Locks = 0;
int Unlocks = 0;

void CountLock(AudioChannelTag *)
{
	++Locks;
}

void CountUnlock(AudioChannelTag *)
{
	++Unlocks;
}

CoordStruct Centre(int x, int y, int z = 0)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, z};
}

} // namespace

int main()
{
	RulesToTheEnd(); // the overlay types' destructors tell the rules (w12a_typerules.h)
	// DisplayClass::Submit
	{
		DisplayClass display;
		for (LayerClass & layer : LayerArray) {
			layer.Clear();
		}
		Layered far(Layer::Ground, 30), near(Layer::Ground, 10), mid(Layer::Ground, 20);
		display.Submit(&far);
		display.Submit(&near);
		display.Submit(&mid);
		Check("Submit: the ground layer is kept sorted", LayerArray[2].Count == 3 && LayerArray[2].Items[0] == &near
			&& LayerArray[2].Items[1] == &mid && LayerArray[2].Items[2] == &far);
		Check("Submit: the layer is remembered", far.LastLayer == Layer::Ground && near.LastLayer == Layer::Ground);

		Layered high(Layer::Air, 30), low(Layer::Air, 10);
		display.Submit(&high);
		display.Submit(&low);
		Check("Submit: any other layer is appended to", LayerArray[3].Count == 2 && LayerArray[3].Items[0] == &high
			&& LayerArray[3].Items[1] == &low && low.LastLayer == Layer::Air);

		// An object already in a layer leaves it first.
		mid.Where = Layer::Top;
		display.Submit(&mid);
		Check("Submit: moved to its new layer", LayerArray[2].Count == 2 && LayerArray[2].Items[0] == &near
			&& LayerArray[2].Items[1] == &far && LayerArray[4].Count == 1 && LayerArray[4].Items[0] == &mid
			&& mid.LastLayer == Layer::Top);

		// No layer: taken out, put nowhere.
		near.Where = Layer::None;
		display.Submit(&near);
		Check("Submit: an object of no layer is only removed", LayerArray[2].Count == 1 && LayerArray[2].Items[0] == &far
			&& near.LastLayer == Layer::None);

		// A layer that cannot take it: LastLayer stays None.
		Layered under(Layer::Underground, 5);
		int const increment = LayerArray[0].CapacityIncrement;
		LayerArray[0].CapacityIncrement = 0;
		display.Submit(&under);
		Check("Submit: a full layer leaves the object without one", LayerArray[0].Count == 0 && under.LastLayer == Layer::None);
		LayerArray[0].CapacityIncrement = increment;
		display.Submit(&under);
		Check("Submit: and takes it once it can grow", LayerArray[0].Count == 1 && under.LastLayer == Layer::Underground);

		display.Submit(nullptr);
		Check("Submit: nothing for no object", LayerArray[0].Count == 1 && LayerArray[2].Count == 1 && LayerArray[3].Count == 2
			&& LayerArray[4].Count == 1);
		for (LayerClass & layer : LayerArray) {
			layer.Clear();
		}
	}

	// CellClass::GetLevel
	{
		CellClass cell;
		cell.Level = 3;
		Check("GetLevel: the level", cell.GetLevel() == 3);
		cell.Flags = 0x80;
		Check("GetLevel: four more with flag 0x80", cell.GetLevel() == 7);
		cell.Flags = 0x100 | 0x40;
		Check("GetLevel: no other flag counts", cell.GetLevel() == 3);
		cell.Flags = 0xFFFFFFFFu;
		cell.Level = -2;
		Check("GetLevel: the level is signed", cell.GetLevel() == 2);
	}

	// CounterClass::GetTotal
	{
		CounterClass counter;
		Check("GetTotal: 0 at first", counter.GetTotal() == 0);
		counter.Total = 17;
		Check("GetTotal: the field", counter.GetTotal() == 17);
	}

	// The vector instantiations.
	{
		AbstractClass * buffer[4] = {};
		VectorClass<AbstractClass *> borrowed(4, buffer);
		Check("VectorClass<AbstractClass *>: the caller's buffer", borrowed.Items == buffer && borrowed.Capacity == 4
			&& !borrowed.IsAllocated && borrowed.IsInitialized);
		borrowed.Clear();
		Check("Clear: a borrowed buffer stays pointed at", borrowed.Items == buffer && borrowed.Capacity == 0 && !borrowed.IsAllocated);

		VectorClass<AbstractClass *> owned(3, nullptr);
		Check("VectorClass<AbstractClass *>: its own block", owned.Items != nullptr && owned.Capacity == 3 && owned.IsAllocated);
		owned.Clear();
		Check("Clear: an owned block is freed", owned.Items == nullptr && owned.Capacity == 0 && !owned.IsAllocated);

		VectorClass<AbstractClass *> empty(0, buffer);
		Check("VectorClass<AbstractClass *>: capacity 0 takes no buffer", empty.Items == nullptr && empty.Capacity == 0 && !empty.IsAllocated);

		VectorClass<ParticleSystemTypeClass const *> particles(2, nullptr);
		particles.Clear();
		Check("VectorClass<ParticleSystemTypeClass const *>::Clear", particles.Items == nullptr && particles.Capacity == 0 && !particles.IsAllocated);

		VectorClass<AnimTypeClass const *> anims(2, nullptr);
		anims.Clear();
		Check("VectorClass<AnimTypeClass const *>::Clear", anims.Items == nullptr && anims.Capacity == 0 && !anims.IsAllocated);

		DynamicVectorClass<FootClass *> feet;
		FootClass * const a = reinterpret_cast<FootClass *>(std::uintptr_t{0x1000});
		FootClass * const b = reinterpret_cast<FootClass *>(std::uintptr_t{0x2000});
		FootClass * const c = reinterpret_cast<FootClass *>(std::uintptr_t{0x3000});
		feet.AddItem(a);
		feet.AddItem(b);
		feet.AddItem(c);
		// Only the upper bound is checked (a negative index is not asked here:
		// the executable would move the items one place down from before the
		// array).
		Check("RemoveItem: out of range", !feet.RemoveItem(3) && !feet.RemoveItem(7) && feet.Count == 3);
		Check("RemoveItem: the gap is closed", feet.RemoveItem(0) && feet.Count == 2 && feet.Items[0] == b && feet.Items[1] == c);
		Check("RemoveItem: the last one", feet.RemoveItem(1) && feet.Count == 1 && feet.Items[0] == b);
	}

	// TrajectoryHelper: a strip of map from (8, 8) to (23, 19).
	{
		static RulesClass rules;
		RulesClass * const oldRules = RulesClass::Instance;
		RulesClass::Instance = &rules;
		int const oldLevelHeight = Unsorted::LevelHeight;
		Unsorted::LevelHeight = 104;

		std::vector<CellClass *> cells(0x40000, nullptr);
		std::vector<CellClass> storage(16 * 12);
		for (int y = 8; y < 20; ++y) {
			for (int x = 8; x < 24; ++x) {
				CellClass & cell = storage[(y - 8) * 16 + (x - 8)];
				cell.MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
				cells[y * 0x200 + x] = &cell;
			}
		}
		MapClass::Instance.Cells.Items = cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
		auto At = [&](int x, int y) -> CellClass * { return cells[y * 0x200 + x]; };

		OverlayTypeClass overlays[2];
		for (int i = 0; i < 2; ++i) {
			overlays[i].ArrayIndex = i;
			OverlayTypeClass::Array.AddItem(&overlays[i]);
		}
		overlays[0].Wall = true;

		HouseClass builder;
		builder.ArrayIndex = 0;
		HouseClass shooter;
		shooter.ArrayIndex = 1;
		HouseClass * houses[2] = {&builder, &shooter};
		HouseClass ** const oldHouses = HouseClass::ArrayItems;
		HouseClass::ArrayItems = houses;

		BulletTypeClass shell;
		CellClass * const source = At(10, 10);
		CellClass * const target = At(20, 10);
		CellClass * const wall = At(15, 10);

		// IsCliffHit: four levels up from the cell before, and above the
		// source.
		{
			CellClass from, before, after;
			after.Level = 4;
			Check("IsCliffHit: four up", TrajectoryHelper::IsCliffHit(&from, &before, &after));
			after.Level = 3;
			Check("IsCliffHit: three up is none", !TrajectoryHelper::IsCliffHit(&from, &before, &after));
			after.Level = 0;
			after.Flags = 0x80;
			Check("IsCliffHit: flag 0x80 is four levels", TrajectoryHelper::IsCliffHit(&from, &before, &after));
			after.Flags = 0;
			after.Level = 6;
			before.Level = 2;
			from.Level = 6;
			Check("IsCliffHit: not above the source", !TrajectoryHelper::IsCliffHit(&from, &before, &after));
			from.Level = 5;
			Check("IsCliffHit: one above the source", TrajectoryHelper::IsCliffHit(&from, &before, &after));
		}

		// GetObstacle, walls.
		wall->OverlayTypeIndex = 0;
		wall->WallOwnerIndex = 0;
		shell.SubjectToWalls = true;
		rules.AlliedWallTransparency = false;
		Check("GetObstacle: a wall at its centre", TrajectoryHelper::GetObstacle(source, target, source, Centre(15, 10), &shell, &shooter) == wall);
		{
			// 100 leptons off the centre along the shot, and across it:
			// both paths past the 85-lepton rule give the cell.
			CoordStruct along = Centre(15, 10);
			along.X += 100;
			Check("GetObstacle: off the centre along the shot", TrajectoryHelper::GetObstacle(source, target, source, along, &shell, &shooter) == wall);
			CoordStruct across = Centre(15, 10);
			across.Y += 100;
			Check("GetObstacle: off the centre across the shot (tested twice, same answer)",
				TrajectoryHelper::GetObstacle(source, target, source, across, &shell, &shooter) == wall);
			// A shot along Y, and a diagonal one.
			Check("GetObstacle: a shot along Y", TrajectoryHelper::GetObstacle(At(15, 8), At(15, 18), At(15, 9), along, &shell, &shooter) == wall
				&& TrajectoryHelper::GetObstacle(At(15, 8), At(15, 18), At(15, 9), across, &shell, &shooter) == wall);
			Check("GetObstacle: a diagonal shot", TrajectoryHelper::GetObstacle(At(10, 10), At(18, 18), At(14, 14), across, &shell, &shooter) == wall);
		}
		Check("GetObstacle: the target's own wall does not count", TrajectoryHelper::GetObstacle(source, wall, source, Centre(15, 10), &shell, &shooter) == nullptr);
		Check("GetObstacle: a cell without a wall", TrajectoryHelper::GetObstacle(source, target, source, Centre(14, 10), &shell, &shooter) == nullptr);
		At(14, 10)->OverlayTypeIndex = 1;
		Check("GetObstacle: an overlay that is no wall", TrajectoryHelper::GetObstacle(source, target, source, Centre(14, 10), &shell, &shooter) == nullptr);
		At(14, 10)->OverlayTypeIndex = -1;
		source->Level = 1;
		Check("GetObstacle: shooting down over a wall", TrajectoryHelper::GetObstacle(source, target, source, Centre(15, 10), &shell, &shooter) == nullptr);
		target->Level = 1;
		Check("GetObstacle: level with the target", TrajectoryHelper::GetObstacle(source, target, source, Centre(15, 10), &shell, &shooter) == wall);
		source->Level = 0;
		target->Level = 0;
		rules.AlliedWallTransparency = true;
		builder.Allies = 1u << 1;
		Check("GetObstacle: an ally's wall is transparent", TrajectoryHelper::GetObstacle(source, target, source, Centre(15, 10), &shell, &shooter) == nullptr);
		builder.Allies = 0;
		Check("GetObstacle: an enemy's is not", TrajectoryHelper::GetObstacle(source, target, source, Centre(15, 10), &shell, &shooter) == wall);
		wall->WallOwnerIndex = -1;
		Check("GetObstacle: a wall of nobody", TrajectoryHelper::GetObstacle(source, target, source, Centre(15, 10), &shell, &shooter) == wall);
		wall->WallOwnerIndex = 0;
		builder.Allies = 1u << 1;
		rules.AlliedWallTransparency = false;
		Check("GetObstacle: without the rule an ally's wall stops", TrajectoryHelper::GetObstacle(source, target, source, Centre(15, 10), &shell, &shooter) == wall);
		shell.SubjectToWalls = false;
		Check("GetObstacle: a projectile walls do not stop", TrajectoryHelper::GetObstacle(source, target, source, Centre(15, 10), &shell, &shooter) == nullptr);

		// GetObstacle, cliffs: against the cell the projectile was in.
		shell.SubjectToCliffs = true;
		CellClass * const cliff = At(13, 10);
		cliff->Level = 4;
		Check("GetObstacle: a cliff", TrajectoryHelper::GetObstacle(source, target, At(12, 10), Centre(13, 10), &shell, &shooter) == cliff);
		Check("GetObstacle: a cliff is one even as the target", TrajectoryHelper::GetObstacle(source, cliff, At(12, 10), Centre(13, 10), &shell, &shooter) == cliff);
		At(12, 10)->Level = 1;
		Check("GetObstacle: three levels up is no cliff", TrajectoryHelper::GetObstacle(source, target, At(12, 10), Centre(13, 10), &shell, &shooter) == nullptr);
		At(12, 10)->Level = 0;
		source->Level = 4;
		Check("GetObstacle: no cliff from as high up", TrajectoryHelper::GetObstacle(source, target, At(12, 10), Centre(13, 10), &shell, &shooter) == nullptr);
		source->Level = 0;
		shell.SubjectToCliffs = false;
		Check("GetObstacle: a projectile cliffs do not stop", TrajectoryHelper::GetObstacle(source, target, At(12, 10), Centre(13, 10), &shell, &shooter) == nullptr);
		cliff->Level = 0;

		// FindFirstObstacle: ten steps of one cell from (10, 10) to
		// (20, 10); the wall is at step 5.
		CoordStruct const start = Centre(10, 10);
		CoordStruct const end = Centre(20, 10);
		Check("FindFirstObstacle: nothing stops this projectile", TrajectoryHelper::FindFirstObstacle(start, end, &shell, &shooter) == nullptr);
		shell.SubjectToWalls = true;
		Check("FindFirstObstacle: the wall on the way", TrajectoryHelper::FindFirstObstacle(start, end, &shell, &shooter) == wall);
		Check("FindFirstObstacle: the other way too", TrajectoryHelper::FindFirstObstacle(end, start, &shell, &shooter) == wall);
		Check("FindFirstObstacle: a wall on the target cell", TrajectoryHelper::FindFirstObstacle(start, Centre(15, 10), &shell, &shooter) == nullptr);
		Check("FindFirstObstacle: a wall behind the target", TrajectoryHelper::FindFirstObstacle(start, Centre(14, 10), &shell, &shooter) == nullptr);
		Check("FindFirstObstacle: within one cell", TrajectoryHelper::FindFirstObstacle(start, CoordStruct{start.X + 60, start.Y - 60, 0}, &shell, &shooter) == nullptr);
		// The first of two walls.
		At(17, 10)->OverlayTypeIndex = 0;
		Check("FindFirstObstacle: the first wall from either end", TrajectoryHelper::FindFirstObstacle(start, end, &shell, &shooter) == wall
			&& TrajectoryHelper::FindFirstObstacle(end, start, &shell, &shooter) == At(17, 10));
		At(17, 10)->OverlayTypeIndex = -1;
		// A diagonal: eight steps of (128, 256) from (10, 10) to (14, 18);
		// step 4 is at the centre of (12, 14).
		wall->OverlayTypeIndex = -1;
		At(12, 14)->OverlayTypeIndex = 0;
		Check("FindFirstObstacle: the longer axis sets the steps", TrajectoryHelper::FindFirstObstacle(start, Centre(14, 18), &shell, &shooter) == At(12, 14));
		At(12, 14)->OverlayTypeIndex = -1;
		// Only the cells the eight positions fall in are looked at: (10, 10),
		// (11, 11), (11, 12), (12, 13), (12, 14), (13, 15), (13, 16) and
		// (14, 17). A wall next to the line is not seen, the one at step 5 is.
		At(12, 15)->OverlayTypeIndex = 0;
		At(11, 13)->OverlayTypeIndex = 0;
		Check("FindFirstObstacle: only the sampled cells count", TrajectoryHelper::FindFirstObstacle(start, Centre(14, 18), &shell, &shooter) == nullptr);
		At(13, 15)->OverlayTypeIndex = 0;
		Check("FindFirstObstacle: step 5 of the diagonal", TrajectoryHelper::FindFirstObstacle(start, Centre(14, 18), &shell, &shooter) == At(13, 15));
		At(12, 15)->OverlayTypeIndex = -1;
		At(11, 13)->OverlayTypeIndex = -1;
		At(13, 15)->OverlayTypeIndex = -1;

		// Cliffs: against the cell of the step before.
		shell.SubjectToWalls = false;
		shell.SubjectToCliffs = true;
		for (int x = 13; x <= 20; ++x) {
			At(x, 10)->Level = 4;
		}
		Check("FindFirstObstacle: a cliff", TrajectoryHelper::FindFirstObstacle(start, end, &shell, &shooter) == At(13, 10));
		Check("FindFirstObstacle: none going down", TrajectoryHelper::FindFirstObstacle(end, start, &shell, &shooter) == nullptr);
		At(11, 10)->Level = 1;
		At(12, 10)->Level = 2;
		Check("FindFirstObstacle: a rise of two levels a step", TrajectoryHelper::FindFirstObstacle(start, end, &shell, &shooter) == nullptr);

		HouseClass::ArrayItems = oldHouses;
		OverlayTypeClass::Array.Clear();
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
		Unsorted::LevelHeight = oldLevelHeight;
		RulesClass::Instance = oldRules;
	}

	// Ballistics. SpeedForRange is sqrt(range * gravity * 1.2) cut to an
	// integer: sqrt(1440) = 37.9, sqrt(60) = 7.7, sqrt(120000) = 346.4, all
	// far from an integer, so the table square root's last digits do not
	// matter.
	Check("SpeedForRange: 1200 at gravity 1", Ballistics::SpeedForRange(1200, 1.0) == 37);
	Check("SpeedForRange: 100 at gravity 0.5", Ballistics::SpeedForRange(100, 0.5) == 7);
	Check("SpeedForRange: 20000 at gravity 5", Ballistics::SpeedForRange(20000, 5.0) == 346);
	Check("SpeedForRange: no range", Ballistics::SpeedForRange(0, 1.0) == 0);

	// CanReach: v^4 - 2 v^2 h g - g^2 d^2 >= 0 decides (the second part
	// cannot fail for finite numbers once it holds). All products below
	// are whole numbers.
	Check("CanReach: 100 a tick reaches 1000", Ballistics::CanReach(100, 1000, 0, 1.0)); // 1e8 - 1e6
	Check("CanReach: 10 a tick does not", !Ballistics::CanReach(10, 1000, 0, 1.0));     // 1e4 - 1e6
	Check("CanReach: exactly in reach", Ballistics::CanReach(10, 100, 0, 1.0));          // 1e4 - 1e4 = 0
	Check("CanReach: one lepton farther", !Ballistics::CanReach(10, 101, 0, 1.0));       // 1e4 - 10201
	Check("CanReach: a lower target is nearer", Ballistics::CanReach(10, 101, -50, 1.0)); // 1e4 + 1e4 - 10201
	Check("CanReach: a higher one farther", !Ballistics::CanReach(10, 100, 1, 1.0));     // 1e4 - 200 - 1e4
	Check("CanReach: straight up within reach", Ballistics::CanReach(100, 0, 4999, 1.0)); // 1e8 - 9.998e7 - 1e-6
	Check("CanReach: straight up too high", !Ballistics::CanReach(100, 0, 5000, 1.0));    // 1e8 - 1e8 - 1e-6
	Check("CanReach: no gravity reaches anything", Ballistics::CanReach(1, 100000, 100000, 0.0));
	Check("CanReach: not a number", !Ballistics::CanReach(100, 1000, 0, std::nan("")));

	// BeaconManagerClass
	{
		BeaconManagerClass manager;
		auto Make = [](int x, int y, int z, unsigned char flags, int house) {
			BeaconClass * const beacon = new (::operator new(sizeof(BeaconClass))) BeaconClass;
			beacon->Coord = CoordStruct{x, y, z};
			beacon->Bitfield = flags;
			beacon->HouseID = house;
			return beacon;
		};
		BeaconClass * const plain = Make(1000, 1000, 0, 1, 0);
		BeaconClass * const picked = Make(1100, 1000, 0, 3, 1);
		BeaconClass * const other = Make(5000, 5000, 300, 2, 3);
		manager.Beacons[0][1] = plain;
		manager.Beacons[1][0] = picked;
		manager.Beacons[3][2] = other;

		// Nothing counted as allocated: nothing is looked at.
		Check("BeaconAt: no beacons counted", manager.BeaconAt(1000, 1000, 0) == nullptr);
		Check("SelectedBeacon: no beacons counted", manager.SelectedBeacon(-1) == nullptr);
		manager.DeselectAll();
		Check("DeselectAll: no beacons counted", picked->Bitfield == 3 && other->Bitfield == 2);

		manager.AllocatedCount = 3;
		Check("BeaconAt: on it", manager.BeaconAt(1000, 1000, 0) == plain);
		Check("BeaconAt: the first in house order of two in reach", manager.BeaconAt(1050, 1000, 0) == plain);
		Check("BeaconAt: only the second in reach", manager.BeaconAt(1200, 1000, 0) == picked);
		Check("BeaconAt: 120 leptons off", manager.BeaconAt(880, 1000, 0) == plain);
		Check("BeaconAt: 140 leptons off", manager.BeaconAt(860, 1000, 0) == nullptr);
		Check("BeaconAt: height counts", manager.BeaconAt(5000, 5000, 0) == nullptr && manager.BeaconAt(5000, 5060, 250) == other);

		Check("SelectedBeacon: any house", manager.SelectedBeacon(-1) == picked);
		Check("SelectedBeacon: of a house", manager.SelectedBeacon(3) == other && manager.SelectedBeacon(1) == picked);
		Check("SelectedBeacon: a house with none selected", manager.SelectedBeacon(0) == nullptr && manager.SelectedBeacon(2) == nullptr);

		manager.DeselectAll();
		Check("DeselectAll: flag 2 off, the rest kept", plain->Bitfield == 1 && picked->Bitfield == 1 && other->Bitfield == 0);
		Check("SelectedBeacon: none after DeselectAll", manager.SelectedBeacon(-1) == nullptr);
		manager.Reset();
	}

	// Runtime::ConstructArray
	{
		char block[32];
		BuiltCount = 0;
		Runtime::ConstructArray(block, 8, 3, Build);
		Check("ConstructArray: one call per object, in order", BuiltCount == 3 && Built[0] == block && Built[1] == block + 8
			&& Built[2] == block + 16);
		BuiltCount = 0;
		Runtime::ConstructArray(block, 8, 0, Build);
		Runtime::ConstructArray(block, 8, -5, Build);
		Check("ConstructArray: no call for a count of 0 or less", BuiltCount == 0);
	}

	// AbstractTypeClass: the destructor takes the type out of the array.
	{
		int const before = AbstractTypeClass::Array.Count;
		{
			PlainType first("W7LFIRST");
			PlainType * const second = new PlainType("W7LSECOND");
			PlainType third("W7LTHIRD");
			Check("types are appended", AbstractTypeClass::Array.Count == before + 3);
			{
				PlainType fourth("W7LFOURTH");
				Check("a fourth", AbstractTypeClass::Array.Count == before + 4 && AbstractTypeClass::Array.Items[before + 3] == &fourth);
			}
			Check("destructor: the last one leaves", AbstractTypeClass::Array.Count == before + 3
				&& AbstractTypeClass::Array.Items[before + 2] == &third);
			delete second;
			Check("deleting destructor: one in the middle leaves, the gap closes", AbstractTypeClass::Array.Count == before + 2
				&& AbstractTypeClass::Array.Items[before] == &first && AbstractTypeClass::Array.Items[before + 1] == &third);
			{
				// A type that is not in the array changes nothing.
				PlainType unlisted;
			}
			Check("destructor: a type not in the array", AbstractTypeClass::Array.Count == before + 2);
		}
		Check("destructor: all gone", AbstractTypeClass::Array.Count == before);
	}

	// AudioController::EndLooping
	{
		int const oldStarted = AudioController::SystemStarted;
		AudioController::SystemStarted = 1;
		AudioEventClassTag looping;
		looping.Control = AudioEventClassTag::ControlLoop | 0x8;
		AudioEventClassTag counted;
		counted.Control = AudioEventClassTag::ControlLoop;
		counted.Loop = 3;
		AudioEventClassTag once;
		once.Control = 0x8;

		AudioDriverTag driver;
		driver.Lock = CountLock;
		driver.Unlock = CountUnlock;

		{
			// A looping sound without a channel: marked as ending.
			AudioEventTag event;
			event.Type = &looping;
			event.Stamp = 7;
			AudioController handle;
			handle.SetEvent(&event, nullptr);
			handle.EndLooping();
			Check("EndLooping: a looping sound ends", event.Flags == 0x60 && handle.Event == nullptr && handle.EventType == nullptr);
		}
		{
			// Through its channel: between Lock and Unlock.
			AudioEventTag event;
			event.Type = &looping;
			event.Stamp = 7;
			event.Flags = 0x2;
			AudioChannelTag channel;
			channel.Driver = &driver;
			channel.Event = &event;
			event.Channel = &channel;
			AudioController handle;
			handle.SetEvent(&event, nullptr);
			Locks = 0;
			Unlocks = 0;
			handle.EndLooping();
			Check("EndLooping: the channel is locked for it", event.Flags == 0x62 && Locks == 1 && Unlocks == 1
				&& handle.Event == nullptr && handle.EventType == nullptr);

			// A channel that plays something else is left alone.
			AudioEventTag elsewhere;
			channel.Event = &elsewhere;
			event.Flags = 0;
			handle.SetEvent(&event, nullptr);
			handle.EndLooping();
			Check("EndLooping: a channel playing another event", event.Flags == 0x60 && Locks == 1 && Unlocks == 1);

			// Already ending: nothing more, but the handle lets go.
			event.Flags = 0x20;
			channel.Event = &event;
			handle.SetEvent(&event, nullptr);
			handle.EndLooping();
			Check("EndLooping: an event that is ending already", event.Flags == 0x20 && Locks == 1 && handle.Event == nullptr
				&& handle.EventType == nullptr);
			handle.Event = nullptr;
		}
		{
			// A sound that does not loop for ever keeps playing; quirk:
			// the handle keeps the event and forgets only the type.
			AudioEventTag event;
			event.Type = &once;
			event.Stamp = 9;
			AudioController handle;
			handle.SetEvent(&event, nullptr);
			handle.EndLooping();
			Check("EndLooping: a sound that does not loop", event.Flags == 0 && handle.Event == &event && handle.EventType == nullptr);
			event.Type = &counted;
			handle.SetEvent(&event, nullptr);
			handle.EndLooping();
			Check("EndLooping: a sound that loops a number of times", event.Flags == 0 && handle.Event == &event && handle.EventType == nullptr);

			// An event that changed hands (another stamp) is forgotten.
			event.Type = &looping;
			handle.SetEvent(&event, nullptr);
			event.Stamp = 10;
			handle.EndLooping();
			Check("EndLooping: an event that changed hands", event.Flags == 0 && handle.Event == nullptr && handle.EventType == nullptr);

			// Sound system down, or a handle that is not its own: only the
			// type is forgotten.
			event.Stamp = 11;
			handle.SetEvent(&event, nullptr);
			AudioController::SystemStarted = 0;
			handle.EndLooping();
			Check("EndLooping: sound system down", event.Flags == 0 && handle.Event == &event && handle.EventType == nullptr);
			AudioController::SystemStarted = 1;
			handle.SetEvent(&event, nullptr);
			handle.AudioIndex = nullptr;
			handle.EndLooping();
			Check("EndLooping: a handle without the index", event.Flags == 0 && handle.Event == &event && handle.EventType == nullptr);
			handle.Event = nullptr;
		}
		AudioController::SystemStarted = oldStarted;
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
