// TechnoClass::PointerExpired (wave 15b, upper range): every reference a
// techno keeps to an object that is going away.

#include "techno/technoclass.h"

#include "runtime/fixes.h"
#include "aircraft/aircraftclass.h"
#include "airstrike/airstrikeclass.h"
#include "anim/animclass.h"
#include "capture/capturemanagerclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/delta4.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "particle/particlesystemclass.h"
#include "scenario/scenarioclass.h"
#include "spawn/spawnmanagerclass.h"
#include "team/teamclass.h"
#include "temporal/temporalclass.h"
#include "wave/waveclass.h"

namespace {

// The drain link between `drainer` and its target is cut: the drain
// animation is told to go (slot 62) and forgotten; the target forgets the
// drainer and its house rechecks its power.
void CutDrain(TechnoClass * drainer)
{
	if (drainer->DrainAnim != nullptr) { // +0x1D4
		drainer->DrainAnim->UnInit(); // slot 62
		drainer->DrainAnim = nullptr;
	}
	if (drainer->DrainTarget != nullptr) { // +0x1CC
		drainer->DrainTarget->DrainingMe = nullptr; // +0x1D0
		if (drainer->DrainTarget->Owner != nullptr) { // +0x21C
			drainer->DrainTarget->Owner->RecheckPower = true; // +0x5778
		}
		drainer->DrainTarget = nullptr;
	}
}

} // namespace

