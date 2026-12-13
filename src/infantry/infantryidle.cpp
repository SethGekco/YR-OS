// InfantryClass::EnterIdleMode and Mission_Unload (wave 16b, lower
// range), read in the disassembly of 0x51CBA0 and 0x51F6E0; UpdateIdleAction
// (wave 20a), read in the disassembly of 0x51CDB0.
#include "infantry/infantryclass.h"

#include "audio/vocclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/alpha2.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "types/weapontypeclass.h"

#include <cstdint>
#include <cstring>

namespace {

// The veteran ability index of GUARD_AREA (types/technotypeclass.h lists
// them in order).
constexpr int GUARD_AREA = 16;

} // namespace

// gamemd 0x51CBA0 InfantryClass::EnterIdleMode(bool, bool)
bool InfantryClass::EnterIdleMode(bool initial, bool followPath)
{
	bool const result = FootClass::EnterIdleMode(initial, followPath); // 0x4D82B0
	if (HaveMegaMission()) { // slot 299
		return result;
	}
	if (GetCurrentMission() == Mission::Wait) { // slot 97
		return result;
	}

	// The current mission is asked again for each comparison (slot 97).
	Mission mission;
	if (Target != nullptr) { // +0x2B4
		mission = Mission::Attack;
		if (GetCurrentMission() == Mission::Sabotage) {
			mission = Mission::Sabotage;
		}
		if (GetCurrentMission() == Mission::Capture) {
			mission = Mission::Capture;
		}
	} else {
		NextNavigation(); // 0x4DA030
		if (Destination != nullptr) { // +0x5A4
			mission = Mission::Move;
			if (GetCurrentMission() == Mission::Capture) {
				mission = Mission::Capture;
			}
			if (GetCurrentMission() == Mission::Sabotage) {
				mission = Mission::Sabotage;
			}
		} else {
			if (GetCurrentMission() == Mission::Guard || GetCurrentMission() == Mission::Area_Guard) {
				return false;
			}
			if (GetCurrentMission() != Mission::None) {
				if (GetMissionControl()->Zombie || GetMissionControl()->Paralyzed) { // 0x5B3A00; +0x05, +0x07
					return false;
				}
			}
			if (!Owner->IsControlledByHuman() && Team == nullptr) { // +0x21C; 0x50B730; +0x5D4
				if (Owner->IQLevel2 < RulesClass::Instance->IQGuardArea && CurrentMission != Mission::Area_Guard) { // +0x24C; +0x1440; +0xAC
					mission = Mission::Guard;
				} else if (SlaveOwner != nullptr) { // +0x2DC
					mission = Mission::Guard;
				} else if (!IsArmed() && !Type->Engineer && !Type->VehicleThief) { // slot 171; +0x6C0, +0xEC3, +0xEC6
					mission = Mission::Guard;
				} else {
					mission = Mission::Area_Guard;
				}
			} else if (CurrentMission == Mission::Area_Guard) {
				mission = Mission::Area_Guard;
			} else if ((HasAbility(GUARD_AREA) || Type->DefaultToGuardArea) && Team == nullptr) { // 0x70D0D0; +0xD39
				mission = Mission::Area_Guard;
			} else {
				mission = Mission::Guard;
			}
		}
	}

	// (The original also skips a mission of None, which no path above
	// picks.)
	if (CurrentMission != Mission::Patrol && CurrentMission != Mission::Area_Guard && mission != Mission::None) { // +0xAC
		QueueMission(mission, false); // slot 122
	}
	return result;
}

// gamemd 0x51F6E0 InfantryClass::Mission_Unload()
int InfantryClass::Mission_Unload()
{
	if (!Type->Deployer) { // +0x6C0, +0xEC8
		return FootClass::Mission_Unload(); // 0x4DA2B0
	}
	int delay = -1;
	Sequence const playing = SequenceAnim; // +0x6C4
	if (playing == Sequence::Deploy || playing == Sequence::Deployed || playing == Sequence::DeployedFire
		|| playing == Sequence::DeployedIdle) {
		if (Type->UndeployDelay <= -1) { // +0x6C4 of the type
			PlayAnim(Sequence::Undeploy, true, false); // slot 342
		}
	} else {
		PlayAnim(Sequence::Deploy, true, false);
		WeaponStruct * const weapon = GetDeployWeapon(); // slot 252
		if (IsWeaponSlotFilled(weapon) && weapon->WeaponType->AreaFire) { // 0x70E240; +0x150
			bool desolator = IsTypeNamed("DESO"); // 0x5F3E50; the string at 0x82557C
			if constexpr (Library::Points) {
				// LIBRARY Alpha2 IsDesolator (1.05).
				desolator = desolator || Library::Alpha2::Is_Desolator(Type);
				// LIBRARY Gamma1 IsDesolator= (Ares 0.1): either way.
				desolator = Library::Gamma1::Is_Desolator(Type, desolator);
			}
			if (desolator) {
				delay = Type->Sequence->Sequences[static_cast<int>(Sequence::Deploy)].CountFrames + 1; // +0xE3C, +0x3D0
			} else {
				CellStruct cell;
				SetTarget(MapClass::Instance.GetCellAt(*GetMapCoords(&cell))); // slot 110; 0x5657A0; slot 242
			}
		}
		if (Type->UndeployDelay > -1) {
			delay = Type->UndeployDelay;
		}
	}
	ForceMission(Mission::Guard); // slot 124
	SetDestination(nullptr, true); // slot 288
	if (delay > -1) {
		return delay;
	}
	return FootClass::Mission_Unload(); // 0x4DA2B0
}

