// TeamClass: the code between the functions (wave 25b, upper range). The
// out-of-line copies of the script steps TeamClass's AI (0x6E9140) writes
// in its switch: nothing calls them, and each is the same instructions as
// its case, which now calls it. Then three member tests nothing calls.
// Converted from the disassembly.
#include "team/teamclass.h"

#include "audio/vocclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "library/delta2.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "movie/movie.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "team/scriptclass.h"
#include "team/teamhelpers.h"
#include "theme/themeclass.h"
#include "types/technotypeclass.h"

// gamemd 0x6EC770 TeamClass::Step_MoveToCell(ScriptActionNode *, bool) (?)
void TeamClass::Step_MoveToCell(ScriptActionNode * action, bool firstPass)
{
	if (firstPass) {
		// x + y * 128: the remainder keeps its sign, the quotient goes
		// toward zero.
		int const argument = action->Argument; // +0x04
		// LIBRARY Delta2 (Phobos 0.2): 1000 * Y + X.
		int const scale = Library::Points ? Library::Delta2::Move_Cell_Scale() : 128;
		CellStruct const cell{static_cast<short>(argument % scale), static_cast<short>(argument / scale)};
		AssignMissionTarget(MapClass::Instance.GetCellAt(cell)); // 0x87F7E8; 0x5657A0; 0x6E9050
	}
	CoordinateMove(); // 0x6EBAD0
}

// gamemd 0x6ED770 TeamClass::Step_Guard(ScriptActionNode *, bool) (?)
void TeamClass::Step_Guard(ScriptActionNode * action, bool firstPass)
{
	if (firstPass) {
		// A timer temporary copied in. Modelling: its middle word, which
		// lands on the clock word (+0x5C), is a stack word this copy never
		// writes; the argument here, as the AI's inlined copy leaves there.
		GuardAreaTimer.StartTime = Unsorted::CurrentFrame; // +0x58; 0xA8ED84
		GuardAreaTimer.Clock = action->Argument; // +0x5C
		GuardAreaTimer.TimeLeft = action->Argument * 15; // +0x60
	}
	Regroup(); // 0x6EB870, the answer dropped
	// CDTimerClass::GetTimeLeft inlined.
	if (GuardAreaTimer.GetTimeLeft() != 0) {
		return;
	}
	StepCompleted = true; // +0x80
}

// gamemd 0x6EDE10 TeamClass::Step_JumpToLine(ScriptActionNode *, bool) (?)
void TeamClass::Step_JumpToLine(ScriptActionNode * action, bool)
{
	// One-based; the script steps on first.
	CurrentScript->SetMission(action->Argument - 2); // +0x28; 0x6915A0
	StepCompleted = true;
}

// gamemd 0x6EDA90 TeamClass::Step_SetGlobal(ScriptActionNode *, bool) (?)
void TeamClass::Step_SetGlobal(ScriptActionNode * action, bool)
{
	ScenarioClass::Instance->SetGlobalVariable(static_cast<unsigned>(action->Argument), true); // 0xA8B230; 0x689670
	StepCompleted = true;
}

// gamemd 0x6EDAC0 TeamClass::Step_ClearGlobal(ScriptActionNode *, bool) (?)
void TeamClass::Step_ClearGlobal(ScriptActionNode * action, bool)
{
	ScenarioClass::Instance->SetGlobalVariable(static_cast<unsigned>(action->Argument), false);
	StepCompleted = true;
}

// gamemd 0x6EDAF0 TeamClass::Step_SetLocal(ScriptActionNode *, bool) (?)
void TeamClass::Step_SetLocal(ScriptActionNode * action, bool)
{
	ScenarioClass::Instance->SetLocalVariable(static_cast<unsigned>(action->Argument), true); // 0x689910
	StepCompleted = true;
}

// gamemd 0x6EDB20 TeamClass::Step_ClearLocal(ScriptActionNode *, bool) (?)
void TeamClass::Step_ClearLocal(ScriptActionNode * action, bool)
{
	ScenarioClass::Instance->SetLocalVariable(static_cast<unsigned>(action->Argument), false);
	StepCompleted = true;
}

// gamemd 0x6EDDC0 TeamClass::Step_IdleAnim(ScriptActionNode *, bool) (?)
void TeamClass::Step_IdleAnim(ScriptActionNode * action, bool)
{
	for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) { // +0x54; +0x5D8
		member->PlayIdleAnim(action->Argument); // slot 328
	}
	StepCompleted = true;
}

