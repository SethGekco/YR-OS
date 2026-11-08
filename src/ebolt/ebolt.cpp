#include "ebolt/ebolt.h"

// gamemd 0x4C1E10 EBolt::EBolt()
EBolt::EBolt()
	: Point1(0, 0, 0)
	, Point2(0, 0, 0)
	, unknown_18(0)
	, Random(0)
	, Owner(nullptr)
	, WeaponSlot(0)
	, Lifetime(0x10000)
	, AlternateColor(false)
{
}

#include "unit/unitclass.h"

// gamemd 0x4C2BD0 EBolt::SetOwner(UnitClass*, int)
void EBolt::SetOwner(UnitClass * unit, int weaponSlot)
{
	// Only a live vehicle on the map (kind Unit through the vtable, IsAlive
	// set, not InLimbo) is taken as the owner.
	if (unit != nullptr) {
		if (unit->WhatAmI() == AbstractType::Unit && unit->IsAlive && !unit->InLimbo) {
			Owner = unit;
			WeaponSlot = weaponSlot;
		}
	}
}

// gamemd 0x4C1E50 EBolt::ClearOwner()
void EBolt::ClearOwner()
{
	if (Owner != nullptr) {
		Owner->ElectricBolt = nullptr;
		Owner = nullptr;
	}
}
