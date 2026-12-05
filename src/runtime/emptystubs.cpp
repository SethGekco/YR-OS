#include "runtime/emptystubs.h"

// The neighbours of each copy (the functions before and after it):
// 0x420360 AlphaLightingRemapClass's constructor, then its DynamicVector;
// 0x438E60 BombListClass::Update, then Plant; 0x4503E0
// BuildingClass::UpdateFactory, then UpdateDelayedFire; 0x48C8A0 before
// Game::ShowSpecialDialog; 0x4A3650 D3DTriangleList's destructor, then
// Draw; 0x4A5090 before Delay_Ticks; 0x4C5EC0 and 0x4C5ED0 after
// DynamicVectorClass<EMPulseClass *>; 0x4C6170 EvadeClass::Reset, then
// Capture; 0x4CAEF0, 0x4CAF00 and 0x4CAF10 after Math::atan2.

// gamemd 0x420360 EmptyStubs::Nothing() (?)
// gamemd 0x438E60 EmptyStubs::Nothing() (?)
// gamemd 0x4503E0 EmptyStubs::Nothing() (?)
// gamemd 0x48C8A0 EmptyStubs::Nothing() (?)
// gamemd 0x4A3650 EmptyStubs::Nothing() (?)
// gamemd 0x4A5090 EmptyStubs::Nothing() (?)
// gamemd 0x4C5EC0 EmptyStubs::Nothing() (?)
// gamemd 0x4C5ED0 EmptyStubs::Nothing() (?)
// gamemd 0x4C6170 EmptyStubs::Nothing() (?)
// gamemd 0x4CAEF0 EmptyStubs::Nothing() (?)
// gamemd 0x4CAF00 EmptyStubs::Nothing() (?)
// gamemd 0x4CAF10 EmptyStubs::Nothing() (?)
void EmptyStubs::Nothing()
{
}

// gamemd 0x4C91B0 EmptyStubs::True() (?)
bool EmptyStubs::True()
{
	return true;
}

// gamemd 0x4A3B30 EmptyStubs::Zero() (?)
int EmptyStubs::Zero()
{
	return 0;
}

// gamemd 0x403460 EmptyStubs::Failure() (?)
int EmptyStubs::Failure()
{
	return static_cast<int>(0x80040000u);
}

// gamemd 0x42E6C0 EmptyStubs::True1(int) (?)
// gamemd 0x4A8410 EmptyStubs::True1(int) (?)
bool EmptyStubs::True1(int unused)
{
	(void)unused; // [esp+4], not read
	return true;
}

// gamemd 0x465D80 EmptyStubs::Self(void *) (?)
// gamemd 0x4C2C30 EmptyStubs::Self(void *) (?)
void * EmptyStubs::Self(void * self)
{
	return self; // ECX
}

// gamemd 0x414A10 EmptyStubs::Ignore2(int, int) (?)
void EmptyStubs::Ignore2(int first, int second)
{
	(void)first;  // [esp+4], not read
	(void)second; // [esp+8], not read
}

// gamemd 0x413590 EmptyStubs::Value750() (?)
int EmptyStubs::Value750()
{
	return 0x2EE;
}

// gamemd 0x430F60 EmptyStubs::ZeroPair(int *) (?)
int * EmptyStubs::ZeroPair(int * result)
{
	result[0] = 0;
	result[1] = 0;
	return result;
}
