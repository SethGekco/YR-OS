#include "building/buildingclass.h"

#include "airstrike/airstrikeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "particle/particlesystemclass.h"
#include "rules/rulesclass.h"
#include "tactical/tacticalclass.h"

#include <cstring>
#include <new>

namespace {

// MERGE: AnimTypeClass::ShouldUseCellDrawer (+0x35C, YRpp's name) is not
// declared in src/animtype/animtypeclass.h yet; until it is, no animation
// takes the building's palette and light in PlayAnim.
template<class Type>
bool ShouldUseCellDrawerOf(Type const * type)
{
	if constexpr (requires { type->ShouldUseCellDrawer; }) {
		return type->ShouldUseCellDrawer;
	} else {
		return false;
	}
}

// fcomp against [AudioVisual] ConditionYellow with C0 | C3: damaged means
// "not above" (an unordered compare included).
bool Damaged(BuildingClass const * building)
{
	return !(building->GetHealthPercentage() > RulesClass::Instance->ConditionYellow); // +0x1700
}

} // namespace

// gamemd 0x451890 BuildingClass::PlayAnim(char const *, BuildingAnimSlot, bool, bool, int)
void BuildingClass::PlayAnim(char const * animName, BuildingAnimSlot slot, bool damaged, bool garrisoned, int effectDelay)
{
	(void)garrisoned; // taken and never read
	// A change of the damaged state first replays every animation there
	// is in its other set.
	if (IsDamaged != damaged) { // +0x6E6
		IsDamaged = damaged;
		for (int i = 0; i < 21; ++i) {
			if (Anims[i] != nullptr) { // +0x55C
				PlayAnimOfSlot(static_cast<BuildingAnimSlot>(i), damaged, false, 0);
			}
		}
	}
	int const typeIndex = AnimTypeClass::FindIndex(animName);
	if (typeIndex == -1) {
		return;
	}
	int const index = static_cast<int>(slot);
	BuildingTypeClass::BuildingAnimData const & data = Type->BuildingAnim[index]; // +0x520; +0xF4C + slot * 0x44
	CoordStruct offset;
	// 0x887324, unchecked as in the original.
	TacticalClass::Instance->PixelToCoords(&offset, data.Position); // +0x30
	CoordStruct render;
	GetRenderCoords(&render); // slot 43
	CoordStruct const where{render.X + offset.X, render.Y + offset.Y, render.Z + offset.Z};
	AnimClass * const anim = new (std::nothrow) AnimClass(AnimTypeClass::ArrayItems[typeIndex], where, effectDelay, 1, 0x1600, 0, false); // 0x8B4154
	// The original goes on to write through the null answer of a failed
	// allocation; here nothing more happens then.
	if (anim == nullptr) {
		return;
	}
	anim->ZAdjust = data.ZAdjust;   // +0x100
	anim->IsBuildingAnim = true;     // +0x118
	anim->YSortAdjust = data.YSort;  // +0x104
	if (IsFogged) { // +0x6E7
		anim->IsFogged = true; // +0x199
	}
	// The animations already there take the building's translucency (the
	// new one is not in its slot yet): 16 for a hidden building of
	// translucency 15 (VisualCharacter 5).
	int level = Translucency; // +0x6ED, sign-extended
	if (level == 15 && VisualCharacter(0, nullptr) == 5) { // slot 26
		level = 16;
	}
	for (AnimClass * const other : Anims) {
		if (other != nullptr) {
			other->TranslucencyLevel = static_cast<unsigned char>(level); // +0x178
		}
	}
	// The animation it replaces hands on the frame it was at and is
	// deleted (slot 8).
	if (Anims[index] != nullptr) {
		anim->Animation.Value = Anims[index]->Animation.Value; // +0xAC
		AnimClass * const old = Anims[index];
		Anims[index] = nullptr;
		delete old;
	}
	Anims[index] = anim;
	if ((!StuffEnabled || !IsPowerOnline()) && Type->Powered && data.Powered) { // +0x6EA; slot 212; type +0x1573; +0x40
		anim->PowerDown();
	}
	if (ShouldUseCellDrawerOf(anim->Type)) { // +0xC8, unchecked; +0x35C
		anim->LightConvert = GetRemapColour(); // slot 121; +0xD4
		int light = GetFlashingIntensity(static_cast<short>(GetCell()->Intensity_Normal)); // slots 111, 281; +0x10A
		if (IsIronCurtained() // slot 88
			|| (Airstrike != nullptr
				&& Airstrike->Target == (WhatAmI() == AbstractType::Building ? static_cast<ObjectClass *>(this) : nullptr))) { // +0x294; +0x50
			light = GetEffectTintIntensity(light);
		}
		anim->TintColor = light; // +0xFC
	}
	if (slot == BuildingAnimSlot::Turret && Type->BarrelAnimIsVoxel) { // +0x16C6
		anim->Invisible = true; // +0x19D
	}
	if (IsBeingWarpedOut()) { // slot 117
		anim->Paused = true; // +0x11A
	}
}

// gamemd 0x451750 BuildingClass::PlayAnimOfSlot(BuildingAnimSlot, bool, bool, int) (?)
// (Ghidra's FUN_00451750. Named by behavior.)
void BuildingClass::PlayAnimOfSlot(BuildingAnimSlot slot, bool damaged, bool garrisoned, int effectDelay)
{
	BuildingTypeClass::BuildingAnimData const & data = Type->BuildingAnim[static_cast<int>(slot)];
	char const * name;
	if (damaged) {
		name = data.Damaged; // +0x10
	} else if (garrisoned) {
		name = data.Garrisoned; // +0x20
	} else {
		name = data.Anim; // +0x00
	}
	if (name[0] != '\0') {
		PlayAnim(name, slot, damaged, garrisoned, effectDelay);
	}
}

