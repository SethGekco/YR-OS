// TechnoClass in a saved game and in the sync CRC (wave 15b, upper
// range): Load hands the object's pointers to the swizzle manager and
// makes its sound handles again; Save is RadioClass's.

#include "techno/technoclass.h"

#include "runtime/fixes.h"
#include "game/globals.h"
#include "runtime/crc.h"
#include "session/sessionclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

#include <bit>
#include <cstdint>
#include <initializer_list>
#include <new>
#include <type_traits>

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

// gamemd 0x6F4300 TechnoClass::TechnoClass(NoInit)
void TechnoClass::ConstructNoInit()
{
	// The radio part's no-init constructor (0x65A7E0) is ObjectClass's
	// (0x5F3B50) and the vtables of the object and its link vector: the
	// language's part, nothing to do here.
	int const now = Unsorted::CurrentFrame; // 0xA8ED84, read again before each timer
	// Each timer started at the frame with nothing left; the clock word
	// (+0x04) is kept.
	AirstrikeTimer.StartTime = now;     // +0x1A8
	AirstrikeTimer.TimeLeft = 0;        // +0x1B0
	AirstrikeTintTimer.StartTime = now; // +0x1B4
	AirstrikeTintTimer.TimeLeft = 0;    // +0x1BC
	CloakProgress.Value = 0;            // +0x224
	CloakProgress.HasChanged = false;   // +0x228
	CloakProgress.Timer.StartTime = now; // +0x22C
	CloakProgress.Timer.TimeLeft = 0;   // +0x234
	CloakProgress.Rate = 0;             // +0x238
	CloakProgress.Step = 1;             // +0x23C
	// The no-init constructor 0x426620 over +0x358 (inside UnloadTimer)
	// only answers its object.
	// Both recoils: travel 2 pixels over 1 frame, held 1, back over 1;
	// moved nothing, inactive. TravelPerFrame and TravelFramesLeft keep the
	// loaded words.
	for (RecoilData * const recoil : {&TurretRecoil, &BarrelRecoil}) { // +0x3D8, +0x3F8
		recoil->Travel = 2;
		recoil->CompressFrames = 1;
		recoil->RecoverFrames = 1;
		recoil->HoldFrames = 1;
		recoil->TravelSoFar = 0.0f;
		recoil->State = RecoilData::Inactive;
	}
	// The three lists constructed anew (0x477BE0, 0x4E0E80 with no
	// capacity, then their vtables 0x7E4E78 and 0x7E91EC): what the image
	// held is forgotten, nothing freed.
	auto fresh_list = [](auto & list) {
		list.Items = nullptr;
		list.Capacity = 0;
		list.IsInitialized = true;
		list.IsAllocated = false;
		list.CapacityIncrement = 10;
		list.Count = 0;
	};
	fresh_list(CurrentTargetThreatValues); // +0x440
	fresh_list(CurrentTargets);            // +0x458
	fresh_list(AttackedTargets);           // +0x470
	// (The object's four vtables, 0x7F4960, 0x7F4944, 0x7F493C, 0x7F4934,
	// are the language's part.) Whether the object is in Array (0xA8EC78)
	// is looked up before the handles are made.
	bool const listed = Array.FindItemIndex(this) >= 0;
	// The constructor 0x405BE0 over each sound handle, nothing stopped or
	// freed first; it does not write the last word, which is kept (as Load
	// does). Their flags are not touched here.
	auto fresh_handle = [](AudioController & handle) {
		unsigned const unused = handle.Unused;
		new (&handle) AudioController();
		handle.Unused = unused;
	};
	fresh_handle(TurretRotateSoundController);   // +0x488
	fresh_handle(GattlingSoundController);       // +0x4A4
	fresh_handle(UnusedGattlingSoundController); // +0x4C0
	fresh_handle(QueuedVoiceSoundController);    // +0x4DC
	QueuedVoiceIndex = 0xFFFFFFFFu; // +0x4F0
	unknown_4F4 = 0xFFFFFFFFu;      // +0x4F4
	// DynamicVectorClass::AddItem inlined: a full vector that cannot grow
	// leaves the object out.
	if (!listed) {
		Array.AddItem(this);
	}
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

namespace {

template<class>
inline constexpr bool Unhandled = false;

// Not a game function: one field at `at` in the save image, written
// (Packing) or taken back. Pointers go as their 32-bit ids, bools and
// chars as one byte, shorts as two, floats and doubles as their bits;
// the structures field by field at their offsets.
template<bool Packing>
struct ImageField
{
	using Bytes = std::conditional_t<Packing, unsigned char *, unsigned char const *>;
	Bytes image;

	void Word(int at, unsigned & value) const
	{
		if constexpr (Packing) {
			TriggerImage::Put32(image, at, value);
		} else {
			value = TriggerImage::Get32(image, at);
		}
	}

	template<class T>
	void operator()(int at, T & field) const
	{
		using U = std::remove_const_t<T>;
		if constexpr (std::is_pointer_v<U>) {
			unsigned id = TriggerImage::IdOf(field);
			Word(at, id);
			if constexpr (!Packing) {
				field = TriggerImage::FromId<std::remove_pointer_t<U>>(id);
			}
		} else if constexpr (std::is_same_v<U, bool>) {
			if constexpr (Packing) {
				image[at] = field ? 1 : 0;
			} else {
				field = image[at] != 0;
			}
		} else if constexpr (std::is_same_v<U, float>) {
			unsigned bits = std::bit_cast<unsigned>(field);
			Word(at, bits);
			if constexpr (!Packing) {
				field = std::bit_cast<float>(bits);
			}
		} else if constexpr (std::is_same_v<U, double>) {
			std::uint64_t const all = std::bit_cast<std::uint64_t>(field);
			unsigned low = static_cast<unsigned>(all);
			unsigned high = static_cast<unsigned>(all >> 32);
			Word(at, low);
			Word(at + 4, high);
			if constexpr (!Packing) {
				field = std::bit_cast<double>(static_cast<std::uint64_t>(low) | static_cast<std::uint64_t>(high) << 32);
			}
		} else if constexpr (std::is_integral_v<U> && sizeof(U) == 1) {
			if constexpr (Packing) {
				image[at] = static_cast<unsigned char>(field);
			} else {
				field = static_cast<U>(image[at]);
			}
		} else if constexpr (std::is_integral_v<U> && sizeof(U) == 2) {
			if constexpr (Packing) {
				TriggerImage::Put16(image, at, static_cast<unsigned short>(field));
			} else {
				field = static_cast<U>(TriggerImage::Get16(image, at));
			}
		} else if constexpr (std::is_integral_v<U> && sizeof(U) == 4) {
			unsigned word = static_cast<unsigned>(field);
			Word(at, word);
			if constexpr (!Packing) {
				field = static_cast<U>(word);
			}
		} else if constexpr (std::is_same_v<U, CDTimerClass>) {
			(*this)(at, field.StartTime);
			(*this)(at + 0x04, field.Clock);
			(*this)(at + 0x08, field.TimeLeft);
		} else if constexpr (std::is_same_v<U, StageClass>) {
			(*this)(at, field.Value);
			(*this)(at + 0x04, field.HasChanged);
			(*this)(at + 0x08, field.Timer);
			(*this)(at + 0x14, field.Rate);
			(*this)(at + 0x18, field.Step);
		} else if constexpr (std::is_same_v<U, FlashData>) {
			(*this)(at, field.DurationRemaining);
			(*this)(at + 0x04, field.FlashingNow);
		} else if constexpr (std::is_same_v<U, PassengersClass>) {
			(*this)(at, field.NumPassengers);
			(*this)(at + 0x04, field.FirstPassenger);
		} else if constexpr (std::is_same_v<U, VeterancyStruct>) {
			(*this)(at, field.Veterancy);
		} else if constexpr (std::is_same_v<U, Point2D>) {
			(*this)(at, field.X);
			(*this)(at + 0x04, field.Y);
		} else if constexpr (std::is_same_v<U, CoordStruct>) {
			(*this)(at, field.X);
			(*this)(at + 0x04, field.Y);
			(*this)(at + 0x08, field.Z);
		} else if constexpr (std::is_same_v<U, StorageClass>) {
			for (int i = 0; i < StorageClass::TiberiumCount; ++i) {
				(*this)(at + 4 * i, field.Tiberiums[i]);
			}
		} else if constexpr (std::is_same_v<U, TransitionTimer>) {
			(*this)(at, field.Rate1);
			(*this)(at + 0x08, field.ActionTimer);
			(*this)(at + 0x14, field.Rate2);
			(*this)(at + 0x18, field.State1);
			(*this)(at + 0x19, field.State2);
		} else if constexpr (std::is_same_v<U, DirStruct>) {
			(*this)(at, field.Raw);
			(*this)(at + 0x02, field.Padding);
		} else if constexpr (std::is_same_v<U, FacingClass>) {
			(*this)(at, field.DesiredFacing);
			(*this)(at + 0x04, field.StartFacing);
			(*this)(at + 0x08, field.RotationTimer);
			(*this)(at + 0x14, field.ROT);
		} else if constexpr (std::is_same_v<U, RecoilData>) {
			(*this)(at, field.Travel);
			(*this)(at + 0x04, field.CompressFrames);
			(*this)(at + 0x08, field.RecoverFrames);
			(*this)(at + 0x0C, field.HoldFrames);
			(*this)(at + 0x10, field.TravelPerFrame);
			(*this)(at + 0x14, field.TravelSoFar);
			(*this)(at + 0x18, field.State);
			(*this)(at + 0x1C, field.TravelFramesLeft);
		} else {
			static_assert(Unhandled<U>, "a field type the image does not know");
		}
	}
};

// TechnoClass's declared fields at their offsets, but for the three target
// lists, the four sound handles and FiringRadBeam (see Pack_Image).
template<class Techno, class Visit>
void Techno_Fields(Techno & techno, Visit const & visit)
{
	visit(0xF0, techno.Flashing);
	visit(0xF8, techno.Animation);
	visit(0x114, techno.Passengers);
	visit(0x11C, techno.Transporter);
	visit(0x120, techno.LastFireBulletFrame);
	visit(0x124, techno.CurrentTurretNumber);
	visit(0x128, techno.unknown_int_128);
	visit(0x12C, techno.BehindAnim);
	visit(0x130, techno.DeployAnim);
	visit(0x134, techno.InAir);
	visit(0x138, techno.CurrentWeaponNumber);
	visit(0x13C, techno.CurrentRanking);
	visit(0x140, techno.CurrentGattlingStage);
	visit(0x144, techno.GattlingValue);
	visit(0x148, techno.TurretAnimFrame);
	visit(0x14C, techno.InitialOwner);
	visit(0x150, techno.Veterancy);
	visit(0x158, techno.ArmorMultiplier);
	visit(0x160, techno.FirepowerMultiplier);
	visit(0x168, techno.IdleActionTimer);
	visit(0x174, techno.RadarFlashTimer);
	visit(0x180, techno.TargetingTimer);
	visit(0x18C, techno.IronCurtainTimer);
	visit(0x198, techno.IronTintTimer);
	visit(0x1A4, techno.IronTintStage);
	visit(0x1A8, techno.AirstrikeTimer);
	visit(0x1B4, techno.AirstrikeTintTimer);
	visit(0x1C0, techno.AirstrikeTintStage);
	visit(0x1C4, techno.ForceShielded);
	visit(0x1C8, techno.Deactivated);
	visit(0x1CC, techno.DrainTarget);
	visit(0x1D0, techno.DrainingMe);
	visit(0x1D4, techno.DrainAnim);
	visit(0x1D8, techno.Disguised);
	visit(0x1DC, techno.DisguiseCreationFrame);
	visit(0x1E0, techno.InfantryBlinkTimer);
	visit(0x1EC, techno.DisguiseBlinkTimer);
	visit(0x1F8, techno.UnlimboingInfantry);
	visit(0x1FC, techno.ReloadTimer);
	visit(0x208, techno.RadarPosition);
	visit(0x210, techno.DisplayProductionTo);
	visit(0x214, techno.Group);
	visit(0x218, techno.ArchiveTarget);
	visit(0x21C, techno.Owner);
	visit(0x220, techno.CloakState);
	visit(0x224, techno.CloakProgress);
	visit(0x240, techno.CloakDelayTimer);
	visit(0x24C, techno.WarpFactor);
	visit(0x250, techno.unknown_bool_250);
	visit(0x254, techno.LastSightCoords);
	visit(0x260, techno.LastSightRange);
	visit(0x264, techno.LastSightHeight);
	visit(0x268, techno.GapSuperCharged);
	visit(0x269, techno.GeneratingGap);
	visit(0x26C, techno.GapRadius);
	visit(0x270, techno.BeingWarpedOut);
	visit(0x271, techno.WarpingOut);
	visit(0x272, techno.unknown_bool_272);
	visit(0x274, techno.TemporalImUsing);
	visit(0x278, techno.TemporalTargetingMe);
	visit(0x27C, techno.IsImmobilized);
	visit(0x280, techno.unknown_280);
	visit(0x284, techno.ChronoLockRemaining);
	visit(0x288, techno.ChronoDestCoords);
	visit(0x294, techno.Airstrike);
	visit(0x298, techno.Berzerk);
	visit(0x29C, techno.BerzerkDurationLeft);
	visit(0x2A0, techno.SprayOffsetIndex);
	visit(0x2A4, techno.Uncrushable);
	visit(0x2A8, techno.DirectRockerLinkedUnit);
	visit(0x2AC, techno.LocomotorTarget);
	visit(0x2B0, techno.LocomotorSource);
	visit(0x2B4, techno.Target);
	visit(0x2B8, techno.LastTarget);
	visit(0x2BC, techno.CaptureManager);
	visit(0x2C0, techno.MindControlledBy);
	visit(0x2C4, techno.MindControlledByAUnit);
	visit(0x2C8, techno.MindControlRingAnim);
	visit(0x2CC, techno.MindControlledByHouse);
	visit(0x2D0, techno.SpawnManager);
	visit(0x2D4, techno.SpawnOwner);
	visit(0x2D8, techno.SlaveManager);
	visit(0x2DC, techno.SlaveOwner);
	visit(0x2E0, techno.OriginallyOwnedByHouse);
	visit(0x2E4, techno.BunkerLinkedItem);
	visit(0x2E8, techno.PitchAngle);
	visit(0x2EC, techno.RearmTimer);
	visit(0x2F8, techno.ChargeTurretDelay);
	visit(0x2FC, techno.Ammo);
	visit(0x300, techno.Value);
	visit(0x304, techno.FireParticleSystem);
	visit(0x308, techno.SparkParticleSystem);
	visit(0x30C, techno.NaturalParticleSystem);
	visit(0x310, techno.DamageParticleSystem);
	visit(0x314, techno.RailgunParticleSystem);
	visit(0x318, techno.unk1ParticleSystem);
	visit(0x31C, techno.unk2ParticleSystem);
	visit(0x320, techno.FiringParticleSystem);
	visit(0x324, techno.Wave);
	visit(0x328, techno.AngleRotatedSideways);
	visit(0x32C, techno.AngleRotatedForwards);
	visit(0x330, techno.RockingSidewaysPerFrame);
	visit(0x334, techno.RockingForwardsPerFrame);
	visit(0x338, techno.HijackerInfantryType);
	visit(0x33C, techno.Tiberium);
	visit(0x34C, techno.unknown_34C);
	visit(0x350, techno.UnloadTimer);
	visit(0x370, techno.BarrelFacing);
	visit(0x388, techno.PrimaryFacing);
	visit(0x3A0, techno.SecondaryFacing);
	visit(0x3B8, techno.CurrentBurstIndex);
	visit(0x3BC, techno.TargetLaserTimer);
	visit(0x3C8, techno.unknown_short_3C8);
	visit(0x3CA, techno.SinkClipLine);
	visit(0x3CC, techno.CountedAsOwned);
	visit(0x3CD, techno.IsSinking);
	visit(0x3CE, techno.WasSinkingAlready);
	visit(0x3CF, techno.unknown_bool_3CF);
	visit(0x3D0, techno.IsUseless);
	visit(0x3D1, techno.HasBeenAttacked);
	visit(0x3D2, techno.Cloakable);
	visit(0x3D3, techno.IsPrimaryFactory);
	visit(0x3D4, techno.Spawned);
	visit(0x3D5, techno.IsInPlayfield);
	visit(0x3D8, techno.TurretRecoil);
	visit(0x3F8, techno.BarrelRecoil);
	visit(0x418, techno.IsTether);
	visit(0x419, techno.IsAlternativeTether);
	visit(0x41A, techno.IsOwnedByCurrentPlayer);
	visit(0x41B, techno.DiscoveredByCurrentPlayer);
	visit(0x41C, techno.DiscoveredByComputer);
	visit(0x41D, techno.unknown_bool_41D);
	visit(0x41E, techno.unknown_bool_41E);
	visit(0x41F, techno.unknown_bool_41F);
	visit(0x420, techno.SightIncrease);
	visit(0x421, techno.RecruitableA);
	visit(0x422, techno.RecruitableB);
	visit(0x423, techno.IsRadarTracked);
	visit(0x424, techno.IsOnCarryall);
	visit(0x425, techno.IsCrashing);
	visit(0x426, techno.WasCrashingAlready);
	visit(0x427, techno.IsBeingManipulated);
	visit(0x428, techno.BeingManipulatedBy);
	visit(0x42C, techno.ChronoWarpedByHouse);
	visit(0x430, techno.unknown_bool_430);
	visit(0x431, techno.IsMouseHovering);
	visit(0x432, techno.ShouldBeReselectOnUnlimbo);
	visit(0x434, techno.OldTeam);
	visit(0x438, techno.CountedAsOwnedSpecial);
	visit(0x439, techno.Absorbed);
	visit(0x43A, techno.unknown_bool_43A);
	visit(0x43C, techno.unknown_43C);
	visit(0x49C, techno.IsTurretRotateSoundPlaying);
	visit(0x4A0, techno.TurretIsRotating);
	visit(0x4B8, techno.IsGattlingSoundPlaying);
	visit(0x4BC, techno.unknown_4BC);
	visit(0x4D4, techno.IsUnusedGattlingSoundPlaying);
	visit(0x4D8, techno.unknown_4D8);
	visit(0x4F0, techno.QueuedVoiceIndex);
	visit(0x4F4, techno.unknown_4F4);
	visit(0x4F8, techno.unknown_bool_4F8);
	visit(0x4FC, techno.unknown_4FC);
	visit(0x500, techno.QueueUpToEnter);
	visit(0x504, techno.EMPLockRemaining);
	visit(0x508, techno.ThreatPosed);
	visit(0x50C, techno.ShouldLoseTargetNow);
	visit(0x514, techno.PlanningToken);
	visit(0x518, techno.Disguise);
	visit(0x51C, techno.DisguisedAsHouse);
}

// A target list's words (the vtable word zero): Items as its id,
// Capacity, the two flags, Count and CapacityIncrement.
template<class T>
void Put_List(unsigned char * image, int at, DynamicVectorClass<T> const & list)
{
	ImageField<true> const put{image};
	put(at + 0x04, list.Items);
	put(at + 0x08, list.Capacity);
	put(at + 0x0C, list.IsInitialized);
	put(at + 0x0D, list.IsAllocated);
	put(at + 0x10, list.Count);
	put(at + 0x14, list.CapacityIncrement);
}

} // namespace

void TechnoClass::Pack_Image(unsigned char * image) const
{
	RadioClass::Pack_Image(image);
	if (Size() < 0x520) {
		return;
	}
	Techno_Fields(*this, ImageField<true>{image});
	Put_List(image, 0x440, CurrentTargetThreatValues);
	Put_List(image, 0x458, CurrentTargets);
	Put_List(image, 0x470, AttackedTargets);
	TriggerImage::Put32(image, 0x510, TriggerImage::IdOf(FiringRadBeam));
}

void TechnoClass::Unpack_Image(unsigned char const * image)
{
	RadioClass::Unpack_Image(image);
	if (Size() < 0x520) {
		return;
	}
	Techno_Fields(*this, ImageField<false>{image});
	if constexpr (Fixes::Enabled) {
		// FIX LoadStaleRadBeam: the executable takes back FiringRadBeam
		// (+0x510) as the saving game wrote it (it is not handed to the
		// swizzle manager), a stale pointer C++ cannot reproduce (the
		// default takes the image's word back as the pointer); this takes
		// it back as null.
		FiringRadBeam = nullptr;
	} else {
		FiringRadBeam = TriggerImage::FromId<RadBeam>(TriggerImage::Get32(image, 0x510));
	}
}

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