// gamemd 0x6ECF50 TeamClass::Step_ChangeHouse(ScriptActionNode *, bool) (?)
void TeamClass::Step_ChangeHouse(ScriptActionNode * action, bool)
{
	// The next member is read first: changing house takes it off the team.
	for (FootClass * member = FirstUnit; member != nullptr;) {
		FootClass * const next = member->NextTeamMember;
		member->SetOwningHouse(HouseClass::FindByCountryIndex(action->Argument), true); // 0x502D30; slot 245
		member = next;
	}
	StepCompleted = true;
}

// gamemd 0x6EC730 TeamClass::Step_MoveToShroud(ScriptActionNode *, bool) (?)
void TeamClass::Step_MoveToShroud(ScriptActionNode *, bool firstPass)
{
	if (firstPass) {
		// From the spawn cell, the first member without one.
		AbstractClass * const from = SpawnCell != nullptr ? SpawnCell : FirstUnit; // +0x34
		AssignMissionTarget(MapClass::Instance.ShroudedCellNear(from)); // 0x580BC0; 0x6E9050
	}
	CoordinateMove(); // 0x6EBAD0
}

// gamemd 0x6EDE80 TeamClass::Step_Nothing(ScriptActionNode *, bool) (?)
void TeamClass::Step_Nothing(ScriptActionNode *, bool)
{
	StepCompleted = true;
}

// gamemd 0x6EDE90 TeamClass::Step_PlaySound(ScriptActionNode *, bool) (?)
void TeamClass::Step_PlaySound(ScriptActionNode * action, bool)
{
	VocClass::PlayGlobal(action->Argument, 0x2000, 1.0f, nullptr); // 0x750920 (__fastcall)
	StepCompleted = true;
}

// gamemd 0x6EDEC0 TeamClass::Step_PlayMovie(ScriptActionNode *, bool) (?)
void TeamClass::Step_PlayMovie(ScriptActionNode * action, bool)
{
	Game::PlayMovieByIndex(action->Argument, -1, 1, 1, 1); // 0x5BF260
	StepCompleted = true;
}

// gamemd 0x6EDEF0 TeamClass::Step_PlayMusic(ScriptActionNode *, bool) (?)
void TeamClass::Step_PlayMusic(ScriptActionNode * action, bool)
{
	ThemeClass::Instance.Queue(action->Argument); // 0xA83D10; 0x720B20
	StepCompleted = true;
}

// gamemd 0x6EDF90 TeamClass::Step_BeginProduction(ScriptActionNode *, bool) (?)
void TeamClass::Step_BeginProduction(ScriptActionNode *, bool)
{
	Owner->Production = true; // +0x2C; +0x1EE
	StepCompleted = true;
}

// gamemd 0x6EDFB0 TeamClass::Step_FireSale(ScriptActionNode *, bool) (?)
void TeamClass::Step_FireSale(ScriptActionNode *, bool)
{
	Owner->AIMode = 4; // +0x250
	StepCompleted = true;
}

// gamemd 0x6EDFD0 TeamClass::Step_SelfDestruct(ScriptActionNode *, bool) (?)
void TeamClass::Step_SelfDestruct(ScriptActionNode *, bool)
{
	// Every member on the map takes its own health in damage from
	// [CombatDamage] C4Warhead, over and over until a pass finds none (the
	// next member is read after the damage). A member the damage cannot
	// finish keeps this going, as in the executable.
	bool any = false;
	do {
		any = false;
		for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
			if (member->Health > 0 && member->IsAlive && member->IsOnMap && !member->InLimbo) { // +0x6C; +0x90; +0x74; +0x81
				int damage = member->Health;
				member->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, true, false, nullptr); // slot 91; +0xFA8
				any = true;
			}
		}
	} while (any);
	StepCompleted = true;
}

// gamemd 0x6EE100 TeamClass::Step_CenterCamera(ScriptActionNode *, bool) (?)
void TeamClass::Step_CenterCamera(ScriptActionNode * action, bool)
{
	// The spawn cell, raised by a bridge's height over a bridge, at speed
	// `argument`. The executable reads the spawn cell unchecked; without
	// one the camera stays here (as the AI's copy).
	if (SpawnCell != nullptr) {
		CoordStruct coords;
		SpawnCell->GetCoords(&coords); // slot 18
		coords.Z = MapClass::Instance.GetZPos(coords); // 0x578080
		Point2D const where{coords.X, coords.Y};
		if ((MapClass::Instance.GetTargetCell(where)->Flags & 0x100) != 0 // 0x565730; +0x140
			|| (MapClass::Instance.GetTargetCell(where)->Flags & 0x400) != 0) {
			coords.Z += InitialValues::g_b0e99c; // 0xB0E99C, four levels (the static initializer 0x6E89F0)
		}
		TacticalClass::Instance->FocusOn(&coords, action->Argument); // 0x887324; 0x6D2420
	}
	StepCompleted = true;
}