// gamemd 0x451400 BuildingClass::AdvanceUpgrade() (?)
// (Ghidra's FUN_00451400. Named by behavior.)
bool BuildingClass::AdvanceUpgrade()
{
	BuildingTypeClass const * const type = Type; // +0x520
	if (Health != type->Strength) { // +0x6C; +0xA0
		// Back to full health: the undamaged animations return, the
		// damage smoke goes and the four Active animations start.
		Health = type->Strength;
		if (IsDamaged) { // +0x6E6
			IsDamaged = false;
			for (int i = 0; i < 21; ++i) {
				char const * const name = type->BuildingAnim[i].Anim;
				if (Anims[i] != nullptr && name[0] != '\0') {
					PlayAnim(name, static_cast<BuildingAnimSlot>(i), false, false, 0);
				}
			}
		}
		if (!Damaged(this) && DamageParticleSystem != nullptr) { // +0x310
			DamageParticleSystem->UnInit(); // slot 62
		}
		for (int i = static_cast<int>(BuildingAnimSlot::Active); i <= static_cast<int>(BuildingAnimSlot::ActiveFour); ++i) {
			char const * const name = type->BuildingAnim[i].Anim;
			if (Anims[i] == nullptr && name[0] != '\0') {
				PlayAnim(name, static_cast<BuildingAnimSlot>(i), false, false, 0);
			}
		}
		NeedsRedraw = true; // +0x80
	}
	if (Type != RulesClass::Instance->WallTower) { // +0x87C
		// The next upgrade level, unless the type's Upgrades are all in.
		if (static_cast<signed char>(UpgradeLevel) == Type->Upgrades) { // +0x702; +0x14E0
			return false;
		}
		++UpgradeLevel;
		bool const damaged = Damaged(this);
		int const index = static_cast<signed char>(UpgradeLevel) - 1;
		BuildingTypeClass::BuildingAnimData const & data = Type->BuildingAnim[index];
		char const * const name = damaged ? data.Damaged : data.Anim;
		if (name[0] != '\0') {
			PlayAnim(name, static_cast<BuildingAnimSlot>(index), damaged, false, 0);
		}
		return true;
	}
	// A wall tower instead takes its next turret, of three: the animation
	// "<ImageFile>_B", "_C" or "_D" in the turret slot.
	int next = WallTowerTurret + 1; // +0x5FC
	if (next > 2) {
		next = 0;
	}
	if (next != WallTowerTurret && !Type->TurretAnimIsVoxel) { // +0x16C5
		DestroyNthAnim(BuildingAnimSlot::Turret);
		char name[64];
		std::strcpy(name, Type->ImageFile); // +0x1F8
		std::strcat(name, "_");             // 0x818D7C
		std::size_t const length = std::strlen(name);
		name[length] = static_cast<char>(next + 'B');
		name[length + 1] = '\0';
		PlayAnim(name, BuildingAnimSlot::Turret, false, false, 0);
		WallTowerTurret = next;
	}
	++UpgradeLevel;
	return true;
}

// gamemd 0x4547C0 BuildingClass::PowerDownAnims() (?)
// (Ghidra's FUN_004547C0. Named by behavior.)
void BuildingClass::PowerDownAnims()
{
	for (int i = 0; i < 21; ++i) {
		BuildingTypeClass::BuildingAnimData const & data = Type->BuildingAnim[i]; // +0xF4C + i * 0x44
		if (data.Powered) { // +0x40
			// A Powered animation stays and stops.
			if (Anims[i] != nullptr) {
				Anims[i]->PowerDown();
			}
			continue;
		}
		if (data.PoweredLight) { // +0x41
			// A PoweredLight animation goes. When the Special one of a
			// delayed-fire type goes, the Active animation (if Powered)
			// is played again in its place.
			if (Anims[i] == nullptr) {
				continue;
			}
			DestroyNthAnim(static_cast<BuildingAnimSlot>(i));
			if (i == static_cast<int>(BuildingAnimSlot::Special) && Type->IsAnimDelayedFire // +0x16A7
				&& Type->BuildingAnim[static_cast<int>(BuildingAnimSlot::Active)].Powered) { // +0x1058
				bool const damaged = Damaged(this);
				BuildingTypeClass::BuildingAnimData const & active = Type->BuildingAnim[static_cast<int>(BuildingAnimSlot::Active)];
				char const * const name = damaged ? active.Damaged : active.Anim; // +0x1028, +0x1018
				if (name[0] != '\0') {
					PlayAnim(name, BuildingAnimSlot::Active, damaged, false, 0);
				}
			}
			continue;
		}
		if (data.PoweredEffect && Anims[i] != nullptr) { // +0x42
			// A PoweredEffect animation goes and is remembered
			// (AnimStates); SuperThree leaves the SuperLowPower animation
			// behind.
			AnimStates[i] = true; // +0x5B0
			DestroyNthAnim(static_cast<BuildingAnimSlot>(i));
			if (i == static_cast<int>(BuildingAnimSlot::SuperThree)) {
				bool const damaged = Damaged(this);
				BuildingTypeClass::BuildingAnimData const & low = Type->BuildingAnim[static_cast<int>(BuildingAnimSlot::SuperLowPower)];
				char const * const name = damaged ? low.Damaged : low.Anim; // +0x14AC, +0x149C
				if (name[0] != '\0') {
					PlayAnim(name, BuildingAnimSlot::SuperLowPower, damaged, false, 0);
				}
			}
		}
	}
}