// gamemd 0x5216C0 InfantryClass::GetImage() const
// (A jump thunk to FootClass's body, 0x4DED70.)
SHPStruct * InfantryClass::GetImage() const
{
	return FootClass::GetImage();
}

namespace {

// The 16 bits above the lowest 16 of a double's representation: the
// padding word of a facing the executable builds over the stack slot that
// held the double.
unsigned short Second_Word(double value)
{
	std::uint64_t bits = 0;
	std::memcpy(&bits, &value, sizeof bits);
	return static_cast<unsigned short>(bits >> 16);
}

// A random eighth of a turn, through the 8-direction rounding
// (((raw >> 7) + 1) >> 1, the low byte) and back to 16 bits: the value
// drawn, as a multiple of 0x2000.
unsigned short Random_Eighth(Randomizer & random)
{
	unsigned const raw = static_cast<unsigned short>(random.RandomRanged(0, 7) << 13); // 0x65C7E0
	return static_cast<unsigned short>(((((raw >> 7) + 1) >> 1) & 0xFF) << 8);
}

} // namespace

// gamemd 0x51CDB0 InfantryClass::UpdateIdleAction()
bool InfantryClass::UpdateIdleAction()
{
	if (!IsItTimeForIdleActionYet()) { // slot 285
		return false;
	}
	Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230 +0x218

	// The next idle action: between IdleActionFrequency times 450 and
	// times 1800 frames, the draw over 0 .. 0x7FFFFFFE scaled to 0 .. 1,
	// every step chopped, the sum truncated.
	double const frequency = RulesClass::Instance->IdleActionFrequency; // 0x8871E0 +0x1710
	double const longest = FPU::Chop_Multiply(frequency, 1800.0); // 0x7E44B8
	double const shortest = FPU::Chop_Multiply(frequency, 450.0); // 0x7E5D78
	int const draw = random.RandomRanged(0, 0x7FFFFFFE);
	double const share = FPU::Chop_Multiply(static_cast<double>(draw), 0x1.00000004p-31); // 0x7E3570, 1 / 0x7FFFFFFE
	double const span = FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Subtract(longest, shortest), share), shortest);
	// The original also stores a stale stack word into the timer's Clock;
	// the Clock is left alone here.
	IdleActionTimer.Start(FPU::Ftol(span)); // +0x168; 0xA8ED84

	CoordStruct const nowhere{InitialValues::g_a8f200, InitialValues::g_a8f204, InitialValues::g_a8f208};

	// A fraidycat of a house no human controls, still in a panic (more
	// than 50 frames of it left), runs off.
	if (Type->Fraidycat && !Owner->IsControlledByHuman() && PanicDurationLeft > 50) { // +0x6C0 +0xEBF; +0x21C, 0x50B730; +0x6D4
		Scatter(nowhere, true, false); // slot 93
		return true;
	}

	// One of eleven idle actions; a cow wanders off half the time.
	int pick = random.RandomRanged(0, 10);
	bool cow = IsTypeNamed("COW"); // 0x5F3E50; 0x82554C
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 IsCow (1.05).
		cow = cow || Library::Alpha2::Is_Cow(Type);
		// LIBRARY Gamma1 IsCow= (Ares 0.1): either way.
		cow = Library::Gamma1::Is_Cow(Type, cow);
	}
	if (cow && random.RandomRanged(0, 10) < 5) {
		pick = 8;
	}
	switch (pick) { // the table at 0x51D0A8 over pick - 1
	case 1:
	case 2:
	case 7:
		// Idle2, and now and then (one draw in three of the global
		// generator) the first VoiceComment of an unselected soldier of
		// the player's.
		PlayAnim(Sequence::Idle2, false, false); // slot 342
		if (!IsSelected && Owner->IsControlledByCurrentPlayer() && Type->VoiceComment.Count > 0 // +0x83; 0x50B6F0; +0xE98
			&& Randomizer::Global.RandomRanged(0, 2) == 0) { // 0x886B88
			VocClass::PlayAt(Type->VoiceComment.Items[0], Location, nullptr); // +0xE8C; +0x9C; 0x7509E0
		}
		return true;
	case 3:
	case 4:
	case 5:
		PlayAnim(Sequence::Idle1, false, false); // slot 342
		return true;
	case 6: {
		// A new facing. Its padding word is a stack word the original
		// never sets; zero here.
		DirStruct const facing{Random_Eighth(random), 0};
		PrimaryFacing.SetCurrent(facing); // +0x388; 0x4C9300
		return true;
	}
	case 8: {
		// A new facing (its padding word the second word of the longest
		// span, whose stack slot the facing is built over), then a cow, or
		// a fraidycat of a house no human controls, runs off.
		DirStruct const facing{Random_Eighth(random), Second_Word(longest)};
		PrimaryFacing.SetCurrent(facing);
		if (cow || (!Owner->IsControlledByHuman() && Type->Fraidycat)) {
			Scatter(nowhere, true, false);
		}
		return true;
	}
	case 9:
	case 10: {
		// A new facing, its padding word the second word of the shortest
		// span.
		DirStruct const facing{Random_Eighth(random), Second_Word(shortest)};
		PrimaryFacing.SetCurrent(facing);
		return true;
	}
	default: // 0: nothing
		return true;
	}
}