// gamemd 0x6EE050 TeamClass::Step_DeleteMembers(ScriptActionNode *, bool) (?)
void TeamClass::Step_DeleteMembers(ScriptActionNode *, bool)
{
	for (FootClass * member = FirstUnit; member != nullptr;) {
		FootClass * const next = member->NextTeamMember;
		member->Limbo(); // slot 53
		member->UnInit(); // slot 62
		member = next;
	}
	StepCompleted = true;
}

// gamemd 0x6EF450 TeamClass::Step_GreatSuccess(ScriptActionNode *, bool) (?)
void TeamClass::Step_GreatSuccess(ScriptActionNode *, bool)
{
	StepCompleted = true;
	AchievedGreatSuccess = true; // +0x84
}

// gamemd 0x6EF5C0 TeamClass::Step_FlashMembers(ScriptActionNode *, bool) (?)
void TeamClass::Step_FlashMembers(ScriptActionNode * action, bool firstPass)
{
	if (!firstPass) {
		return;
	}
	for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
		member->Flashing.DurationRemaining = action->Argument; // +0xF0
	}
	StepCompleted = true;
}

// gamemd 0x6EF6D0 TeamClass::Step_TalkBubble(ScriptActionNode *, bool) (?)
void TeamClass::Step_TalkBubble(ScriptActionNode * action, bool firstPass)
{
	if (!firstPass) {
		return;
	}
	TechnoClass::SetTalkBubble(FirstUnit, action->Argument); // 0x70F120 (__fastcall)
	StepCompleted = true;
}

namespace {

// The five copies differ only in the slot asked: whether the member heads
// for such a building; those that do leave the team.
template<class Test>
void Release_Members(TeamClass * team, Test test)
{
	for (FootClass * member = team->FirstUnit; member != nullptr;) {
		FootClass * const next = member->NextTeamMember;
		if (test(member)) {
			team->LiberateMember(member, -1, true); // 0x6EA870
		}
		member = next;
	}
	team->StepCompleted = true;
}

} // namespace

// gamemd 0x6ECB50 TeamClass::Step_EnterGrinder(ScriptActionNode *, bool) (?)
void TeamClass::Step_EnterGrinder(ScriptActionNode *, bool)
{
	Release_Members(this, [](FootClass * member) { return member->EnterGrinder(); }); // slot 207
}

// gamemd 0x6ECBA0 TeamClass::Step_EnterTankBunker(ScriptActionNode *, bool) (?)
void TeamClass::Step_EnterTankBunker(ScriptActionNode *, bool)
{
	Release_Members(this, [](FootClass * member) { return member->EnterTankBunker(); }); // slot 209
}

// gamemd 0x6ECBF0 TeamClass::Step_EnterBioReactor(ScriptActionNode *, bool) (?)
void TeamClass::Step_EnterBioReactor(ScriptActionNode *, bool)
{
	Release_Members(this, [](FootClass * member) { return member->EnterBioReactor(); }); // slot 208
}

// gamemd 0x6ECC40 TeamClass::Step_EnterBattleBunker(ScriptActionNode *, bool) (?)
void TeamClass::Step_EnterBattleBunker(ScriptActionNode *, bool)
{
	Release_Members(this, [](FootClass * member) { return member->EnterBattleBunker(); }); // slot 210
}

// gamemd 0x6ECC90 TeamClass::Step_GarrisonStructure(ScriptActionNode *, bool) (?)
void TeamClass::Step_GarrisonStructure(ScriptActionNode *, bool)
{
	Release_Members(this, [](FootClass * member) { return member->GarrisonStructure(); }); // slot 211
}

// gamemd 0x6EC130 TeamClass::GatherStraggler(FootClass *) (?)
bool TeamClass::GatherStraggler(FootClass * member)
{
	return TeamHelpers::Is_Straggler(member) && TeamHelpers::Gather_Straggler(this, member); // 0x5F6360
}

// gamemd 0x6EC220 TeamClass::Contains(FootClass const *) const (?)
bool TeamClass::Contains(FootClass const * member) const
{
	for (FootClass const * each = FirstUnit; each != nullptr; each = each->NextTeamMember) {
		if (each == member) {
			return true;
		}
	}
	return false;
}

// gamemd 0x6F03F0 TeamClass::HasMemberOutOfAmmo() const (?)
bool TeamClass::HasMemberOutOfAmmo() const
{
	for (FootClass const * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
		if (member->GetTechnoType()->Ammo > 0 && member->Ammo <= 0) { // slot 33; +0x684; +0x2FC
			return true;
		}
	}
	return false;
}
