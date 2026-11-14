// TechnoClass in a saved game and in the sync CRC (wave 15b, upper
// range): Load hands the object's pointers to the swizzle manager and
// makes its sound handles again; Save is RadioClass's.

#include "techno/technoclass.h"

#include "game/globals.h"
#include "runtime/crc.h"
#include "session/sessionclass.h"
#include "swizzle/swizzlemanagerclass.h"

#include <new>

// gamemd 0x70BF50 TechnoClass::Load(IStream *)
long TechnoClass::Load(IStream * stream)
{
	long const result = RadioClass::Load(stream); // 0x65AB80
	if (static_cast<int>(result) < 0) {
		return result;
	}
	PlanningToken = nullptr; // +0x514
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110; 0x6CF240
	auto here = [&swizzle](auto *& pointer) {
		swizzle.Swizzle(reinterpret_cast<void **>(&pointer));
	};
	here(Owner); // +0x21C
	ParticleSystemClass ** const systems[8] = {&FireParticleSystem, &SparkParticleSystem, &NaturalParticleSystem,
		&DamageParticleSystem, &RailgunParticleSystem, &unk1ParticleSystem, &unk2ParticleSystem,
		&FiringParticleSystem}; // +0x304 .. +0x320
	for (ParticleSystemClass ** system : systems) {
		here(*system);
	}
	here(InitialOwner);           // +0x14C
	here(BunkerLinkedItem);       // +0x2E4
	here(ArchiveTarget);          // +0x218
	here(QueueUpToEnter);         // +0x500
	here(Target);                 // +0x2B4
	here(LastTarget);             // +0x2B8
	here(CaptureManager);         // +0x2BC
	here(OldTeam);                // +0x434
	here(SpawnManager);           // +0x2D0
	here(SlaveManager);           // +0x2D8
	here(SlaveOwner);             // +0x2DC
	here(MindControlledBy);       // +0x2C0
	here(MindControlledByHouse);  // +0x2CC
	here(OriginallyOwnedByHouse); // +0x2E0
	here(SpawnOwner);             // +0x2D4
	here(Disguise);               // +0x518
	here(DisguisedAsHouse);       // +0x51C
	here(TemporalImUsing);        // +0x274
	here(TemporalTargetingMe);    // +0x278
	here(Airstrike);              // +0x294
	here(DrainTarget);            // +0x1CC
	here(DrainingMe);             // +0x1D0
	here(Transporter);            // +0x11C
	here(DirectRockerLinkedUnit); // +0x2A8
	here(LocomotorTarget);        // +0x2AC
	here(LocomotorSource);        // +0x2B0
	here(BeingManipulatedBy);     // +0x428
	here(ChronoWarpedByHouse);    // +0x42C
	here(Passengers.FirstPassenger); // +0x118
	here(Wave);                   // +0x324
	here(DeployAnim);             // +0x130
	here(BehindAnim);             // +0x12C
	here(MindControlRingAnim);    // +0x2C8
	here(DrainAnim);              // +0x1D4
	// The constructor 0x405BE0 over each sound handle, nothing stopped or
	// freed first (the image held the saved game's words there). It does
	// not write the last word; the C++ constructor would, so it is kept
	// (as ObjectClass::Load does).
	auto fresh = [](AudioController & handle) {
		unsigned const unused = handle.Unused;
		new (&handle) AudioController();
		handle.Unused = unused;
	};
	fresh(TurretRotateSoundController); // +0x488
	IsTurretRotateSoundPlaying = 1;     // +0x49C
	TurretIsRotating = 0;               // +0x4A0
	fresh(GattlingSoundController);     // +0x4A4
	IsGattlingSoundPlaying = false;     // +0x4B8
	unknown_4BC = 0;                    // +0x4BC
	fresh(UnusedGattlingSoundController); // +0x4C0
	IsUnusedGattlingSoundPlaying = false; // +0x4D4
	unknown_4D8 = 0;                    // +0x4D8
	fresh(QueuedVoiceSoundController);  // +0x4DC
	QueuedVoiceIndex = 0xFFFFFFFFu;     // +0x4F0
	unknown_4F4 = 0xFFFFFFFFu;          // +0x4F4
	return 0;
}

