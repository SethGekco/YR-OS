// Wave 22b (middle range): the static initializers of the middle range's
// arrays: each an empty DynamicVectorClass (no storage, Count 0, Capacity
// 0, IsInitialized, not allocated, a growth step of 10), its destructor
// registered with atexit. Read first thing in main, before anything adds
// to them. Expected values by hand from the disassembly of each
// initializer (the six stores and the atexit call).
// VERIFIES 0x53CA70
// VERIFIES 0x54FDC0
// VERIFIES 0x554640
// VERIFIES 0x5546C0
// VERIFIES 0x5569A0
// VERIFIES 0x5FF1D0
#include "ionblast/ionblastclass.h"
#include "laserdraw/laserdrawclass.h"
#include "lighting/lightsourceclass.h"
#include "linetrail/linetrail.h"
#include "spotlight/spotlightclass.h"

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

template<typename T>
bool Empty(DynamicVectorClass<T> const & vector)
{
	return vector.Items == nullptr && vector.Capacity == 0 && vector.IsInitialized && !vector.IsAllocated
		&& vector.Count == 0 && vector.CapacityIncrement == 10;
}

} // namespace

int main()
{
	Check("IonBlastClass::Array", Empty(IonBlastClass::Array));
	Check("LaserDrawClass::Array", Empty(LaserDrawClass::Array));
	Check("LightSourceClass::Array", Empty(LightSourceClass::Array));
	Check("LightSourceClass::PendingCells", Empty(LightSourceClass::PendingCells));
	Check("LineTrail::Array", Empty(LineTrail::Array));
	Check("SpotlightClass::Array", Empty(SpotlightClass::Array));
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