// gamemd 0x7077C0 TechnoClass::PointerExpired(AbstractClass *, bool)
void TechnoClass::PointerExpired(AbstractClass * object, bool removed)
{
	RadioClass::PointerExpired(object, removed); // 0x65AAC0
	if (removed) {
		Passengers.RemovePassenger(static_cast<FootClass *>(object)); // +0x114; 0x4734B0
	}
	bool lost = true; // the target is lost (the stack slot of `object`, reused)
	if (object == SpawnOwner) { // +0x2D4
		if constexpr (Library::Points) {
			// LIBRARY Gamma6 (Ares 0.6): a carrier that cloaks stays it;
			// LIBRARY Delta4 (Phobos 0.4): one that boards too.
			if (!Library::Gamma6::Only_Cloaking(object, removed) && !Library::Delta4::Keeps_Firer(object, removed)) {
				SpawnOwner = nullptr;
			}
		} else {
			SpawnOwner = nullptr;
		}
	}
	if (object == OriginallyOwnedByHouse) { // +0x2E0
		OriginallyOwnedByHouse = nullptr;
	}
	if (object == MindControlledByHouse) { // +0x2CC
		MindControlledByHouse = nullptr;
	}
	if (object == TemporalTargetingMe) { // +0x278
		TemporalTargetingMe = nullptr;
	}
	if (object == Airstrike) { // +0x294
		Airstrike = nullptr;
	}
	if (object == BeingManipulatedBy) { // +0x428
		BeingManipulatedBy = nullptr;
	}
	if (object == BunkerLinkedItem && Unsorted::ScenarioInit != 0) { // +0x2E4; 0xA8E7AC
		BunkerLinkedItem = nullptr;
	}
	if (object == DrainTarget) { // +0x1CC
		CutDrain(this);
		DrainTarget = nullptr;
	}
	TechnoClass * const transporter = Transporter; // +0x11C
	if (object == transporter && transporter != nullptr
		&& (!transporter->IsAlive || transporter->Health == 0 || Unsorted::ScenarioInit != 0)) { // +0x90, +0x6C
		Transporter = nullptr;
	}
	TechnoClass * const drainer = DrainingMe; // +0x1D0
	if (object == drainer) {
		CutDrain(drainer);
		DrainingMe = nullptr;
	}
	if (object == DrainAnim) { // +0x1D4
		DrainAnim = nullptr;
	}
	if (object == MindControlRingAnim) { // +0x2C8
		MindControlRingAnim = nullptr;
	}
	if (object == DeployAnim) { // +0x130
		DeployAnim = nullptr;
	}
	// A techno that merely left the map where this object's house senses
	// its cell is not lost as a target.
	CoordStruct where{};
	bool whereRead = false;
	if (!removed && object != nullptr
		&& (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) { // +0x14
		object->GetCoords(&where); // slot 18
		whereRead = true;
		CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y}); // 0x87F7E8; 0x565730
		// The owner's index is read unchecked.
		bool owned = true;
		if constexpr (Fixes::Enabled) {
			// FIX ExpiredNoOwner: the executable reads the owner's index
			// unchecked (through null for a techno without an owner); this
			// lets such a techno sense nothing.
			owned = Owner != nullptr;
		}
		if (owned && cell->IsSensedByHouse(Owner->ArrayIndex)) { // +0x21C, house +0x30; 0x4870D0
			lost = false;
		}
	}
	// A null object (with a null target, not removed) is asked for its
	// house through null.
	bool same = false;
	if (!removed && Target == object && lost) {
		if constexpr (Fixes::Enabled) {
			// FIX ExpiredNullObject: the executable asks a null object
			// (with a null target) for its house through null; this counts
			// it as this house's, and nothing happens.
			same = object == nullptr || object->GetOwningHouse() == Owner;
		} else {
			same = object->GetOwningHouse() == Owner; // slot 15
		}
	}
	if (Target == object && lost // +0x2B4
		&& !(!removed && same)) {
		// TargetingTimer's frames left (GetTimeLeft inlined); an expired
		// timer is left alone.
		int left = TargetingTimer.TimeLeft; // +0x188
		bool running = true;
		if (TargetingTimer.StartTime != -1) { // +0x180
			int const elapsed = Unsorted::CurrentFrame - TargetingTimer.StartTime; // 0xA8ED84
			if (elapsed < left) {
				left -= elapsed;
			} else {
				running = false;
			}
		}
		if (running && left > 10 && Unsorted::ScenarioInit == 0) {
			int const frames = ScenarioClass::Instance->Random.RandomRanged(4, 8); // 0xA8B230 +0x218; 0x65C7E0
			TargetingTimer.StartTime = Unsorted::CurrentFrame;
			// The clock word gets the stack word above the coordinates'
			// X: their Y when they were read; otherwise a word nothing set,
			// and the field is left alone.
			if (whereRead) {
				TargetingTimer.Clock = where.Y; // +0x184
			}
			TargetingTimer.TimeLeft = frames;
		}
		SetTarget(nullptr); // slot 242
		if (MissionIsOverriden()) { // slot 127
			Mission_Revert(); // slot 126
			if (WhatAmI() == AbstractType::Aircraft && CurrentMission == Mission::Patrol) { // slot 11; +0xAC
				MissionStatus = 0; // +0xBC
				static_cast<AircraftClass *>(this)->IsLocked = false; // +0x6D2
			}
		}
	}
	if (LastTarget == object && lost) { // +0x2B8
		LastTarget = nullptr;
	}
	if (Owner == object) { // +0x21C
		Owner = nullptr;
		IsOwnedByCurrentPlayer = false; // +0x41A
	}
	if (IsDisguised() && GetDisguiseHouse(true) == object) { // slots 49, 52
		ClearDisguise(); // slot 284
	}
	ParticleSystemClass ** const systems[8] = {&FireParticleSystem, &SparkParticleSystem, &NaturalParticleSystem,
		&DamageParticleSystem, &RailgunParticleSystem, &unk1ParticleSystem, &unk2ParticleSystem,
		&FiringParticleSystem}; // +0x304 .. +0x320
	for (ParticleSystemClass ** system : systems) {
		if (*system == object) {
			*system = nullptr;
		}
	}
	if (Wave == object) { // +0x324
		Wave = nullptr;
	}
	if (removed) {
		if (QueueUpToEnter == object) { // +0x500
			QueueUpToEnter = nullptr;
		}
		if (ArchiveTarget == object) { // +0x218
			ArchiveTarget = nullptr;
		}
		if (CaptureManager != nullptr) { // +0x2BC
			CaptureManager->ForgetUnit(static_cast<TechnoClass *>(object)); // 0x471F90
		}
	}
	if (SpawnManager != nullptr) { // +0x2D0
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): a spawn deleted alive is lost.
			Library::Delta4::Spawn_Removed(SpawnManager, object, removed);
			// LIBRARY Gamma6 (Ares 0.6): its spawns live on when it cloaks.
			if (object != static_cast<AbstractClass *>(this) || !Library::Gamma6::Only_Cloaking(object, removed)) {
				SpawnManager->UnlinkPointer(object);
			}
		} else {
			SpawnManager->UnlinkPointer(object); // 0x6B7C60
		}
	}
	if (TemporalImUsing != nullptr) { // +0x274
		TemporalImUsing->ForgetTechno(static_cast<TechnoClass *>(object)); // 0x71AB60
	}
	if (Airstrike != nullptr && Airstrike->Owner == this) { // +0x294, strike +0x4C
		Airstrike->InvalidatePointer(object); // 0x41D540
	}
	if (object == DirectRockerLinkedUnit) { // +0x2A8
		DirectRockerLinkedUnit->DirectRockerLinkedUnit = nullptr;
		DirectRockerLinkedUnit = nullptr;
	}
	if (object == LocomotorTarget) { // +0x2AC
		ReleaseLocomotor(true); // 0x70FEE0
		if (LocomotorTarget != nullptr) {
			LocomotorTarget->LocomotorSource = nullptr; // +0x2B0
			LocomotorTarget = nullptr;
		}
	}
	if (object == LocomotorSource) { // +0x2B0
		LocomotorSource->ReleaseLocomotor(true); // the source's
		if (LocomotorSource != nullptr) {
			LocomotorSource->LocomotorTarget = nullptr; // +0x2AC
			LocomotorSource = nullptr;
		}
	}
	if (object == OldTeam) { // +0x434
		OldTeam = nullptr;
	}
	if (object == BehindAnim) { // +0x12C
		BehindAnim = nullptr;
	}
	// The object leaves the current targets with its threat value (same
	// index), then the attacked targets.
	for (int i = 0; i < CurrentTargets.Count; ++i) { // +0x468, +0x45C
		if (CurrentTargets.Items[i] == object) {
			CurrentTargetThreatValues.RemoveItem(i); // +0x440, inline
			int const index = CurrentTargets.FindItemIndex(object); // through the vtable (slot 4)
			if (index != -1) {
				CurrentTargets.RemoveItem(index);
			}
			break;
		}
	}
	int const attacked = AttackedTargets.FindItemIndex(object); // +0x470
	if (attacked != -1) {
		AttackedTargets.RemoveItem(attacked);
	}
}