// gamemd 0x70C250 TechnoClass::Save(IStream *, BOOL)
long TechnoClass::Save(IStream * stream, int clearDirty)
{
	RadioClass::Save(stream, clearDirty); // 0x65AC40; its answer is dropped
	return 0;
}

namespace {

// CDTimerClass::GetTimeLeft inlined: the frames left, 0 once used up;
// TimeLeft as it is for a stopped timer.
int FramesLeft(CDTimerClass const & timer)
{
	int left = timer.TimeLeft;
	if (timer.StartTime != -1) {
		int const elapsed = Unsorted::CurrentFrame - timer.StartTime; // 0xA8ED84
		left = elapsed < left ? left - elapsed : 0;
	}
	return left;
}

} // namespace

// gamemd 0x70C270 TechnoClass::ComputeCRC(CRCEngine &) const
void TechnoClass::ComputeCRC(CRCEngine & crc) const
{
	RadioClass::ComputeCRC(crc); // 0x65AB10
	crc(Group);                  // +0x214
	crc(ArmorMultiplier);        // +0x158; 0x4A1D90
	crc(FirepowerMultiplier);    // +0x160
	crc(FramesLeft(IdleActionTimer)); // +0x168
	crc(static_cast<int>(DisplayProductionTo)); // +0x210
	crc(CloakState);             // +0x220
	crc(FramesLeft(CloakDelayTimer)); // +0x240
	crc(WarpFactor);             // +0x24C; 0x4A1D70
	crc(unknown_bool_250);       // +0x250; 0x4A1CA0
	crc(LastSightRange);         // +0x260
	crc(PitchAngle);             // +0x2E8
	crc(FramesLeft(RearmTimer)); // +0x2EC
	crc(Ammo);                   // +0x2FC
	crc(FramesLeft(ReloadTimer)); // +0x1FC
	crc(Value);                  // +0x300
	crc(AngleRotatedSideways);   // +0x328
	crc(AngleRotatedForwards);   // +0x32C
	crc(RockingSidewaysPerFrame); // +0x330
	crc(RockingForwardsPerFrame); // +0x334
	crc(IsSinking);              // +0x3CD (+0x3CE is not summed)
	crc(unknown_bool_3CF);       // +0x3CF
	crc(IsUseless);              // +0x3D0
	crc(HasBeenAttacked);        // +0x3D1
	crc(Cloakable);              // +0x3D2
	crc(IsPrimaryFactory);       // +0x3D3
	crc(Spawned);                // +0x3D4
	crc(IsInPlayfield);          // +0x3D5
	crc(IsTether);               // +0x418
	crc(IsAlternativeTether);    // +0x419
	// The player-relative flags only in a campaign (0) or game mode 5.
	int const mode = SessionClass::Instance.GameMode; // 0xA8B238
	if (mode == 0 || mode == 5) {
		crc(IsOwnedByCurrentPlayer);    // +0x41A
		crc(DiscoveredByCurrentPlayer); // +0x41B
		crc(DiscoveredByComputer);      // +0x41C
	}
	crc(unknown_bool_41D);       // +0x41D
	crc(static_cast<int>(EMPLockRemaining)); // +0x504
	crc(static_cast<int>(unknown_bool_41E)); // +0x41E, widened to an int
	crc(static_cast<int>(unknown_bool_41F)); // +0x41F
	crc(static_cast<char>(SightIncrease));   // +0x420; 0x4A1C10
	int const targets = CurrentTargets.Count; // +0x468
	crc(targets);
	for (int i = 0; i < targets; ++i) {
		int const threat = CurrentTargetThreatValues.Items[i]; // +0x444, read first
		crc(CurrentTargets.Items[i]->Fetch_ID()); // +0x45C; the IRTTITypeInfo interface's slot 4
		crc(threat);
	}
	int const attacked = AttackedTargets.Count; // +0x480
	crc(attacked);
	for (int i = 0; i < attacked; ++i) {
		crc(AttackedTargets.Items[i]->Fetch_ID()); // +0x474
	}
}
