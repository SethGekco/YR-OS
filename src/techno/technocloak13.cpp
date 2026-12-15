#include "techno/technoclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma12.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "unit/unitclass.h"

namespace {

// The cloak stage's step, inlined twice in UpdateCloak: once its timer has
// run out (0x426630) and with a rate set, Value goes up by Step and the
// timer starts again with the rate; HasChanged says whether it stepped.
// The original's inlined timer start also writes an uninitialized stack
// word into the timer's clock word; Start leaves that word as it is.
void StepStage(StageClass & stage)
{
	if (stage.Timer.GetTimeLeft() == 0 && stage.Rate != 0) { // +0x22C; +0x238
		stage.HasChanged = true;          // +0x228
		stage.Value += stage.Step;        // +0x224, +0x23C
		stage.Timer.Start(stage.Rate);    // 0xA8ED84
	} else {
		stage.HasChanged = false;
	}
}

// health > ConditionRed, as the x87 compare tests it (C0|C3 clear).
bool AboveRed(double health)
{
	return health > RulesClass::Instance->ConditionRed; // +0x1708
}

} // namespace

// gamemd 0x6FB740 TechnoClass::UpdateCloak(bool)
void TechnoClass::UpdateCloak(bool force)
{
	(void)force; // not read
	if (CloakState == 0) { // +0x220
		if constexpr (Library::Points) {
			// LIBRARY Gamma12 Operator= (Ares 3.0): no cloaking of its own
			// without its operator (a cloak generator still cloaks it).
			if (Library::Gamma12::Unoperated(this)) {
				return;
			}
		}
		if (!IsCloakable() || IsUnderEMP() || IsParalyzed() // slots 162, 223, 224
			|| IsBeingWarpedOut() || IsWarpingIn()) { // slots 117, 118
			// The veteran/elite CLOAK ability, inlined (0x70D0D0).
			if (!HasAbility(6)) {
				return;
			}
		}
		TechnoClass * const link = GetNthLink(0); // 0x65AD30
		if (link != nullptr && link->WhatAmI() == AbstractType::Building
			&& static_cast<BuildingClass *>(link)->Type->WeaponsFactory) { // +0x520; +0x16BD
			return;
		}
		StepStage(CloakProgress); // +0x224
		if (!IsReadyToCloak()) { // slot 168
			return;
		}
		if (AboveRed(GetHealthPercentage())) { // 0x5F5C60
			Cloak(false); // slot 280
			return;
		}
		if (ScenarioClass::Instance->Random.RandomRanged(0, 99) < 4) { // 0xA8B230 +0x218; 0x65C7E0
			Cloak(false);
		}
		return;
	}

	StepStage(CloakProgress);
	if (CloakProgress.Value < 0) {
		CloakProgress.Value = 0;
	}
	switch (CloakState) {
	case 1: { // cloaking
		Mark(MarkType::Change); // slot 73
		if (CloakProgress.Rate == 0) {
			CloakProgress.Timer.Start(1);
			CloakProgress.Rate = 1;
		}
		int const look = VisualCharacter(1, nullptr); // slot 26
		if (look == 2) {
			if (!AboveRed(GetHealthPercentage())
				&& ScenarioClass::Instance->Random.RandomRanged(0, 99) < 10) {
				Uncloak(true); // slot 279
			}
			return;
		}
		if (look != 3 && look != 5) {
			return;
		}
		CloakState = 2;
		CloakProgress.Rate = 0;
		CloakProgress.Timer.Start(0);
		CloakProgress.Value = 0;
		Mark(MarkType::Change);
		if (WhatAmI() == AbstractType::Unit && static_cast<UnitClass *>(this)->FlagHouseIndex != -1) { // +0x6CC
			Reveal(); // slot 63
		} else {
			DynamicVectorClass<TechnoClass *> aimers; // no storage, a step of 10
			for (int i = Array.Count - 1; i >= 0; --i) { // 0xA8EC88, 0xA8EC7C
				TechnoClass * const techno = Array.Items[i];
				if (techno->Target != this) { // +0x2B4
					continue;
				}
				// The aimer's owner is read unchecked.
				int const index = techno->Owner->ArrayIndex; // +0x21C; +0x30
				CoordStruct here;
				GetCoords(&here); // slot 18
				if (MapClass::Instance.GetTargetCell(Point2D{here.X, here.Y})->IsSensedByHouse(index) // 0x565730; 0x4870D0
					|| techno->Owner == Owner) {
					aimers.AddItem(techno); // inlined
				}
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma5 (Ares 0.5): a parasite stays in the victim.
				Library::Gamma5::Cloak_Disappearing(this);
			}
			Disappear(false); // slot 55
			if constexpr (Library::Points) {
				Library::Gamma5::Cloak_Disappearing(nullptr);
			}
			for (int i = aimers.Count - 1; i >= 0; --i) {
				aimers.Items[i]->SetTarget(this); // slot 242
			}
		}
		// LIBRARY Delta4 (Phobos 0.4): it stays.
		if (WhatAmI() == AbstractType::Unit && !Owner->IsControlledByHuman() // 0x50B730
			&& !(Library::Points && Library::Delta4::Cloak_Stays())) {
			Scatter(CoordStruct{0, 0, 0}, true, false); // slot 93; 0xB0EA90
		}
		return;
	}
	case 2: // cloaked
		if (ShouldNotBeCloaked()) { // slot 169
			Uncloak(false);
		}
		return;
	case 3: { // uncloaking
		Mark(MarkType::Change);
		int const look = VisualCharacter(1, nullptr);
		if (look == 0) {
			CloakProgress.Rate = 0;
			CloakProgress.Timer.Start(0);
			CloakProgress.Value = 0;
			CloakState = 0;
			CloakDelayTimer.Start(FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->CloakDelay, 900.0))); // +0x240; +0x1410, 0x7E27F8
			Mark(MarkType::Change);
			if constexpr (Library::Points) {
				// LIBRARY Delta3 (Phobos 0.3): the mind-control ring again.
				Library::Delta3::Restore_Ring(this);
			}
		} else if (look == 1) {
			if (IsReadyToCloak()) {
				Cloak(true);
			}
		}
		return;
	}
	default:
		return;
	}
}
