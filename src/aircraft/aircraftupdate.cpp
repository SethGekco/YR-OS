// AircraftClass::Update (wave 20b, lower range): one logic frame of an
// aircraft, read in the pseudocode and the disassembly of 0x414BB0 (the
// mission table at 0x4151B8 / 0x4151C0).
#include "aircraft/aircraftclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/alpha6.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "temporal/temporalclass.h"

namespace {

// The animation the frame leaves at `at`: no delay, one loop, flags
// 0x600, no height adjustment, forward (operator new(0x1C8), 0x421EA0).
void Leave(AnimTypeClass * type, CoordStruct const & at, int loopDelay)
{
	new AnimClass(type, at, loopDelay, 1, 0x600, 0, false);
}

} // namespace

// gamemd 0x414BB0 AircraftClass::Update()
void AircraftClass::Update()
{
	// The lock holds only during an attack, a paradrop overflight and the
	// spy plane missions (the jump table at 0x4151C0); any other mission
	// drops it.
	switch (CurrentMission) { // +0xAC
	case Mission::Attack:
	case Mission::ParadropOverfly:
	case Mission::SpyplaneApproach:
	case Mission::SpyplaneOverfly:
		break;
	default:
		IsLocked = false; // +0x6D2
		break;
	}

	// The temporal weapon warping this aircraft runs its frame (slot 23).
	if (TemporalTargetingMe != nullptr) { // +0x278
		TemporalTargetingMe->Update();
	}

	// Being warped out or phasing in: every 24th frame (signed remainder)
	// a ChronoSparkle1 where the aircraft is.
	// LIBRARY Delta4 ChronoSparkleDisplayDelay= (Phobos 0.4).
	if ((IsBeingWarpedOut() || IsWarpingIn()) // slots 117, 118; 0xA8ED84
		&& Unsorted::CurrentFrame % (Library::Points ? Library::Delta4::Sparkle_Delay() : 24) == 0
		&& RulesClass::Instance->ChronoSparkle1 != nullptr) { // 0x8871E0, +0x344
		CoordStruct const where = Location; // +0x9C
		Leave(RulesClass::Instance->ChronoSparkle1, where, 0);
	}

	// Phasing in, or warped out while immobilized, the locomotor runs
	// (ILocomotion slot 16, the answer dropped); a death there ends the
	// frame. A missing locomotor (+0x674) raises E_POINTER (0x7DC720).
	if (IsWarpingIn() || (IsBeingWarpedOut() && IsImmobilized)) { // +0x27C
		bool process = true;
		if constexpr (Fixes::Enabled) {
			// FIX AircraftUpdateNoLocomotor: the executable raises E_POINTER
			// (0x7DC720, the game ends) for a missing locomotor; this
			// processes nothing then.
			process = Locomotor != nullptr;
		}
		if (process) {
			if (Locomotor == nullptr) {
				ComSupport::Issue_Error(ComSupport::PointerError);
			}
			Locomotor->Process();
		}
		if (!IsAlive) { // +0x90
			return;
		}
	}

	// Phasing in under a temporal weapon, or being warped out: the target
	// and the destination go, and nothing more happens this frame.
	if ((IsWarpingIn() && TemporalTargetingMe != nullptr) || IsBeingWarpedOut()) {
		if (Target != nullptr) { // +0x2B4
			SetTarget(nullptr); // slot 242
		}
		if (Destination != nullptr) { // +0x5A4
			SetDestination(nullptr, true); // slot 288
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): the hover dropped.
			Library::Delta4::Hover_Off(this);
		}
		return;
	}

	// A target in the air is dropped (slot 21), and so is a techno target
	// cloaked (CloakState 2) from the owner, which cannot overpower it and
	// whose sensors do not see its cell (slot 203).
	if (Target != nullptr) {
		if (Target->IsInAir()) {
			if constexpr (Library::Points) {
				// LIBRARY Alpha6 AACombat (1.08 SE): an air-to-air fighter
				// keeps it. Gamma1 (Ares 0.1): any aircraft with an AA
				// weapon.
				if (!Library::Alpha6::Air_To_Air(this) && !Library::Gamma1::Air_To_Air(this)) {
					SetTarget(nullptr);
				}
			} else {
				SetTarget(nullptr);
			}
		} else if ((Target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) { // +0x14
			TechnoClass * const techno = static_cast<TechnoClass *>(Target);
			if (!Owner->CanOverpower(techno) && techno->CloakState == 2 // +0x21C; 0x4F9AF0; +0x220
				&& !techno->IsSensorVisibleToHouse(Owner)) {
				SetTarget(nullptr);
			}
		}
	}

	FootClass::Update(); // 0x4DA530
	if (!IsAlive) {
		return;
	}

	// Going down (IsSinking, here the crash of an aircraft): 5 leptons a
	// frame (slot 109); 400 leptons under the ground it is destroyed
	// (slot 56, no destroyer) and removed (slot 62). Every 4th frame a
	// spark (the rules' Wake) appears up to 170 leptons beside it at
	// ground level: the first draw of the scenario's generator moves Y,
	// the second X.
	if (IsSinking) { // +0x3CD
		CoordStruct const down{Location.X, Location.Y, Location.Z - 5};
		SetLocation(down);
		if (GetHeight() < -400) { // slot 114
			RegisterDestruction(nullptr);
			UnInit();
			return;
		}
		if ((Unsorted::CurrentFrame & 3) == 0) {
			Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230, +0x218
			int const dy = random.RandomRanged(-170, 170); // 0x65C7E0
			int const dx = random.RandomRanged(-170, 170);
			int const height = GetHeight();
			CoordStruct const at{Location.X + dx, Location.Y + dy, Location.Z - height};
			// LIBRARY Delta4 Wake.Sinking= (Phobos 0.4).
			Leave(Library::Points
					? Library::Delta4::Wake_Of(this, RulesClass::Instance->Wake, Library::Delta4::WakeSinking)
					: RulesClass::Instance->Wake,
				at, 0); // +0x94
		}
	}

	// The type's Trailer every SpawnDelay frames (signed remainder),
	// starting a frame late. A SpawnDelay of 0 is a divide fault (idiv).
	CoordStruct const where = Location;
	bool trail = Type->Trailer != nullptr; // +0x6C4; +0xE00
	if constexpr (Fixes::Enabled) {
		// FIX AircraftTrailerNoDelay: the executable divides by a
		// SpawnDelay of 0 (an integer divide fault); this leaves no
		// trailer then.
		trail = trail && Type->SpawnDelay != 0;
	}
	if (trail && Unsorted::CurrentFrame % Type->SpawnDelay == 0) { // +0xE04
		if constexpr (Library::Points) {
			// LIBRARY Delta3 (Phobos 0.3): the trailer takes the aircraft's
			// owner.
			AnimClass * const trailer = new AnimClass(Type->Trailer, where, 1, 1, 0x600, 0, false);
			Library::Delta3::Own_Anim(trailer, Owner);
			// LIBRARY Delta4 RestrictVisibilityIfCloaked= (Phobos 0.4): it
			// follows the aircraft's cloak.
			Library::Delta4::Trailer_Made(trailer, this);
		} else {
			Leave(Type->Trailer, where, 1);
		}
	}

	// An aircraft that is neither FlyBy nor FlyBack and is out of the
	// usable area (the level checked), or anyone off the map's diamond,
	// is removed (slot 62) when it is on its way off the map (slot 311).
	if (!Type->FlyBy && !Type->FlyBack) { // +0xE0B, +0xE0C
		CellStruct buffer;
		if (!MapClass::Instance.IsWithinUsableArea(*GetMapCoords(&buffer), true) && IsLeavingMap()) { // slot 110; 0x578460
			UnInit();
			return;
		}
	}
	{
		CellStruct buffer;
		if (!MapClass::Instance.CoordinatesLegal(*GetMapCoords(&buffer)) && IsLeavingMap()) { // 0x568300
			UnInit();
			return;
		}
	}

	// A destination or a target that is the invalid cell (0xABDC50) is
	// let go: no destination, no target, and idle (not initial).
	if (Destination == &MapClass::InvalidCell) {
		SetDestination(nullptr, true);
		SetTarget(nullptr);
		EnterIdleMode(false, true); // slot 289
	}
	if (Target == &MapClass::InvalidCell) {
		SetDestination(nullptr, true);
		SetTarget(nullptr);
		EnterIdleMode(false, true);
	}

	if (ReadyToNextMission()) { // slot 128
		NextMission(); // slot 123
	}

	// A round fired is spent once the attack is over.
	if (ShouldLoseAmmo && CurrentMission != Mission::Attack) { // +0x6C8
		ShouldLoseAmmo = false;
		--Ammo; // +0x2FC
	}

	// Below ConditionRed (fcomp: also when the percentage is unordered)
	// and in the air, SGRYSMK1 smoke trails: a 10 in 100 chance (the
	// scenario's generator), 80 in 100 with no health left. The
	// AnimTypeClass array is indexed with FindIndex's answer unchecked:
	// without an SGRYSMK1 type the word before the array (-1) is taken as
	// the type.
	if (!(GetHealthPercentage() >= RulesClass::Instance->ConditionRed) && GetHeight() > 0) { // 0x5F5C60; +0x1708
		int chance = Health != 0 ? 10 : 80; // +0x6C
		if constexpr (Library::Points) {
			// LIBRARY Gamma6 Smoke.ChanceRed= / .ChanceDead= (Ares 0.7).
			chance = Library::Gamma6::Smoke_Chance(this, chance);
		}
		if (ScenarioClass::Instance->Random.RandomRanged(0, 99) < chance) {
			CoordStruct const at = Location;
			AnimTypeClass * smoke = nullptr;
			bool chosen = false;
			if constexpr (Library::Points) {
				// LIBRARY Gamma6 Smoke.Anim= (Ares 0.7): the type's, found
				// once.
				chosen = Library::Gamma6::Smoke_Anim(this, &smoke);
			}
			if (chosen) {
			} else {
				int const index = AnimTypeClass::FindIndex("SGRYSMK1"); // 0x817BD0; 0x427CB0
				if constexpr (Fixes::Enabled) {
					// FIX AircraftSmokeNoType: the executable reads the word
					// before AnimTypeClass's array as the type when there is
					// no SGRYSMK1 (garbage C++ cannot reproduce); this makes
					// the animation without a type (it removes itself at
					// once).
					smoke = index >= 0 ? AnimTypeClass::ArrayItems[index] : nullptr;
				} else {
					smoke = AnimTypeClass::ArrayItems[index]; // 0x8B4154, unchecked
				}
			}
			Leave(smoke, at, 0);
		}
	}

	// A Carryall's cargo hangs under it: both of the cargo's facings take
	// the aircraft's SecondaryFacing, and it moves to the aircraft's
	// position (slot 109).
	if (Passengers.FirstPassenger != nullptr && Type->Carryall) { // +0x118; +0xDFC
		Passengers.GetFirstPassenger()->PrimaryFacing = SecondaryFacing; // 0x473450; +0x388 <- +0x3A0
		Passengers.GetFirstPassenger()->SecondaryFacing = SecondaryFacing; // +0x3A0 <- +0x3A0
		CoordStruct const at = Location;
		Passengers.GetFirstPassenger()->SetLocation(at);
	}
}
