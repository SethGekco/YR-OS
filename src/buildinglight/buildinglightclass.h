#pragma once

#include "object/objectclass.h"

class TechnoClass;

// What a building's spotlight does (YRpp SpotlightBehaviour).
enum class SpotlightBehaviour : unsigned int
{
	None = 0,
	Sweep = 1,
	Circle = 2,
	Follow = 3,
};

// A building's spotlight (YRpp BuildingLightClass.h), an ObjectClass
// (0xAC bytes) followed by its motion, 0xE8 bytes in all. The vtable
// (0x7E3AF4?) is ObjectClass's 122 slots with its own overrides. Only the
// fields the converted functions touch are declared.
class BuildingLightClass : public ObjectClass
{
public:
	// gamemd 0x4370B0 BuildingLightClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::BuildingLight; }

	// Slot 34 (+0x88): a spotlight has no type.
	// gamemd 0x4369E0 BuildingLightClass::GetType() const
	ObjectTypeClass * GetType() const override { return nullptr; }

	// Slot 30 (+0x78) of ObjectClass's vtable, not declared in
	// src/object/objectclass.h yet; a plain method here (MERGE): always Air.
	// gamemd 0x4369F0 BuildingLightClass::InWhichLayer() const
	Layer InWhichLayer() const { return Layer::Air; }

	// Starts a behaviour: the speed is zeroed; Follow picks the nearest
	// enemy infantry or vehicle in the 3x3 cells around the light (the
	// owner's house decides who is an enemy) as the object to follow.
	void SetBehaviour(SpotlightBehaviour mode);

	double Speed = 0.0;                                    // +0xB0
	SpotlightBehaviour BehaviourMode = SpotlightBehaviour::None; // +0xDC
	ObjectClass * FollowingObject = nullptr;               // +0xE0
	TechnoClass * OwnerObject = nullptr;                   // +0xE4  the building the light belongs to
};
