// The parasite's members no caller in the executable reaches (wave 25b,
// the code between the functions): the bare loading constructor (both
// timers started now, nothing else written, not in Array), the grapple
// clear (the destructor's first half: state, frame and delay zeroed, the
// notification list left) and the frame reset, and the plain destructor
// 0x6293E0, the body the deleting destructor 0x62AF70 holds in line (the
// parasite leaves Array and the notification list). Expected values by
// hand from the pseudocode. Untouched fields are checked against a 0xAB
// fill.
#include "game/globals.h"
#include "object/pointerexpirednotification.h"
#include "parasite/parasiteclass.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Filled(void const * field, std::size_t size)
{
	unsigned char const * const bytes = static_cast<unsigned char const *>(field);
	for (std::size_t i = 0; i < size; ++i) {
		if (bytes[i] != 0xAB) {
			return false;
		}
	}
	return true;
}

void TestBare()
{
	alignas(ParasiteClass) static unsigned char raw[sizeof(ParasiteClass)];
	std::memset(raw, 0xAB, sizeof raw);
	Unsorted::CurrentFrame = 77;
	int const before = ParasiteClass::Array.Count;
	// VERIFIES 0x629390
	ParasiteClass * const parasite = new (raw) ParasiteClass(ParasiteClass::BareNoInit{});
	Check("bare: both timers started now, no time", parasite->SuppressionTimer.StartTime == 77
		&& parasite->SuppressionTimer.TimeLeft == 0 && parasite->DamageDeliveryTimer.StartTime == 77
		&& parasite->DamageDeliveryTimer.TimeLeft == 0);
	Check("bare: the other fields not written", Filled(&parasite->Owner, sizeof parasite->Owner)
		&& Filled(&parasite->Victim, sizeof parasite->Victim)
		&& Filled(&parasite->GrappleState, sizeof parasite->GrappleState)
		&& Filled(&parasite->GrappleAnimFrame, sizeof parasite->GrappleAnimFrame));
	Check("bare: not in Array", ParasiteClass::Array.Count == before);
	// Never destroyed: its fields are the fill's.
}

void TestGrapple()
{
	ParasiteClass * const parasite = new ParasiteClass(nullptr);
	DynamicVectorClass<AbstractClass *> & watchers = PointerExpiredNotification::NotifyInvalidAnim.Array;
	watchers.AddItem(parasite);
	parasite->GrappleAnimGotInvalid = true;
	parasite->GrappleState = 3;
	parasite->GrappleAnimFrame = 4;
	parasite->GrappleAnimDelay = 5;

	// VERIFIES 0x629710
	parasite->Reset_Grapple_Frame();
	Check("reset frame: frame and delay zeroed, the state kept", parasite->GrappleAnimFrame == 0
		&& parasite->GrappleAnimDelay == 0 && parasite->GrappleState == 3);

	// VERIFIES 0x629530
	parasite->GrappleAnimFrame = 4;
	parasite->GrappleAnimDelay = 5;
	parasite->Clear_Grapple();
	Check("clear grapple: state, frame and delay zeroed", parasite->GrappleState == 0
		&& parasite->GrappleAnimFrame == 0 && parasite->GrappleAnimDelay == 0 && parasite->GrappleAnim == nullptr);
	Check("clear grapple: off the notification list", !parasite->GrappleAnimGotInvalid
		&& watchers.FindItemIndex(parasite) == -1);
	Check("clear grapple: still in Array", ParasiteClass::Array.FindItemIndex(parasite) != -1);

	// VERIFIES 0x6293E0
	watchers.AddItem(parasite);
	parasite->GrappleAnimGotInvalid = true;
	delete parasite;
	Check("destructor: off the notification list and out of Array", watchers.FindItemIndex(parasite) == -1
		&& ParasiteClass::Array.FindItemIndex(parasite) == -1);
}

} // namespace

int main()
{
	TestBare();
	TestGrapple();
	if (failures == 0) {
		std::printf("w25u_a_parasite: all checks passed\n");
	}
	return failures == 0 ? 0 : 1;
}
