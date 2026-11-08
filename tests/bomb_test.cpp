// VERIFIES 0x4389F0 (BombClass::IsDeathBomb), VERIFIES 0x438A70
// (BombClass::TimeToExplode), VERIFIES 0x439080
// (BombListClass::AddDetector), VERIFIES 0x4390D0 (RemoveDetector) and
// VERIFIES 0x439150 (PointerGotInvalid). Expected states worked out by
// hand from the pseudocode.
#include "bomb/bombclass.h"
#include "bomb/bomblistclass.h"

#include "game/globals.h"
#include "techno/technoclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// TechnoClass is abstract; the test only needs addresses.
class Techno : public TechnoClass
{
public:
	TechnoTypeClass * GetTechnoType() const override { return nullptr; }
	WeaponStruct * GetWeapon(int) override { return nullptr; }
};

} // namespace

int main()
{
	BombClass bomb;
	bomb.DetonationFrame = 100;
	Unsorted::CurrentFrame = 100;
	Check("not a death bomb", !bomb.IsDeathBomb());
	Check("at the detonation frame: not yet", !bomb.TimeToExplode());
	Unsorted::CurrentFrame = 101;
	Check("past the detonation frame", bomb.TimeToExplode());
	bomb.Harmless = true;
	Check("harmless never explodes", !bomb.TimeToExplode());
	bomb.Harmless = false;
	bomb.DeathBomb = 1;
	Check("death bomb", bomb.IsDeathBomb() && !bomb.TimeToExplode());

	// The list
	Techno ivan;
	Techno dog;
	Techno other;
	BombListClass list;
	list.AddDetector(&dog);
	list.AddDetector(&other);
	Check("detectors added", list.Detectors.Count == 2 && list.Detectors.Items[0] == &dog);
	list.RemoveDetector(&ivan);
	Check("remove an unknown detector", list.Detectors.Count == 2);
	list.RemoveDetector(&dog);
	Check("remove a detector", list.Detectors.Count == 1 && list.Detectors.Items[0] == &other);

	BombClass planted;
	planted.Owner = &ivan;
	BombClass another;
	another.Owner = &other;
	list.Bombs.AddItem(&bomb);
	list.Bombs.AddItem(&planted);
	list.Bombs.AddItem(&another);
	list.PointerGotInvalid(reinterpret_cast<AbstractClass *>(&ivan));
	Check("the planter is forgotten", planted.Owner == nullptr && another.Owner == &other && list.Bombs.Count == 3);
	Check("detectors are not searched", list.Detectors.Count == 1);
	list.PointerGotInvalid(&planted);
	Check("an invalid bomb leaves the list", list.Bombs.Count == 2 && list.Bombs.Items[0] == &bomb && list.Bombs.Items[1] == &another);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
