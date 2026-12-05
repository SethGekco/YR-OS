#include "runtime/upperstubs.h"

// The neighbours of each copy (the functions before and after it):
// 0x6D2B50 TacticalClass::RegisterDirtyArea, then ClearDirtyAreas;
// 0x6DA370 TacticalClass::GetPlacementCell, then GetObjectAt; 0x6F25D0
// DynamicVectorClass<DistributionObject>::SetCapacity, then its next
// member; 0x71AD30 TemporalClass::ReleaseTarget, then JustLetGo; 0x724F90
// DynamicVectorClass<ToolTip const *>'s destructor, then
// ToolTipIndexClass::Is_Archive_Same; 0x754900 VoxelDraw::Draw, then the
// function after it; 0x75A410 and 0x75A420 VQAClass::MixHandler, then
// DynamicVectorClass<MovieHandle *>::Clear; 0x7E0000 the voxel drawer's
// spans (the last span routine, 0x7DFE00, unlisted), then
// Interpolate::Scale_2X_Interlaced at 0x7E0001 (the first byte of the
// interpolation module). 0x7E0000 is also a value in the table at
// 0x874C00 (steps of 0x204), which is numbers, not code pointers.

// gamemd 0x6F25D0 UpperStubs::Nothing() (?)
// gamemd 0x71AD30 UpperStubs::Nothing() (?)
// gamemd 0x75A410 UpperStubs::Nothing() (?)
// gamemd 0x75A420 UpperStubs::Nothing() (?)
// gamemd 0x7E0000 UpperStubs::Nothing() (?)
void UpperStubs::Nothing()
{
}

// gamemd 0x6DA370 UpperStubs::Ignore1(int) (?)
void UpperStubs::Ignore1(int unused)
{
	(void)unused; // [esp+4], not read
}

// gamemd 0x6D2B50 UpperStubs::Ignore2(int, int) (?)
void UpperStubs::Ignore2(int first, int second)
{
	(void)first;  // [esp+4], not read
	(void)second; // [esp+8], not read
}

// gamemd 0x724F90 UpperStubs::Self(void *) (?)
// gamemd 0x754900 UpperStubs::Self(void *) (?)
void * UpperStubs::Self(void * self)
{
	return self; // ECX
}

// gamemd 0x6BA680 UpperStubs::False3(int, int, int) (?)
bool UpperStubs::False3(int first, int second, int third)
{
	(void)first;  // [esp+4], not read
	(void)second; // [esp+8], not read
	(void)third;  // [esp+0xC], not read
	return false;
}

// gamemd 0x6E0030 UpperStubs::True4(int, int, int, int) (?)
// gamemd 0x6E0040 UpperStubs::True4(int, int, int, int) (?)
bool UpperStubs::True4(int first, int second, int third, int fourth)
{
	(void)first;
	(void)second;
	(void)third;
	(void)fourth;
	return true;
}
