// VERIFIES 0x4389F0 (BombClass::IsDeathBomb), VERIFIES 0x438A70
// (BombClass::TimeToExplode), VERIFIES 0x438A00 (GetCurrentFlickerFrame),
// VERIFIES 0x439080
// (BombListClass::AddDetector), VERIFIES 0x4390D0 (RemoveDetector) and
// VERIFIES 0x439150 (PointerGotInvalid). Expected states worked out by
// hand from the pseudocode.
#include "bomb/bombclass.h"
#include "fakes.h"
#include "bomb/bomblistclass.h"

#include "game/globals.h"
#include "rules/rulesclass.h"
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
class Techno : public FakeTechno
{
public:
	TechnoTypeClass * GetTechnoType() const override { return nullptr; }
	WeaponStruct * GetWeapon(int) override { return nullptr; }
};

} // namespace

int main()
{
	// The bomb constructor (0x4385D0) reads the rules' BombTickingSound.
	static RulesClass rules;
	RulesClass::Instance = &rules;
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

	// The flicker frame: IvanTimedDelay 60 gives a new pair of frames every
	// 10 frames since planting; IvanIconFlickerRate 4 lights the odd frame
	// while CurrentFrame % 8 is 4..7.
	rules.IvanTimedDelay = 60;
	rules.IvanIconFlickerRate = 4;
	Check("death bomb flicker frame", bomb.GetCurrentFlickerFrame() == 12);
	bomb.DeathBomb = 2;
	bomb.PlantingFrame = 96;
	Unsorted::CurrentFrame = 96;
	Check("only the value 1 is a death bomb here; frame 0 at planting", bomb.GetCurrentFlickerFrame() == 0);
	Unsorted::CurrentFrame = 100;
	Check("flicker on: odd frame", bomb.GetCurrentFlickerFrame() == 1);
	Unsorted::CurrentFrame = 103;
	Check("still on", bomb.GetCurrentFlickerFrame() == 1);
	Unsorted::CurrentFrame = 104;
	Check("flicker off", bomb.GetCurrentFlickerFrame() == 0);
	Unsorted::CurrentFrame = 106;
	Check("second tenth: frame 2", bomb.GetCurrentFlickerFrame() == 2);
	Unsorted::CurrentFrame = 117;
	Check("third tenth, flicker on: frame 5", bomb.GetCurrentFlickerFrame() == 5);
	Unsorted::CurrentFrame = 300;
	Check("capped at 11", bomb.GetCurrentFlickerFrame() == 11);
	bomb.DeathBomb = 1;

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
