#include "building/buildingclass.h"

#include "airstrike/airstrikeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "cell/cellclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/beta4.h"
#include "library/delta4.h"
#include "library/gamma12.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "particle/particlesystemclass.h"
#include "library/alpha4.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "tactical/tacticalclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <new>

namespace {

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
	// The executable goes on to write through the null answer of a failed
	// allocation.
	if constexpr (Fixes::Enabled) {
		// FIX BuildingAnimNoMemory: the executable writes the slot's
		// settings through the null answer of a failed allocation (a
		// fault); this does nothing more.
		if (anim == nullptr) {
			return;
		}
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
	if constexpr (Library::Points) {
		// LIBRARY Gamma6 (Ares 0.6): a tech building without its engineer
		// keeps its animations stopped (the damaged art too).
		// LIBRARY Beta4 fix 95 (NPatch Extended): the same rule.
		if (Library::Gamma6::Engineer_Anim_Down(this, index) || Library::Beta4::Tech_Anim_Down(this, index)) {
			anim->PowerDown();
		}
	}
	if (anim->Type->ShouldUseCellDrawer) { // +0xC8, unchecked; +0x35C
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

// gamemd 0x451EE0 BuildingClass::ToggleDamagedAnims(bool)
void BuildingClass::ToggleDamagedAnims(bool damaged)
{
	if (IsDamaged == damaged) { // +0x6E6
		return;
	}
	IsDamaged = damaged;
	for (int i = 0; i < 21; ++i) {
		if (Anims[i] != nullptr) { // +0x55C
			BuildingTypeClass::BuildingAnimData const & data = Type->BuildingAnim[i]; // +0x520; +0xF4C + i * 0x44
			char const * const name = damaged ? data.Damaged : data.Anim; // +0x10, +0x00
			if (name[0] != '\0') {
				PlayAnim(name, static_cast<BuildingAnimSlot>(i), damaged, false, 0); // 0x451890
			}
		}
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
			// LIBRARY Beta4 fix 39 (NPatch Extended): none while erased.
			if (i == static_cast<int>(BuildingAnimSlot::SuperThree)
				&& !(Library::Points && Library::Beta4::Erased_Quiet(this))) {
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

// PowerUpAnims and UpdatePowerState play an animation as the building's
// state shows it in line (the Damaged name at or below ConditionYellow, else
// the plain one; nothing for an empty name): PlayAnimOfSlot's body with
// `garrisoned` false.

// gamemd 0x4545D0 BuildingClass::PowerUpAnims() (?)
// (Ghidra's FUN_004545D0. Named by behavior.)
void BuildingClass::PowerUpAnims()
{
	DestroyNthAnim(BuildingAnimSlot::SuperLowPower);
	for (int i = 0; i < 21; ++i) {
		BuildingTypeClass::BuildingAnimData const & data = Type->BuildingAnim[i]; // +0xF4C + i * 0x44
		if (data.Powered) { // +0x40
			if (Anims[i] != nullptr) {
				Anims[i]->PowerUp();
			}
			continue;
		}
		if (data.PoweredLight) { // +0x41
			if (Anims[i] == nullptr && ActuallyPlacedOnMap // +0x6E4
				&& (!Type->IsAnimDelayedFire || i != static_cast<int>(BuildingAnimSlot::Special))) { // +0x16A7
				PlayAnimOfSlot(static_cast<BuildingAnimSlot>(i), Damaged(this), false, 0);
			}
			continue;
		}
		if (data.PoweredEffect && AnimStates[i]) { // +0x42, +0x5B0
			AnimStates[i] = false;
			PlayAnimOfSlot(static_cast<BuildingAnimSlot>(i), Damaged(this), false, 0);
		}
	}
}

// gamemd 0x4549B0 BuildingClass::UpdatePowerState() (?)
// (Ghidra's FUN_004549B0, YRpp's sub_4549B0. Named by behavior.)
void BuildingClass::UpdatePowerState()
{
	if (IsPowerOnline()) { // slot 212
		if (Type->PowersUnit != nullptr && !RegisteredAsPoweredUnitSource) { // +0x40C, +0x662
			RegisteredAsPoweredUnitSource = true;
			Owner->RegainedPoweredCenter(Type->PowersUnit); // 0x50E010 // +0x21C
		}
		if (Type->CloakGenerator && HasCloakingData <= 0 // +0x16C7, +0x6EB
			&& CloakRadius != Type->CloakRadiusInCells) { // +0x6EC, +0x1707
			HasCloakingData = 1;
			// Quirk kept: the radii were just found to differ, so this
			// never clears CloakRadius.
			if (CloakRadius == Type->CloakRadiusInCells) {
				CloakRadius = 0;
			}
			NeedsRedraw = true; // +0x80
		}
		if (Type->GapGenerator && !GeneratingGap) { // +0xCD1, +0x269
			CreateGap(); // slot 261
		}
		if (Type->Powered && Type->Drain > 0) { // +0x1573, +0xEE4
			PowerUpAnims();
		}
		if (!Type->PoweredSpecial) { // +0x1574
			return;
		}
		// The low-power animation goes and every PoweredSpecial one plays.
		DestroyNthAnim(BuildingAnimSlot::LowPower);
		for (int i = 0; i < 21; ++i) {
			if (Type->BuildingAnim[i].PoweredSpecial) { // +0xF8F + i * 0x44
				PlayAnimOfSlot(static_cast<BuildingAnimSlot>(i), Damaged(this), false, 0);
			}
		}
		return;
	}

	if (Type->PowersUnit != nullptr && RegisteredAsPoweredUnitSource) {
		RegisteredAsPoweredUnitSource = false;
		Owner->LostPoweredCenter(Type->PowersUnit); // 0x50E0E0
	}
	if (CaptureManager != nullptr) { // +0x2BC
		CaptureManager->FreeAll();
	}
	if (LocomotorTarget != nullptr) { // +0x2AC
		ReleaseLocomotor(true);
	}
	if (Type->CloakGenerator && HasCloakingData >= 0 && CloakRadius != 0) {
		HasCloakingData = -1;
		NeedsRedraw = true;
	}
	if (Type->GapGenerator && GeneratingGap) {
		DestroyGap(); // slot 262
		if (GapSuperCharged) { // +0x268
			GapSuperCharged = false;
			HasExtraPowerDrain = false; // +0x669
			Owner->RecheckPower = true; // +0x5778
			// LIBRARY Gamma12 gap radius above 127 (Ares 3.0).
			GapRadius = Library::Points ? Library::Gamma12::Gap_Radius(Type, Type->GapRadiusInCells, false)
										: Type->GapRadiusInCells; // +0x26C, +0xCD2 sign-extended
			CreateGap(); // slot 261; without power it does nothing
		}
	}
	if (Type->Powered && Type->Drain > 0) {
		PowerDownAnims();
	}
	if (!Type->PoweredSpecial) {
		return;
	}
	// The PoweredSpecial animations stop only during a blackout (the
	// owner's PowerBlackoutTimer, inlined, has time left) or a drain.
	// LIBRARY Beta6 (NPSE 2.0): an EMPed building's too.
	if (Owner->PowerBlackoutTimer.GetTimeLeft() == 0 && !Owner->IsBeingDrained // +0x2A4, +0x577B
		&& !(Library::Points && Library::Beta4::Emp_Low_Power(this))) {
		return;
	}
	PlayAnimOfSlot(BuildingAnimSlot::LowPower, Damaged(this), false, 0);
	for (int i = 0; i < 21; ++i) {
		if (Type->BuildingAnim[i].PoweredSpecial) {
			DestroyNthAnim(static_cast<BuildingAnimSlot>(i));
		}
	}
}

// gamemd 0x451690 BuildingClass::RemoveLastUpgrade() (?)
// (Ghidra's FUN_00451690. Named by behavior; from the disassembly.)
bool BuildingClass::RemoveLastUpgrade()
{
	// The level is read sign-extended (movsx); it never goes past 3.
	int const level = static_cast<signed char>(UpgradeLevel); // +0x702
	if (level == 0) {
		return false;
	}
	BuildingTypeClass * const last = Upgrades[level - 1]; // +0x5EC
	bool const grantsSuper = last != nullptr && last->SuperWeapon != -1; // +0x16F0
	if (last != nullptr && last->Turret) { // +0xCA1
		// A turret upgrade: every level goes with it.
		DestroyNthAnim(BuildingAnimSlot::Turret);
		Upgrades[static_cast<signed char>(UpgradeLevel) - 1] = nullptr; // the level read again
		UpgradeLevel = 0;
		WallTowerTurret = -1; // +0x5FC
	} else {
		DestroyNthAnim(static_cast<BuildingAnimSlot>(level - 1));
		--UpgradeLevel;
		Upgrades[static_cast<signed char>(UpgradeLevel)] = nullptr;
	}
	if (grantsSuper) {
		Owner->UpdateSuperWeaponsUnavailable(); // +0x21C; 0x50AF10
	}
	return true;
}

namespace {

// The turret picture's frame for each of the 32 facings: the table at
// 0x7F4890 (BuildingClass::Place reads it too).
int const TurretAnimFrames[32] = {
	28, 27, 26, 25, 24, 23, 22, 21, 20, 19, 18, 17, 16, 15, 14, 13,
	12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 31, 30, 29,
};

// The member array hides the struct's name inside BuildingTypeClass.
using AnimFrame = struct BuildingTypeClass::BuildingAnimFrame;

// The frames of state `state` (Type->BuildingAnimFrame[state], +0xF04,
// 12 bytes each). State -1 indexes the table one entry early: the three
// words before it (OccupyHeight, MidPoint, DoorStages at +0xEF8..+0xF00),
// read here by name.
AnimFrame FramesOf(BuildingTypeClass const * type, int state)
{
	if (state == -1) {
		return AnimFrame{type->OccupyHeight, type->MidPoint, type->DoorStages};
	}
	return type->BuildingAnimFrame[state];
}

} // namespace

// gamemd 0x4509D0 BuildingClass::UpdateAnimations()
// (Ghidra's FUN_004509D0; from the disassembly. Called by 0x43FB20.)
void BuildingClass::UpdateAnimations()
{
	// The state animation's StageClass update, inlined.
	bool stepped = false;
	if (Animation.Timer.GetTimeLeft() == 0 && Animation.Rate != 0) { // +0x100, +0x10C
		Animation.HasChanged = true;                        // +0xFC
		Animation.Value += Animation.Step;                  // +0xF8, +0x110
		Animation.Timer.StartTime = Unsorted::CurrentFrame; // 0xA8ED84
		// +0x104 (Timer.Clock) gets an uninitialized stack word in the
		// original; it carries no data and is left as it is.
		Animation.Timer.TimeLeft = Animation.Rate;
		stepped = true;
	} else {
		Animation.HasChanged = false;
	}
	bool restart = false;

	// The animations take the building's light and translucency. The
	// cell's light is read sign-extended (movsx).
	LightConvertClass * const palette = GetRemapColour(); // slot 121
	CellClass * const cell = GetCell();                   // slot 111
	int const light = GetLightIntensity(static_cast<short>(cell->Intensity_Normal)); // +0x10A
	LightDrawn = static_cast<short>(light);               // +0x700
	SetAnimsLight(palette, light & 0xFFFF);
	SetAnimsTranslucency(static_cast<signed char>(Translucency)); // +0x6ED

	// A repair depot not repairing goes back to its idle animation
	// (SpecialThree): the repair ones (Production, SpecialTwo) go.
	if (Type->UnitRepair && GetCurrentMission() != Mission::Repair // +0x16A9; slot 97
		&& (Anims[static_cast<int>(BuildingAnimSlot::Production)] != nullptr // +0x57C
			|| Anims[static_cast<int>(BuildingAnimSlot::SpecialTwo)] != nullptr) // +0x588
		&& !Type->Naval) { // +0xCCE
		PlayAnimOfSlot(BuildingAnimSlot::SpecialThree, Damaged(this), false, 0); // inlined
		DestroyNthAnim(BuildingAnimSlot::Production);
		DestroyNthAnim(BuildingAnimSlot::SpecialTwo);
	}

	// A bio reactor (power from the infantry it absorbs) shows ActiveTwo
	// while someone is inside and Active while it is empty.
	if (Type->ExtraPowerBonus > 0 && Type->InfantryAbsorb && ActuallyPlacedOnMap && BState != 0) { // +0xEE8, +0x16AF, +0x6E4, +0x534
		BuildingAnimSlot const showing = Passengers.GetTotalSize() > 0 ? BuildingAnimSlot::ActiveTwo : BuildingAnimSlot::Active; // +0x114
		BuildingAnimSlot const other = showing == BuildingAnimSlot::ActiveTwo ? BuildingAnimSlot::Active : BuildingAnimSlot::ActiveTwo;
		if (Anims[static_cast<int>(other)] != nullptr) {
			DestroyNthAnim(other);
		}
		if (Anims[static_cast<int>(showing)] == nullptr) {
			bool const damaged = Damaged(this);
			PlayAnimOfSlot(showing, damaged, GetOccupantCount() > 0, 0); // slot 258; inlined
		}
	}

	// A silo shows how full the house's storage is in the Special
	// animation's frame: quarters of Storage rounded (the 0.5 at
	// 0x7E1738), 0 to 3.
	if (Type->SiloDamage) { // +0x16A8
		int stage = 0;
		if (Type->Storage > 0) { // +0x800
			int const quarters = FPU::Ftol(Tiberium.GetTotalAmount()) << 2; // +0x33C
			stage = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Divide(quarters, Type->Storage), 0.5));
			if (stage < 0) {
				stage = 0;
			} else if (stage > 3) {
				stage = 3;
			}
		}
		AnimClass *& special = Anims[static_cast<int>(BuildingAnimSlot::Special)]; // +0x584
		if (stage != 0) {
			if (special == nullptr) {
				PlayAnimOfSlot(BuildingAnimSlot::Special, Damaged(this), false, 0); // inlined
			}
			// The stage is written through the slot unchecked: when no
			// animation could be played (an empty name, an unknown type)
			// the slot is null.
			if constexpr (Fixes::Enabled) {
				// FIX BuildingSpecialAnimNull: the executable writes the
				// stage through the null Special slot (+0xAC, a fault) when
				// no animation could be played; this writes nothing then.
				if (special != nullptr) {
					special->Animation.Value = stage; // +0xAC
				}
			} else {
				special->Animation.Value = stage; // +0xAC
			}
		} else if (special != nullptr) {
			DestroyNthAnim(BuildingAnimSlot::Special);
		}
	}

	// A refinery shows its storage in one of the four Active animations;
	// on a change the old one goes and the new one plays.
	if (Type->Refinery) { // +0x16BB
		if (StorageFilledSlots != GetStorageStage()) { // +0x6F0; GetStorageStage (0x4589C0) inlined
			int const old = StorageFilledSlots;
			if (old >= 3) {
				DestroyNthAnim(BuildingAnimSlot::ActiveFour);
			} else if (old >= 2) {
				DestroyNthAnim(BuildingAnimSlot::ActiveThree);
			} else if (old >= 1) {
				DestroyNthAnim(BuildingAnimSlot::ActiveTwo);
			} else if (old >= 0) {
				DestroyNthAnim(BuildingAnimSlot::Active);
			}
			int const stage = GetStorageStage(); // asked again
			StorageFilledSlots = stage;
			BuildingAnimSlot slot = BuildingAnimSlot::None;
			if (stage >= 3) {
				slot = BuildingAnimSlot::ActiveFour;
			} else if (stage >= 2) {
				slot = BuildingAnimSlot::ActiveThree;
			} else if (stage >= 1) {
				slot = BuildingAnimSlot::ActiveTwo;
			} else if (stage >= 0) {
				slot = BuildingAnimSlot::Active;
			}
			if (slot != BuildingAnimSlot::None) {
				PlayAnimOfSlot(slot, Damaged(this), false, 0); // inlined
			}
		}
	}

	// A superweapon building switches its charging animations when the
	// charge left (in minutes: frames times the float 1/900 at 0x7E44C0)
	// is not above ChargedAnimTime: Super goes and SuperTwo plays; above
	// it, SuperThree goes and SuperFour plays. A ChargedAnimTime above
	// 990 (the float at 0x7E44C4; the type's default is 999) turns it off.
	// LIBRARY Gamma7 (Ares 0.9): a SuperWeapons= one without SuperWeapon=.
	if ((Library::Points ? Library::Gamma7::Anim_Super(this) : Type->SuperWeapon) != -1
		&& GetCurrentMission() != Mission::Construction // +0x16F0
		&& GetCurrentMission() != Mission::Selling && !(Type->ChargedAnimTime > 990.0f)) { // +0x16E8
		for (int i = 0; i < Owner->Supers.Count; ++i) { // +0x21C; +0x264, read each time
			SuperClass const * const super = Owner->Supers.Items[i]; // +0x258
			// Quirk kept: the superweapon's kind (SuperWeaponTypeClass::Type,
			// +0xB4) is compared with the type's SuperWeapon, an index into
			// the superweapon types.
			if constexpr (Library::Points) {
				// LIBRARY Alpha4 SuperAnims (1.07): a clone by its index;
				// Gamma1 (Ares 0.1): any weapon by its index alone.
				if (!Library::Gamma1::Super_Anim_Of(super->Type, Library::Gamma7::Anim_Super(this))) {
					continue;
				}
			} else {
				if (super->Type->Type != Type->SuperWeapon) { // +0x28
					continue;
				}
			}
			int const left = super->RechargeTimer.GetTimeLeft(); // +0x30; inlined
			double const minutes = FPU::Chop_Multiply(left, static_cast<double>(0x1.234568p-10f)); // 0x7E44C0
			// LIBRARY Delta4 UseWeeds.ReadinessAnimationPercentage= (Phobos 0.4).
			if (!(Library::Points ? Library::Delta4::Weeds_Far(super, minutes > Type->ChargedAnimTime)
								  : minutes > Type->ChargedAnimTime)) {
				if (Anims[static_cast<int>(BuildingAnimSlot::Super)] != nullptr) { // +0x594
					DestroyNthAnim(BuildingAnimSlot::Super);
					PlayAnimOfSlot(BuildingAnimSlot::SuperTwo, Damaged(this), false, 0); // inlined
				}
			} else if (Anims[static_cast<int>(BuildingAnimSlot::SuperThree)] != nullptr) { // +0x59C
				DestroyNthAnim(BuildingAnimSlot::SuperThree);
				PlayAnimOfSlot(BuildingAnimSlot::SuperFour, Damaged(this), false, 0); // inlined
			}
		}
	}

	// The state animation of a building without a turret, or one being
	// built up or sold: at the state's last frame the building is ready to
	// commence (and so is an undeploying one at frame 23 of its selling
	// with no ArchiveTarget); past it the state starts over below.
	if (!HasTurret() || GetCurrentMission() == Mission::Construction || GetCurrentMission() == Mission::Selling) { // slot 255
		if (stepped) {
			AnimFrame const frames = FramesOf(Type, BState); // +0x534
			if (Animation.Value == frames.Start + frames.Count - 1
				|| (ArchiveTarget == nullptr && Type->UndeploysInto != nullptr // +0x218, +0x408
					&& GetCurrentMission() == Mission::Selling
					// LIBRARY Delta4 SellBuildupLength= (Phobos 0.4).
					&& Animation.Value == (Library::Points ? Library::Delta4::Sell_Length(Type) : 0x17))) {
				IsReadyToCommence = true; // +0x6DD
			}
			if (Animation.Value >= frames.Start + frames.Count) {
				restart = true;
			}
			NeedsRedraw = true; // +0x80
		} else if (BState == -1 || Animation.Rate == 0) {
			IsReadyToCommence = true;
		}
	}

	if (IsIronCurtained()) { // slot 88
		NeedsRedraw = true;
	}

	// The turret animation shows PrimaryFacing in 32 steps and does not
	// step on its own (Step 0). HasTurret is asked twice.
	if (HasTurret() && HasTurret() && Anims[static_cast<int>(BuildingAnimSlot::Turret)] != nullptr) { // +0x580
		DirStruct const facing = PrimaryFacing.Current(); // +0x388
		int const index = (((facing.Raw >> 10) + 1) >> 1) & 0x1F;
		AnimClass * const turret = Anims[static_cast<int>(BuildingAnimSlot::Turret)];
		turret->Animation.Value = TurretAnimFrames[index]; // +0xAC
		turret->Animation.Step = 0;                         // +0xC4
	}

	// Past the state's last frame: back to its first, at its rate (scaled
	// by the game speed's animation setting for the build-up and idle
	// states).
	if (restart) {
		AnimFrame const frames = FramesOf(Type, BState);
		int rate = frames.Duration;
		if (BState == 0 || BState == 1) {
			rate = GameOptionsClass::Instance.GetAnimSpeed(frames.Duration); // 0xA8EB60
		}
		Animation.Timer.StartTime = Unsorted::CurrentFrame;
		// Timer.Clock: the uninitialized stack word again, left as it is.
		Animation.Timer.TimeLeft = rate;
		Animation.Rate = rate;
		Animation.Value = frames.Start;
		Mark(MarkType::Change); // slot 73
	}
}

// gamemd 0x43EE50 BuildingClass::UpdateTurretAnimFrame() (?)
int BuildingClass::UpdateTurretAnimFrame()
{
	if (!HasTurret() || Anims[static_cast<int>(BuildingAnimSlot::Turret)] == nullptr) { // slot 255; +0x580
		return 0;
	}
	unsigned const raw = PrimaryFacing.Current().Raw; // +0x388; 0x4C93D0
	int const frame = TurretAnimFrames[(((raw >> 10) + 1) >> 1) & 0x1F]; // 0x7F4890
	AnimClass * const picture = Anims[static_cast<int>(BuildingAnimSlot::Turret)]; // read again
	if (picture != nullptr) {
		picture->Animation.Value = frame; // +0xAC
		picture->Animation.Step = 0;      // +0xC4
	}
	return frame;
}

// gamemd 0x43EEB0 BuildingClass::SetWallTowerTurret(int) (?)
void BuildingClass::SetWallTowerTurret(int turret)
{
	if (turret == WallTowerTurret || Type->TurretAnimIsVoxel) { // +0x5FC; +0x520, +0x16C5
		return;
	}
	DestroyNthAnim(BuildingAnimSlot::Turret); // 0x451E40
	if (turret != -1) {
		char name[64];
		std::strcpy(name, Type->ImageFile); // +0x1F8
		std::strcat(name, "_");             // 0x818D7C
		std::size_t const length = std::strlen(name);
		name[length] = static_cast<char>(static_cast<unsigned char>(turret) + 'B');
		name[length + 1] = '\0';
		PlayAnim(name, BuildingAnimSlot::Turret, false, false, 0); // 0x451890
		WallTowerTurret = turret;
	}
}
