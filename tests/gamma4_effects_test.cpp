// Library Gamma 4 (Ares 0.4), part D (gamma4effects.cpp): AttachEffect.
// The warhead's effect is attached as BulletClass::Detonate's hook does,
// the frames run through TechnoClass::Update's hook, the speed through
// FootClass::GetCurrentSpeed; the other multiplier reads (Fire,
// EstimateDamage, ReceiveDamage) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma4.h"
#include "library/library.h"
#include "trigger/destroyedobjects.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

using namespace Library::Gamma4;

WarheadTypeClass & Warhead(char const * id)
{
	WarheadTypeClass & warhead = *new WarheadTypeClass; // kept, as the other tests' types
	std::strcpy(warhead.ID, id);
	for (double & verse : warhead.Verses) {
		verse = 1.0;
	}
	warhead.CellSpread = 1.0f;
	return warhead;
}

void Frames(TechnoClass & techno, int count)
{
	for (int i = 0; i < count; ++i) {
		Update_Effects(&techno);
	}
}

void TestWarheads(World & world)
{
	world.Reset();
	static UnitTypeClass tank;
	std::strcpy(tank.ID, "G4TANK");
	WarheadTypeClass & boost = Warhead("G4BOOST");
	WarheadTypeClass & stack = Warhead("G4STACK");
	WarheadTypeClass & forever = Warhead("G4FOREVER");
	WarheadTypeClass & armored = Warhead("G4ARMORED");
	armored.Verses[0] = 0.0;
	CCINIClass ini;
	ini.WriteString("G4BOOST", "AttachEffect.Duration", "3");
	ini.WriteString("G4BOOST", "AttachEffect.ArmorMultiplier", "2.0");
	ini.WriteString("G4BOOST", "AttachEffect.FirepowerMultiplier", "1.5");
	ini.WriteString("G4BOOST", "AttachEffect.SpeedMultiplier", "0.5");
	ini.WriteString("G4STACK", "AttachEffect.Duration", "5");
	ini.WriteString("G4STACK", "AttachEffect.ArmorMultiplier", "2.0");
	ini.WriteString("G4STACK", "AttachEffect.Cumulative", "yes");
	ini.WriteString("G4FOREVER", "AttachEffect.Duration", "-1");
	ini.WriteString("G4FOREVER", "AttachEffect.ArmorMultiplier", "0");
	ini.WriteString("G4FOREVER", "AttachEffect.Cloakable", "yes");
	ini.WriteString("G4ARMORED", "AttachEffect.Duration", "5");

	FakeUnit a;
	a.Type = &tank;
	FakeUnit far;
	far.Type = &tank;
	Place(a, Centre(5, 5));
	Place(far, Centre(12, 12));

	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	Library::Read_Warhead_Type(&boost, &ini);
	Apply_Effects(&boost, Centre(5, 5), nullptr);
	Check("gamma3: none", Effect_Count(&a) == 0 && Effect_Armor(&a) == 1.0);

	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	Library::Read_Warhead_Type(&boost, &ini);
	Library::Read_Warhead_Type(&stack, &ini);
	Library::Read_Warhead_Type(&forever, &ini);
	Library::Read_Warhead_Type(&armored, &ini);
	Apply_Effects(&boost, Centre(5, 5), nullptr);
	Check("gamma4: on what it reaches", Effect_Count(&a) == 1 && Effect_Count(&far) == 0);
	Check("gamma4: the multipliers", Effect_Armor(&a) == 2.0 && Effect_Firepower(&a) == 1.5 && Effect_Speed(&a) == 0.5
		&& Effect_Armor(&far) == 1.0);
	Frames(a, 2);
	Apply_Effects(&boost, Centre(5, 5), nullptr);
	Check("gamma4: one at a time, started again", Effect_Count(&a) == 1);
	Frames(a, 2);
	Check("gamma4: still at work", Effect_Count(&a) == 1);
	Frames(a, 1);
	Check("gamma4: ended after its frames", Effect_Count(&a) == 0 && Effect_Armor(&a) == 1.0 && Effect_Speed(&a) == 1.0);

	Apply_Effects(&stack, Centre(5, 5), nullptr);
	Apply_Effects(&stack, Centre(5, 5), nullptr);
	Check("gamma4: Cumulative= stacks", Effect_Count(&a) == 2 && Effect_Armor(&a) == 4.0);
	a.BeingWarpedOut = true;
	Frames(a, 10);
	Check("gamma4: no time under a temporal weapon", Effect_Count(&a) == 2);
	a.BeingWarpedOut = false;
	a.InLimbo = true;
	Frames(a, 10);
	Check("gamma4: nor in limbo", Effect_Count(&a) == 2);
	a.InLimbo = false;
	Frames(a, 5);
	Check("gamma4: both end", Effect_Count(&a) == 0);

	Apply_Effects(&armored, Centre(5, 5), nullptr);
	Check("gamma4: nothing at a Verses of 0%", Effect_Count(&a) == 0);

	bool const cloakable = a.Cloakable;
	Apply_Effects(&forever, Centre(5, 5), nullptr);
	Frames(a, 200);
	Check("gamma4: -1 for ever, an armour of 0 not taken", Effect_Count(&a) == 1 && Effect_Armor(&a) == 1.0);
	Check("gamma4: Cloakable=", a.Cloakable);
	Forget_Effects(&a);
	Check("gamma4: forgotten with the unit", Effect_Count(&a) == 0);
	a.Cloakable = cloakable;
	Library::Clear();
	Check("gamma4: Clear forgets", Effect_Count(&far) == 0);
}

