#include "object/objectclass.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "library/delta6.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "types/objecttypeclass.h"

// gamemd 0x5F3E70 ObjectClass::Update()
// Slot 23: the object's sounds follow it, and a falling object falls.
void ObjectClass::Update()
{
	if (!InLimbo) { // +0x81
		// The type's ambient sound and the object's own sound play at
		// where it is (the coordinates copied first).
		if (GetType() != nullptr && GetType()->AmbientSound != -1) { // slot 34; +0x1F4
			CoordStruct const where = Location; // +0x9C
			VocClass::PlayAt(GetType()->AmbientSound, where, &AmbientSoundController); // 0x7509E0; +0x3C
		}
		if (CustomSound != -1) { // +0x64
			CoordStruct const where = Location;
			VocClass::PlayAt(CustomSound, where, &CustomSoundController); // +0x50
		}
	}
	if (!IsFallingDown) { // +0x8D
		return;
	}

	Layer const layer = InWhichLayer(); // slot 30
	int const z = GetZ() + FallRate;    // slot 116; +0x2C
	if (IsOnMap) { // +0x74
		Mark(MarkType::Up);   // slot 73
		Location.Z = z;       // +0xA4
		Mark(MarkType::Down);
	} else {
		Location.Z = z;
	}
	if (GetHeight() <= 0) { // slot 114
		// Landed.
		SetHeight(0);       // slot 115
		IsFallingDown = false;
		UpdatePosition(2);  // slot 99
		if (Parachute != nullptr) { // +0x88
			Parachute->RemainingIterations = 0; // +0x195
		}
	}
	if (InLimbo) {
		DisplayClass::Instance.Remove(this); // 0x4A9770 on 0x87F7E8
		return;
	}

	// The speed of the fall: one lepton a frame more under a parachute
	// (down to [General] ParachuteMaxFallRate), 1.4 more (the result
	// truncated toward zero) without one (down to NoParachuteMaxFallRate).
	RulesClass const & rules = *RulesClass::Instance; // 0x8871E0
	[[maybe_unused]] int const before = FallRate; // LIBRARY Gamma9 FallRate.*= starts from it
	int rate;
	int limit;
	if (HasParachute) { // +0x84
		rate = FallRate - 1;
		FallRate = rate;
		limit = rules.ParachuteMaxFallRate; // +0x7B8
	} else {
		rate = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(FallRate), 1.4)); // 0x7EF248; 0x7C5F00
		FallRate = rate;
		limit = rules.NoParachuteMaxFallRate; // +0x7BC
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma9 FallRate.*= (Ares 0.D): the type's step and most.
		Library::Gamma9::Fall_Rate(this, HasParachute, before, &rate, &limit);
	}
	if (rate <= limit) {
		rate = limit;
	}
	FallRate = rate;

	if (InWhichLayer() != layer) {
		DisplayClass::Instance.Submit(this); // 0x4A9720 on 0x87F7E8
	}
	if (IsFallingDown) {
		return;
	}

	// On the ground now: a bomb goes off with its whole health as damage
	// from [CombatDamage] C4Warhead, ignoring defenses.
	if (IsABomb && Health > 0) { // +0x8F, +0x6C
		int damage = Health;
		if constexpr (Library::Points) {
			// LIBRARY Delta6 FallingDownDamage= (Phobos 0.5).
			damage = Library::Delta6::Fall_Damage(this, damage);
		}
		ReceiveDamage(&damage, 0, rules.C4Warhead, nullptr, true, true, nullptr); // slot 91; +0xFA8
		if constexpr (Library::Points) {
			Library::Delta6::Fall_Survived(this);
		}
	}
	// A burning infantry animation that lands runs on, and splashes into
	// water.
	if (WhatAmI() == AbstractType::Anim) { // slot 11
		AnimClass * const anim = static_cast<AnimClass *>(this);
		if (anim->Type->IsFlamingGuy) { // +0xC8, +0x354
			anim->FlamingGuyExpire = true; // +0x19A
			// The stage timer started for one frame at the step rate 1
			// (the timer's clock word gets a stale stack word in the
			// original; it carries no data).
			anim->Animation.Timer.StartTime = Unsorted::CurrentFrame; // +0xB4; 0xA8ED84
			anim->Animation.Timer.TimeLeft = 1;                      // +0xBC
			anim->Animation.Rate = 1;                                // +0xC0
			anim->Animation.Value = anim->Type->RunningFrames * 8 + 1; // +0xAC, +0x350
			CoordStruct const where = Location;
			CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y}); // 0x565730
			if (cell->Land == LandType::Water) { // +0xEC
				CoordStruct const splash{where.X, where.Y, where.Z + 3};
				GameNew<AnimClass>(rules.SplashList.Items[0], splash, 0, 1, 0x600u, 0, false); // 0x1C8 bytes; 0x421EA0; +0xBC4
			}
		}
	}
}
