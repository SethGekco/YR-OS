// BuildingClass's light for itself and its animations (wave 17b, lower
// range).

#include "building/buildingclass.h"

#include "airstrike/airstrikeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"

namespace {

// Every animation slot takes the building's translucency: Translucency
// (+0x6ED, signed), 15 becoming 16 while VisualCharacter (slot 26, asked
// with 0 and no house) answers 5; read again for each pass.
void SetTranslucency(BuildingClass & building)
{
	char level = building.Translucency;
	if (level == 15 && building.VisualCharacter(0, nullptr) == 5) {
		level = 16;
	}
	for (AnimClass * anim : building.Anims) { // +0x55C, 21 slots
		if (anim != nullptr) {
			anim->TranslucencyLevel = static_cast<unsigned char>(level); // +0x178
		}
	}
}

} // namespace

// gamemd 0x452000 BuildingClass::UpdateAnimLighting() (?)
void BuildingClass::UpdateAnimLighting()
{
	LightConvertClass * const remap = GetRemapColour(); // slot 121
	int intensity = GetFlashingIntensity(static_cast<short>(GetCell()->Intensity_Normal)); // slot 111, +0x10A; slot 281
	// The airstrike's target is compared with this object as a building
	// (null for any other kind, and for a null `this`).
	if (IsIronCurtained() // slot 88
		|| (Airstrike != nullptr // +0x294
			&& Airstrike->Target == (WhatAmI() == AbstractType::Building ? this : nullptr))) { // +0x50; slot 11
		intensity = GetEffectTintIntensity(intensity); // 0x70E360
	}
	LightDrawn = static_cast<short>(intensity); // +0x700
	for (AnimClass * anim : Anims) {
		if (anim == nullptr) {
			continue;
		}
		if (anim->Type != nullptr && anim->Type->ShouldUseCellDrawer) { // +0xC8; +0x35C
			anim->LightConvert = remap;                    // +0xD4
			anim->TintColor = intensity & 0xFFFF;          // +0xFC
		}
		SetTranslucency(*this);
	}
	SetTranslucency(*this);
}
