// FootClass::Update (wave 20b, lower range): one logic frame of a foot, read
// in the pseudocode and the disassembly of 0x4DA530. The Unit, Infantry and
// Aircraft Update bodies (0x7360C0, 0x51BAB0, 0x414BB0) call it first.
#include "foot/footclass.h"

#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta6.h"
#include "library/gamma10.h"
#include "library/gamma11.h"
#include "library/gamma6.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "parasite/parasiteclass.h"
#include "library/alpha4.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/randomizer.h"
#include "trigger/tagclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"

namespace {

// Whether the locomotor says the foot is moving (ILocomotion slot 32,
// Is_Moving_Now); defined below Update.
bool MovingNow(FootClass const & foot);

// A walk or idle frame may be counted: neither being warped out (slot 117)
// nor phasing in (slot 118), and not held by a magnetron.
bool MayStep(FootClass const & foot)
{
	return !foot.IsBeingWarpedOut() && !foot.IsWarpingIn() && !foot.IsAttackedByLocomotor; // +0x6AD
}

// Whether `rate` frames have passed (the frame a multiple of it, signed
// idiv); defined below Update.
bool Every(int rate);

} // namespace

// gamemd 0x4DA530 FootClass::Update()
void FootClass::Update()
{
	TechnoClass::Update(); // 0x6F9E50
	if (!IsAlive) { // +0x90
		return;
	}
	unknown_bool_6B3 = false; // +0x6B3
	if constexpr (Library::Points) {
		// LIBRARY Gamma11 Convert.Water=, Convert.Land= (Ares 2.0).
		Library::Gamma11::Convert_On_Cell(this);
	}

	// Radiation: every RadApplicationDelay frames a foot on the ground and
	// on the map that is not immune takes its cell's level times
	// RadLevelFactor (chopped, then cut toward zero) as damage from the
	// RadSiteWarhead, no distance, no attacker, passengers kept in.
	if (Every(RulesClass::Instance->RadApplicationDelay) // 0x8871E0; +0x1808
		// LIBRARY Gamma10 RADIMMUNE (Ares 0.E).
		&& !(Library::Points ? Library::Gamma10::Immune(this, Library::Gamma10::RadImmune, GetTechnoType()->ImmuneToRadiation)
							   : GetTechnoType()->ImmuneToRadiation) // slot 33; +0xD37
		&& !IsInAir() // slot 21
		&& !InLimbo) { // +0x81
		CoordStruct buffer;
		CoordStruct const * const at = GetCoords(&buffer); // slot 18
		// (x + ((x >> 31) & 0xFF)) >> 8: toward zero, kept as shorts.
		CellStruct const cell{static_cast<short>(at->X / 256), static_cast<short>(at->Y / 256)};
		int level = MapClass::Instance.GetCellAt(cell)->GetRadLevel(); // 0x87F7E8, 0x5657A0; 0x487CB0
		if constexpr (Library::Points) {
			// LIBRARY Alpha4 per-weapon radiation (1.07): the kinds' share
			// left to Irradiate below.
			level = Library::Alpha4::Plain_Rad_Level(cell, level);
			// LIBRARY Delta2 RadType=, owned radiation (Phobos 0.2): the
			// tracked sites' share left to Irradiate below.
			level = Library::Delta2::Plain_Rad_Level(cell, level);
		}
		if (level > 0) {
			int damage = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(level), RulesClass::Instance->RadLevelFactor)); // fild, fmul +0x1818; 0x7C5F00
			ReceiveDamage(&damage, 0, RulesClass::Instance->RadSiteWarhead, nullptr, false, true, nullptr); // slot 91; +0x1834
			if (!IsAlive) {
				return;
			}
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha4 per-weapon radiation (1.07): each kind's damage.
		if (Library::Alpha4::Irradiate(this) && !IsAlive) {
			return;
		}
		// LIBRARY Delta2 RadType=, owned radiation (Phobos 0.2): each type
		// and owner's damage.
		if (Library::Delta2::Irradiate(this) && !IsAlive) {
			return;
		}
	}

	// A BalloonHover type comes into the playfield once its cell lies in
	// the usable area (the level checked).
	if (!IsInPlayfield && GetTechnoType()->BalloonHover // +0x3D5; +0xD6A
		&& MapClass::Instance.IsWithinUsableArea(GetCell(), true)) { // slot 111; 0x578540
		IsInPlayfield = true;
	}

	// The sight of a moving foot in the air of a house allied with the
	// player is renewed every 15 frames: the recorded sight taken back,
	// the sight laid anew, and the shroud recomputed around the position
	// from LastSightRange + 3 down to LastSightRange - 3 (from the middle
	// when the height changed). The locomotor is asked first (a missing
	// one raises: see MovingNow).
	if (MovingNow(*this) && IsInAir() && Owner->IsAlliedWith(HouseClass::CurrentPlayer) // +0x21C; 0xA83D4C; 0x4F9A50
		&& SightTimer.GetTimeLeft() == 0) { // +0x65C, inlined
		vt_entry_48C(false, false, false, nullptr);   // slot 291
		UpdateSight(false, false, false, nullptr, 0); // slot 290
		int const height = GetHeight();              // slot 114
		CoordStruct const where = Location;          // +0x9C
		int const inner = LastSightHeight == height ? LastSightRange - 3 : 0; // +0x264; +0x260
		MapClass::Instance.RevealArea3(&where, inner, LastSightRange + 3, false); // 0x567DA0
		LastSightHeight = GetHeight();
		// The timer started for 15 frames, inlined. Quirk kept: its clock
		// word takes the stack word under the coordinates' copy, their Y.
		SightTimer.StartTime = Unsorted::CurrentFrame; // +0x65C
		SightTimer.Clock = where.Y;                    // +0x660
		SightTimer.TimeLeft = 15;                      // +0x664
	}

	// Every 16th frame (signed remainder) the tag of the cell under a foot
	// in the air hears EnteredOrOverflownBy (0x3B) of this foot at its
	// cell. The cell is asked for again before the event is raised.
	if (Unsorted::CurrentFrame % 16 == 0 && IsInAir() && GetCell()->AttachedTag != nullptr) { // slot 111; +0x3C
		CellStruct buffer;
		CellStruct const cell = *GetMapCoords(&buffer); // slot 110
		GetCell()->AttachedTag->RaiseEvent(0x3B, this, cell, false, nullptr); // 0x6E53A0
	}

	// The locomotor runs (not while sinking or falling, while a rocker that
	// is not Pushy holds the foot, or in limbo), and the walk and idle
	// frames are counted.
	int const walked = WalkedFramesSoFar; // +0x538
	if (Locomotor != nullptr && !IsSinking && !IsFallingDown // +0x674; +0x3CD; +0x8D
		&& (DirectRockerLinkedUnit == nullptr || GetTechnoType()->Pushy) // +0x2A8; +0x692
		&& !InLimbo) { // +0x81
		Locomotor->Process(); // ILocomotion slot 16, the answer dropped
		if (!IsAlive) {
			return;
		}
		// The original's cast tests `this` for null first.
		UnitClass * const unit = WhatAmI() == AbstractType::Unit ? static_cast<UnitClass *>(this) : nullptr; // slot 11
		// A walk frame is due while moving (not phasing in), or with a
		// target for a HoverAttack type on a vehicle that is not deployed:
		// every WalkRate frames. Otherwise, or when that frame is not one,
		// an idle frame while standing every IdleRate frames, or a lifted
		// DeployToLand type every frame.
		bool walk;
		if (MovingNow(*this) && !IsWarpingIn()) { // slot 118
			walk = true;
		} else {
			walk = Target != nullptr && GetTechnoType()->HoverAttack && unit != nullptr // +0x2B4; +0x390
				&& !unit->IsDeployed(); // 0x746D80
		}
		bool step = walk && Every(GetTechnoType()->WalkRate) && MayStep(*this); // +0x294
		if (!step) {
			step = GetTechnoType()->IdleRate != 0 && !MovingNow(*this) // +0x298
				&& Every(GetTechnoType()->IdleRate) && MayStep(*this);
		}
		if (!step) {
			step = GetTechnoType()->DeployToLand && GetHeight() > 0 && MayStep(*this); // +0x6AD; slot 114
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma6 AirRate= (Ares 0.6): in the air every AirRate
			// frames, over WalkRate and IdleRate.
			int const rate = Library::Gamma6::Air_Rate(this);
			if (rate > 0) {
				step = Every(rate) && MayStep(*this);
			}
		}
		if (step) {
			++WalkedFramesSoFar;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 laser trails after the move (Phobos 0.5; before, a
		// frame behind from TechnoClass::Update).
		Library::Delta3::Update_Foot_Trails(this);
	}

	// The move sound: while a frame was counted (or, with none counted,
	// while the locomotor says it moves), not falling or crashing and not
	// held by a Pushy rocker, one of the type's MoveSound list starts if
	// none plays, and it is kept for 3 more frames; otherwise the delay
	// runs out (at once when falling or crashing) and the loop ends.
	// Quirk kept: the Pushy test is the reverse of the one above. With no
	// frame counted the locomotor is asked (MovingNow: a missing one
	// raises).
	bool sounding = walked != WalkedFramesSoFar || MovingNow(*this);
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): none while a Magnetron moves it.
		if (Library::Gamma1::Hush_Move_Sound(this)) {
			sounding = false;
		}
	}
	if (sounding && !IsFallingDown && !IsCrashing // +0x8D; +0x425
		&& !(DirectRockerLinkedUnit != nullptr && GetTechnoType()->Pushy)) { // +0x2A8; +0x692
		if (!IsMoveSoundPlaying) { // +0x53C
			if (GetTechnoType()->MoveSound.Count > 0) { // +0x4F4, +0x504
				MoveSoundAudioController.Stop(); // +0x544; 0x405D40
				CoordStruct const where = Location; // +0x9C
				DynamicVectorClass<int> const & sounds = GetTechnoType()->MoveSound;
				// The global generator's draw taken unsigned (div).
				unsigned const pick = static_cast<unsigned>(Randomizer::Global.Random()) % static_cast<unsigned>(sounds.Count); // 0x886B88, 0x65C780
				VocClass::PlayAt(sounds.Items[pick], where, &MoveSoundAudioController); // +0x4F8; 0x7509E0
				IsMoveSoundPlaying = true;
			}
		}
		MoveSoundDelay = 3; // +0x540
	} else if (IsMoveSoundPlaying) {
		if (MoveSoundDelay == 0 || IsFallingDown || IsCrashing) {
			MoveSoundAudioController.EndLooping(); // 0x406060
			IsMoveSoundPlaying = false;
			MoveSoundDelay = 0;
		} else {
			--MoveSoundDelay;
		}
	}

	// Falling: a bomb that starts to fall says VoiceFalling.
	if (IsFallingDown != WasFallingDown) { // +0x8D, +0x8E
		if (IsFallingDown && GetTechnoType()->VoiceFalling != -1 && IsABomb) { // +0x54C; +0x8F
			CoordStruct const where = Location;
			VocClass::PlayAt(GetTechnoType()->VoiceFalling, where, nullptr);
		}
		WasFallingDown = IsFallingDown;
	}

	// Sinking: VoiceSinking, then the type's SinkingSound (else the
	// rules') on the move sound's handle; once it stops, that loop ends
	// unless the move sound plays.
	if (IsSinking != WasSinkingAlready) { // +0x3CD, +0x3CE
		if (IsSinking) {
			if (GetTechnoType()->VoiceSinking != -1) { // +0x554
				CoordStruct const where = Location;
				VocClass::PlayAt(GetTechnoType()->VoiceSinking, where, nullptr);
			}
			if (GetTechnoType()->SinkingSound != -1) { // +0x548
				CoordStruct const where = Location;
				VocClass::PlayAt(GetTechnoType()->SinkingSound, where, &MoveSoundAudioController);
			} else if (RulesClass::Instance->SinkingSound != -1) { // +0x208
				CoordStruct const where = Location;
				VocClass::PlayAt(RulesClass::Instance->SinkingSound, where, &MoveSoundAudioController);
			}
		} else if (!IsMoveSoundPlaying) {
			MoveSoundAudioController.EndLooping();
		}
		WasSinkingAlready = IsSinking;
	}

	// Crashing: the move sound's loop ends, the player's own foot says
	// VoiceCrashing, and CrashingSound plays on the move sound's handle;
	// once it stops, that loop ends unless the move sound plays.
	if (IsCrashing != WasCrashingAlready) { // +0x425, +0x426
		if (IsCrashing) {
			MoveSoundAudioController.EndLooping();
			// LIBRARY Delta6 (Phobos 0.5's fix): one an IsLocomotor= warhead
			// let fall (ReleaseLocomotor marks it manipulated) neither says
			// VoiceCrashing nor plays CrashingSound.
			bool const dropped = Library::Points && Library::Delta6::In_Series() && IsBeingManipulated; // +0x427
			if (!dropped && GetTechnoType()->VoiceCrashing != -1 && Owner->IsControlledByCurrentPlayer()) { // +0x550; 0x50B6F0
				CoordStruct const where = Location;
				VocClass::PlayAt(GetTechnoType()->VoiceCrashing, where, nullptr);
			}
			if (!dropped && GetTechnoType()->CrashingSound != -1) { // +0x544
				CoordStruct const where = Location;
				VocClass::PlayAt(GetTechnoType()->CrashingSound, where, &MoveSoundAudioController);
			}
		} else if (!IsMoveSoundPlaying) {
			MoveSoundAudioController.EndLooping();
		}
		WasCrashingAlready = IsCrashing;
	}

	{
		CoordStruct const where = Location;
		VocClass::UpdateAt(where, &MoveSoundAudioController); // 0x750D40
	}

	// Every 64th frame (the frame's low six bits all set) a foot without a
	// destination, off bridges, on a flat cell, whose picture another
	// cell's ground covers (slot 172) and that stands on the ground
	// scatters (no place, the mission ignored).
	if ((Unsorted::CurrentFrame & 0x3F) == 0x3F && Destination == nullptr && !OnBridge // +0x5A4; +0x8C
		&& GetCell()->SlopeIndex == 0 // slot 111; +0x11C
		&& vt_entry_2B0() && GetHeight() == 0) { // slot 172; slot 114
		CoordStruct const none{0, 0, 0};
		Scatter(none, true, false); // slot 93
	}

	// A piggy-back locomotor whose ride may end gives the one underneath
	// back to the foot (its own reference dropped from the holder first).
	// The interface is held to the end of the frame.
	IPiggyback * piggy = nullptr;
	if (Locomotor != nullptr) {
		void * found = nullptr;
		long const result = Locomotor->QueryInterface(LocomotionClass::IID_IPiggyback, &found); // slot 0; 0x819088
		piggy = static_cast<int>(result) < 0 ? nullptr : static_cast<IPiggyback *>(found);
		// A failure other than E_NOINTERFACE (0x80004002) raises a COM
		// error (0x7DC720); no locomotor of the game fails so.
		if constexpr (Fixes::Enabled) {
			// FIX FootUpdatePiggyQuery: the executable raises a COM error
			// (0x7DC720, the game ends) for a failed piggyback query other
			// than E_NOINTERFACE; this goes on without the piggyback.
		} else {
			if (static_cast<int>(result) < 0 && result != static_cast<long>(0x80004002u)) {
				ComSupport::Issue_Error(result);
			}
		}
		if (piggy != nullptr && piggy->Is_Ok_To_End()) { // IPiggyback slot 5
			if (Locomotor != nullptr) {
				Locomotor->Release(); // slot 2
			}
			Locomotor = nullptr;
			piggy->End_Piggyback(&Locomotor); // IPiggyback slot 4
		}
	}

	IonRippleBump = 0; // +0x6B4
	if (!IsWarpingIn()) { // slot 118
		EnterQueued(); // 0x70D7E0, the answer dropped
	}
	// The parasite inside runs its frame (its slot 23), its own half
	// (+0x69C) called unchecked.
	if (ParasiteEatingMe != nullptr) { // +0x694
		bool run = true;
		if constexpr (Fixes::Enabled) {
			// FIX FootUpdateParasiteHalf: the executable calls through the
			// eater's ParasiteImUsing unchecked (a fault when it has none);
			// this skips it then.
			run = ParasiteEatingMe->ParasiteImUsing != nullptr;
		}
		if (run) {
			ParasiteEatingMe->ParasiteImUsing->Update(); // +0x69C
		}
	}
	if (piggy != nullptr) {
		piggy->Release(); // IPiggyback slot 2
	}
}

namespace {

// A missing locomotor (+0x674) raises E_POINTER (0x7DC720) at each ask.
bool MovingNow(FootClass const & foot)
{
	if constexpr (Fixes::Enabled) {
		// FIX FootUpdateNoLocomotor: the executable raises E_POINTER
		// (0x7DC720, the game ends) for a missing locomotor when it asks
		// whether the foot moves; this counts it as not moving.
		if (foot.Locomotor == nullptr) {
			return false;
		}
	}
	if (foot.Locomotor == nullptr) {
		ComSupport::Issue_Error(ComSupport::PointerError);
	}
	return foot.Locomotor->Is_Moving_Now(); // +0x674
}

// RadApplicationDelay and WalkRate are divided by unchecked: a rate of 0
// is a divide fault.
bool Every(int rate)
{
	if constexpr (Fixes::Enabled) {
		// FIX FootUpdateZeroRate: the executable divides the frame by a
		// RadApplicationDelay or WalkRate of 0 (an integer divide fault);
		// this makes such a rate never due.
		if (rate == 0) {
			return false;
		}
	}
	return Unsorted::CurrentFrame % rate == 0; // 0xA8ED84
}

} // namespace