void TestOwn(World & world)
{
	world.Reset();
	static UnitTypeClass renewed;
	std::strcpy(renewed.ID, "G4RENEWED");
	renewed.Speed = 8;
	static UnitTypeClass once;
	std::strcpy(once.ID, "G4ONCE");
	CCINIClass ini;
	ini.WriteString("G4RENEWED", "AttachEffect.Duration", "2");
	ini.WriteString("G4RENEWED", "AttachEffect.Delay", "1");
	ini.WriteString("G4RENEWED", "AttachEffect.SpeedMultiplier", "0.5");
	ini.WriteString("G4RENEWED", "AttachEffect.Cloakable", "yes");
	ini.WriteString("G4ONCE", "AttachEffect.Duration", "1");
	ini.WriteString("G4ONCE", "AttachEffect.Delay", "-1");

	FakeUnit a;
	a.Type = &renewed;
	FakeUnit b;
	b.Type = &once;
	Place(a, Centre(5, 5));
	Place(b, Centre(6, 6));
	a.SpeedPercentage = 1.0; // full speed (the movement code's)
	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	Library::Read_Techno_Type(&renewed, &ini);
	Library::Read_Techno_Type(&once, &ini);
	int const plain = a.GetCurrentSpeed();
	Frames(a, 1);
	Check("own: from the first frame", Effect_Count(&a) == 1 && a.Cloakable);
	Check("own: the speed", a.GetCurrentSpeed() * 2 == plain && plain > 0);
	Frames(a, 1);
	Check("own: frame 2", Effect_Count(&a) == 1);
	Frames(a, 1);
	Check("own: ended", Effect_Count(&a) == 0 && !a.Cloakable && a.GetCurrentSpeed() == plain);
	Frames(a, 1);
	Check("own: renewed after Delay=", Effect_Count(&a) == 1);
	Frames(b, 1);
	Check("own: once", Effect_Count(&b) == 1);
	Frames(b, 5);
	Check("own: Delay=-1 not renewed", Effect_Count(&b) == 0);
	Forget_Effects(&a);
	Forget_Effects(&b);
	Library::Clear();
}

void TestAnim(World & world)
{
	world.Reset();
	static UnitTypeClass tank;
	std::strcpy(tank.ID, "G4SHOWN");
	AnimTypeClass & glow = *new AnimTypeClass("G4GLOW"); // kept
	glow.End = 10;
	glow.Rate = 1;
	WarheadTypeClass & warp = Warhead("G4WARP");
	WarheadTypeClass & plain = Warhead("G4PLAIN");
	CCINIClass ini;
	ini.WriteString("G4WARP", "AttachEffect.Duration", "50");
	ini.WriteString("G4WARP", "AttachEffect.Animation", "G4GLOW");
	ini.WriteString("G4WARP", "AttachEffect.TemporalHidesAnim", "yes");
	ini.WriteString("G4WARP", "AttachEffect.AnimResetOnReapply", "yes");
	ini.WriteString("G4PLAIN", "AttachEffect.Duration", "50");
	ini.WriteString("G4PLAIN", "AttachEffect.Animation", "G4GLOW");
	FakeUnit a;
	a.Type = &tank;
	Place(a, Centre(5, 5));
	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	Library::Read_Warhead_Type(&warp, &ini);
	Library::Read_Warhead_Type(&plain, &ini);
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;

	Apply_Effects(&warp, Centre(5, 5), nullptr);
	AnimClass * const first = Effect_Anim(&a, 0);
	Check("anim: made and following", first != nullptr && first->Type == &glow && first->OwnerObject == &a
		&& first->RemainingIterations == 2);
	Apply_Effects(&plain, Centre(5, 5), nullptr);
	a.CloakState = 2;
	Frames(a, 1);
	Check("anim: gone while cloaked", Effect_Anim(&a, 0) == nullptr && Effect_Anim(&a, 1) == nullptr);
	a.CloakState = 0;
	Frames(a, 1);
	Check("anim: back uncloaked", Effect_Anim(&a, 0) != nullptr && Effect_Anim(&a, 1) != nullptr);
	a.BeingWarpedOut = true;
	Frames(a, 1);
	Check("anim: TemporalHidesAnim=", Effect_Anim(&a, 0) == nullptr && Effect_Anim(&a, 1) != nullptr);
	a.BeingWarpedOut = false;
	Frames(a, 1);
	AnimClass * const before = Effect_Anim(&a, 0);
	Apply_Effects(&warp, Centre(5, 5), nullptr);
	Check("anim: AnimResetOnReapply= makes it afresh", before != nullptr && Effect_Anim(&a, 0) != nullptr
		&& Effect_Anim(&a, 0) != before);
	AnimClass * const kept = Effect_Anim(&a, 1);
	if (kept != nullptr) {
		kept->RemainingIterations = 1;
	}
	Frames(a, 1);
	Check("anim: kept looping", kept != nullptr && Effect_Anim(&a, 1) == kept && kept->RemainingIterations == 2);
	DropAnims(anims, destroyed);
	Check("anim: a deleted animation is forgotten", Effect_Anim(&a, 0) == nullptr && Effect_Anim(&a, 1) == nullptr);
	Forget_Effects(&a);
	Library::Clear();
}

} // namespace

int main()
{
	World & world = *new World; // kept
	TestWarheads(world);
	TestOwn(world);
	TestAnim(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
