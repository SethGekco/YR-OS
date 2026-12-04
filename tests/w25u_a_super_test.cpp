// The super weapon's code between the functions (wave 25b): the
// animation dropped 0x6CB2E0 (every user holds it in line), the type's
// loading constructor 0x6CE700 and its plain destructor 0x6CE740 (the
// body the deleting destructor holds). Expected values by hand from the
// pseudocode.
// VERIFIES 0x6CB2E0
// VERIFIES 0x6CE700
// VERIFIES 0x6CE740
// VERIFIES 0x6CE7B0
#include "fakes.h"

#include "anim/animclass.h"
#include "object/pointerexpirednotification.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"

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

int Listed(DynamicVectorClass<AbstractClass *> const & list, AbstractClass * object)
{
	int count = 0;
	for (int i = 0; i < list.Count; ++i) {
		count += list.Items[i] == object ? 1 : 0;
	}
	return count;
}

void TestDropAnimation()
{
	DynamicVectorClass<AbstractClass *> & watchers = PointerExpiredNotification::NotifyInvalidAnim.Array;
	SuperClass super;
	FakeAnim anim;
	// An animation: told to stop looping, forgotten, one listing dropped.
	anim.RemainingIterations = 5;
	super.Animation = &anim;
	watchers.AddItem(&super);
	super.Drop_Animation();
	Check("drop: the animation stops looping", anim.RemainingIterations == 0);
	Check("drop: forgotten and off the list", super.Animation == nullptr && Listed(watchers, &super) == 0);
	Check("drop: the invalid flag stays clear", !super.AnimationGotInvalid);

	// No animation, the flag set: one listing dropped, the flag cleared.
	super.AnimationGotInvalid = true;
	watchers.AddItem(&super);
	super.Drop_Animation();
	Check("drop: an invalid animation's listing dropped", Listed(watchers, &super) == 0 && !super.AnimationGotInvalid);

	// Both: a listing dropped for each.
	anim.RemainingIterations = 3;
	super.Animation = &anim;
	super.AnimationGotInvalid = true;
	watchers.AddItem(&super);
	watchers.AddItem(&super);
	watchers.AddItem(&super);
	super.Drop_Animation();
	Check("drop: both, two listings dropped", Listed(watchers, &super) == 1 && super.Animation == nullptr
		&& !super.AnimationGotInvalid && anim.RemainingIterations == 0);

	// Neither: the listing stays.
	super.Drop_Animation();
	Check("drop: neither, nothing", Listed(watchers, &super) == 1);
	int index = watchers.FindItemIndex(&super);
	while (index != -1) {
		watchers.RemoveItem(index);
		index = watchers.FindItemIndex(&super);
	}
}

void TestTypeLoadAndDestroy()
{
	// The loading constructor: the UI name resolved afresh (no label: the
	// empty name), SidebarImage cleared, every other field kept.
	SuperWeaponTypeClass type;
	static WideChar const kept[] = {'X', 0};
	type.UIName = kept;
	type.UINameLabel[0] = '\0';
	type.SidebarImage = reinterpret_cast<SHPStruct *>(&type);
	type.RechargeTime = 1234;
	type.Type = 7;
	type.ConstructNoInit();
	Check("no init: SidebarImage cleared", type.SidebarImage == nullptr);
	Check("no init: the empty UI name", type.UIName != nullptr && type.UIName[0] == 0);
	Check("no init: the rest kept", type.RechargeTime == 1234 && type.Type == 7);

	// The destructor: out of Array, the later types moved up.
	int const before = SuperWeaponTypeClass::Array.Count;
	SuperWeaponTypeClass * const first = new SuperWeaponTypeClass("W25UA_FIRST");
	SuperWeaponTypeClass * const second = new SuperWeaponTypeClass("W25UA_SECOND");
	Check("destructor: both listed", SuperWeaponTypeClass::Array.Count == before + 2
		&& SuperWeaponTypeClass::Array.Items[before] == first && SuperWeaponTypeClass::Array.Items[before + 1] == second);
	delete first;
	Check("destructor: out of Array, the next moved up", SuperWeaponTypeClass::Array.Count == before + 1
		&& SuperWeaponTypeClass::Array.Items[before] == second);
	delete second;
	Check("destructor: both gone", SuperWeaponTypeClass::Array.Count == before);
}

} // namespace

int main()
{
	TestDropAnimation();
	TestTypeLoadAndDestroy();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w25u_a_super: all checks passed\n");
	return 0;
}
