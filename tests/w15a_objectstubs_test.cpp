// VERIFIES 0x4263B0 (ObjectClass::IsStrange)
// VERIFIES 0x4E0130 (ObjectClass::GetType)
// VERIFIES 0x4263C0 (ObjectClass::GetUIName)
// VERIFIES 0x4263D0 (ObjectClass::GetFLH)
// VERIFIES 0x426410 (ObjectClass::IsStandingStill)
// VERIFIES 0x426490 (ObjectClass::IsIronCurtained)
// VERIFIES 0x4264E0 (ObjectClass::IsBeingWarpedOut)
// VERIFIES 0x4C9150 (AbstractClass::Size)
// The tiny ObjectClass slots whose entries the vtables of many classes
// share (wave 15a), run by their qualified names. Expected values by hand
// from the disassembly.
#include "fakes.h"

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

} // namespace

int main()
{
	FakeObject object(AbstractType::Terrain);
	object.Location = CoordStruct{1000, -2000, 300};
	Check("IsStrange: false", !object.ObjectClass::IsStrange());
	Check("GetType: null", object.ObjectClass::GetType() == nullptr);
	WideChar const * const name = object.ObjectClass::GetUIName();
	static WideChar const NoName[] = u"No name";
	bool same = true;
	for (int i = 0; i < 8; ++i) {
		same = same && name[i] == NoName[i];
	}
	Check("GetUIName: No name", same);
	CoordStruct flh{9, 9, 9};
	CoordStruct const * const answer = object.ObjectClass::GetFLH(&flh, 3, CoordStruct{5, 6, 7});
	Check("GetFLH: the position 50 leptons up, in the result", answer == &flh && flh.X == 1000 && flh.Y == -2000
		&& flh.Z == 350);
	Check("IsStandingStill: true", object.ObjectClass::IsStandingStill());
	Check("IsIronCurtained: false", !object.ObjectClass::IsIronCurtained());
	Check("IsBeingWarpedOut: false", !object.ObjectClass::IsBeingWarpedOut());
	Check("Size: 0", object.AbstractClass::Size() == 0);
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
