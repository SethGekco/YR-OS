// VERIFIES 0x71AD40
// VERIFIES 0x71AE50
// TemporalClass::JustLetGo and TemporalClass::CanWarpTarget. Expected
// values by hand from the pseudocode.
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "map/mapclass.h"
#include "temporal/temporalclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <vector>
#include "w12a_typerules.h"

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Cleared(TemporalClass const & t)
{
	return t.Target == nullptr && t.PrevTemporal == nullptr && t.NextTemporal == nullptr && t.SourceSW == nullptr
		&& t.unknown_pointer_38 == nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // unit types die announcing themselves to the rules (0x748190)
	FakeTechno owner(AbstractType::Infantry);

	// 0x71AD40: alone on a target. Unlike LetGo, nothing is redrawn and no
	// house rechecks anything: the target is only released.
	{
		FakeTechno target(AbstractType::Unit);
		target.InLimbo = false;
		target.IsOnMap = true;
		target.BeingWarpedOut = true;
		TemporalClass weapon(&owner);
		weapon.Target = &target;
		weapon.unknown_pointer_38 = &owner;
		weapon.SourceSW = reinterpret_cast<SuperClass *>(&owner);
		target.TemporalTargetingMe = &weapon;
		weapon.JustLetGo();
		Check("JustLetGo releases the target", !target.BeingWarpedOut && target.TemporalTargetingMe == nullptr);
		Check("JustLetGo does not mark the target", !target.NeedsRedraw);
		Check("JustLetGo clears the weapon", Cleared(weapon));
	}

	// Without a target only the links and the two pointers are cleared.
	{
		TemporalClass weapon(&owner);
		weapon.unknown_pointer_38 = &owner;
		weapon.JustLetGo();
		Check("JustLetGo without a target", Cleared(weapon));
	}

	// The middle of a chain: both neighbors are detached, and each of them
	// lets go of its own target on the way.
	{
		FakeTechno target(AbstractType::Unit);
		FakeTechno before(AbstractType::Unit);
		FakeTechno after(AbstractType::Unit);
		target.BeingWarpedOut = true;
		before.BeingWarpedOut = true;
		after.BeingWarpedOut = true;
		TemporalClass first(&owner);
		TemporalClass middle(&owner);
		TemporalClass last(&owner);
		first.NextTemporal = &middle;
		middle.PrevTemporal = &first;
		middle.NextTemporal = &last;
		last.PrevTemporal = &middle;
		first.Target = &before;
		before.TemporalTargetingMe = &first;
		middle.Target = &target;
		target.TemporalTargetingMe = &middle;
		last.Target = &after;
		after.TemporalTargetingMe = &last;
		middle.JustLetGo();
		Check("chain: the middle is cleared", Cleared(middle));
		Check("chain: its target is released", !target.BeingWarpedOut && target.TemporalTargetingMe == nullptr);
		Check("chain: the one before is detached", Cleared(first) && !before.BeingWarpedOut
			&& before.TemporalTargetingMe == nullptr);
		Check("chain: the one after is detached", Cleared(last) && !after.BeingWarpedOut
			&& after.TemporalTargetingMe == nullptr);
	}

	// A neighbor that does not point back keeps its own link over the
	// unlinking step, and loses it in its Detach all the same; what it
	// pointed at is detached with it.
	{
		TemporalClass stray(&owner);
		TemporalClass other(&owner);
		TemporalClass weapon(&owner);
		FakeTechno held(AbstractType::Unit);
		held.BeingWarpedOut = true;
		other.Target = &held;
		held.TemporalTargetingMe = &other;
		stray.NextTemporal = &other; // not the weapon
		weapon.PrevTemporal = &stray;
		weapon.JustLetGo();
		Check("stray neighbor: the weapon is cleared", Cleared(weapon));
		Check("stray neighbor: detached with what it pointed at", Cleared(stray) && Cleared(other)
			&& !held.BeingWarpedOut && held.TemporalTargetingMe == nullptr);
	}

	// 0x71AE50.
	{
		std::vector<CellClass> storage(512 * 8);
		std::vector<CellClass *> cells(storage.size());
		for (std::size_t i = 0; i < storage.size(); ++i) {
			storage[i].MapCoords = CellStruct{short(i % 512), short(i / 512)};
			cells[i] = &storage[i];
		}
		CellClass ** const savedItems = MapClass::Instance.Cells.Items;
		int const savedCapacity = MapClass::Instance.Cells.Capacity;
		bool const savedActive = Game::IsActive;
		int const savedFrame = Unsorted::CurrentFrame;
		MapClass::Instance.Cells.Items = cells.data();
		MapClass::Instance.Cells.Capacity = int(cells.size());
		Game::IsActive = true;
		Unsorted::CurrentFrame = 1000;

		TemporalClass weapon(&owner);
		Check("CanWarpTarget: nothing", !weapon.CanWarpTarget(nullptr));

		UnitTypeClass tankType;
		FakeUnit tank;
		tank.Type = &tankType;
		tank.InLimbo = false;
		tank.Location = CoordStruct{20 * 256 + 128, 3 * 256 + 128, 0};
		TechnoClass * links[1] = {nullptr};
		tank.RadioLinks.Items = links;
		tank.RadioLinks.Capacity = 1;

		tankType.Warpable = false;
		Check("CanWarpTarget: a type that cannot be warped", !weapon.CanWarpTarget(&tank));
		tankType.Warpable = true;
		Check("CanWarpTarget: a plain unit", weapon.CanWarpTarget(&tank));

		// Iron curtain: 30 frames from frame 1000.
		tank.IronCurtainTimer.StartTime = 1000;
		tank.IronCurtainTimer.TimeLeft = 30;
		Check("CanWarpTarget: under the iron curtain", !weapon.CanWarpTarget(&tank));
		Unsorted::CurrentFrame = 1030;
		Check("CanWarpTarget: the curtain has run out", weapon.CanWarpTarget(&tank));
		Unsorted::CurrentFrame = 1000;
		tank.IronCurtainTimer.StartTime = -1;
		tank.IronCurtainTimer.TimeLeft = 0;

		// In radio contact with a weapons factory that stands on its cell.
		BuildingTypeClass factoryType;
		factoryType.WeaponsFactory = true;
		FakeBuilding factory;
		factory.Type = &factoryType;
		links[0] = &factory;
		CellClass & cell = storage[3 * 512 + 20];
		Check("CanWarpTarget: the factory is elsewhere", weapon.CanWarpTarget(&tank));
		cell.FirstObject = &factory;
		Check("CanWarpTarget: inside its weapons factory", !weapon.CanWarpTarget(&tank));

		// The contact must be the building on the cell.
		FakeBuilding neighbor;
		neighbor.Type = &factoryType;
		cell.FirstObject = &neighbor;
		Check("CanWarpTarget: another building on the cell", weapon.CanWarpTarget(&tank));
		cell.FirstObject = &factory;

		// A building that is no weapons factory does not protect it.
		factoryType.WeaponsFactory = false;
		Check("CanWarpTarget: on a building that is no factory", weapon.CanWarpTarget(&tank));
		factoryType.WeaponsFactory = true;

		// Only units are asked: the same contact on infantry changes nothing.
		FakeTechno soldier(AbstractType::Infantry);
		soldier.TypePtr = &tankType;
		soldier.Location = tank.Location;
		soldier.RadioLinks.Items = links;
		soldier.RadioLinks.Capacity = 1;
		Check("CanWarpTarget: infantry in contact with the factory", weapon.CanWarpTarget(&soldier));
		soldier.RadioLinks.Items = nullptr;
		soldier.RadioLinks.Capacity = 0;

		// A contact that is no building.
		links[0] = &soldier;
		Check("CanWarpTarget: in contact with a soldier", weapon.CanWarpTarget(&tank));

		cell.FirstObject = nullptr;
		tank.RadioLinks.Items = nullptr;
		tank.RadioLinks.Capacity = 0;
		MapClass::Instance.Cells.Items = savedItems;
		MapClass::Instance.Cells.Capacity = savedCapacity;
		Game::IsActive = savedActive;
		Unsorted::CurrentFrame = savedFrame;
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
