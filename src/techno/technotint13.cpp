#include "techno/technoclass.h"

#include "airstrike/airstrikeclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"

// The two tint stage machines TechnoClass::AI (0x6F9E50) steps once a
// frame. Each stage waits on its tint timer, then moves on and restarts the
// timer for the next; GetInvulnerabilityTintIntensity (0x70E380) and
// GetAirstrikeTintIntensity (0x70E4B0) turn the stage and the frames left
// into the tint's strength. The original writes an uninitialized stack word
// into each restarted timer's Clock (+0x04); CDTimerClass::Start leaves it.

// gamemd 0x70E5A0 TechnoClass::UpdateIronCurtainTint() (?)
void TechnoClass::UpdateIronCurtainTint()
{
	if (!IsIronCurtained()) { // slot 88
		IronTintStage = 0; // +0x1A4
		return;
	}
	CDTimerClass & tint = IronTintTimer; // +0x198
	switch (IronTintStage) {
	case 0:
		IronTintStage = 1;
		tint.Start(6);
		return;
	case 1:
		if (tint.GetTimeLeft() == 0) {
			IronTintStage = 2;
			tint.Start(4);
		}
		return;
	case 2:
		if (tint.GetTimeLeft() == 0) {
			IronTintStage = 3;
			tint.Start(ScenarioClass::Instance->Random.RandomRanged(-5, 5) + 20); // 0xA8B230 +0x218; 0x65C7E0
		}
		return;
	case 3:
		if (tint.GetTimeLeft() == 0) {
			IronTintStage = 4;
			tint.Start(8);
		}
		return;
	case 4:
		if (tint.GetTimeLeft() == 0) {
			IronTintStage = 5;
			tint.Start(16);
		}
		return;
	case 5:
		// The pulse repeats (4, 5, 4, ...) until the curtain has fewer
		// than 54 frames left.
		if (tint.GetTimeLeft() == 0) {
			if (IronCurtainTimer.GetTimeLeft() < 0x36) { // +0x18C; 0x4B4D70
				IronTintStage = 6;
				return;
			}
			IronTintStage = 4;
			tint.Start(8);
		}
		return;
	case 6:
		// Held until the curtain's last 30 frames.
		if (IronCurtainTimer.GetTimeLeft() <= 0x1E) { // 0x4B4D70
			IronTintStage = 7;
			tint.Start(6);
		}
		return;
	case 7:
		if (tint.GetTimeLeft() == 0) {
			IronTintStage = 8;
			tint.Start(4);
		}
		return;
	case 8:
		if (tint.GetTimeLeft() == 0) {
			IronTintStage = 9;
			tint.Start(20);
		}
		return;
	case 9:
		if (tint.GetTimeLeft() == 0) {
			IronTintStage = 10;
		}
		return;
	default:
		IronTintStage = 10;
		return;
	}
}

// gamemd 0x70E920 TechnoClass::UpdateAirstrikeTint() (?)
void TechnoClass::UpdateAirstrikeTint()
{
	// Only a building that the airstrike pointing at it (+0x294) targets.
	// The original tests `this` for null first (and would then write
	// through it).
	if (WhatAmI() != AbstractType::Building || Airstrike == nullptr) { // slot 11
		AirstrikeTintStage = 0; // +0x1C0
		return;
	}
	ObjectClass const * const self = WhatAmI() == AbstractType::Building ? this : nullptr;
	if (Airstrike->Target != self) { // +0x50
		AirstrikeTintStage = 0;
		return;
	}
	CDTimerClass & tint = AirstrikeTintTimer; // +0x1B4
	switch (AirstrikeTintStage) {
	case 0:
		AirstrikeTintStage = 1;
		tint.Start(6);
		return;
	case 1:
		if (tint.GetTimeLeft() == 0) {
			AirstrikeTintStage = 2;
			tint.Start(4);
		}
		return;
	case 2:
		if (tint.GetTimeLeft() == 0) {
			AirstrikeTintStage = 3;
			tint.Start(ScenarioClass::Instance->Random.RandomRanged(-5, 5) + 20); // 0xA8B230 +0x218; 0x65C7E0
		}
		return;
	case 3:
		if (tint.GetTimeLeft() == 0) {
			AirstrikeTintStage = 4;
			tint.Start(0x40);
		}
		return;
	case 4:
		if (tint.GetTimeLeft() == 0) {
			AirstrikeTintStage = 5;
			tint.Start(0x40);
		}
		return;
	case 5:
		// The pulse repeats (4, 5, 4, ...) until the airstrike has fewer
		// than 158 frames left.
		if (tint.GetTimeLeft() == 0) {
			if (AirstrikeTimer.GetTimeLeft() < 0x9E) { // +0x1A8; 0x4B4D70
				AirstrikeTintStage = 6;
				return;
			}
			AirstrikeTintStage = 4;
			tint.Start(0x40);
		}
		return;
	case 6:
		if (AirstrikeTimer.GetTimeLeft() <= 0x1E) { // 0x4B4D70
			AirstrikeTintStage = 7;
			tint.Start(6);
		}
		return;
	case 7:
		if (tint.GetTimeLeft() == 0) {
			AirstrikeTintStage = 8;
			tint.Start(4);
		}
		return;
	case 8:
		if (tint.GetTimeLeft() == 0) {
			AirstrikeTintStage = 9;
			tint.Start(20);
		}
		return;
	case 9:
		if (tint.GetTimeLeft() == 0) {
			AirstrikeTintStage = 10;
		}
		return;
	default:
		AirstrikeTintStage = 10;
		return;
	}
}
