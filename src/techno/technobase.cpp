#include "techno/technoclass.h"

#include "foot/footclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "pending/seams_upper.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

namespace {

// The cell of a position as the inlined code takes it: each coordinate
// over 256, toward zero.
CellStruct CellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

// Member of no team, or of a base-defense team.
bool FreeForBase(FootClass const * foot)
{
	TeamClass const * const team = foot->Team; // +0x5D4
	bool const baseDefense = team != nullptr && team->Type->IsBaseDefense; // +0x24, +0xF6
	return team == nullptr || baseDefense;
}

// The six best answers BaseIsAttacked keeps (two arrays of six on the
// stack, filled in order; a full list replaces the entries holding the
// lowest value seen when the list last changed).
struct Answers
{
	FootClass * Feet[6] = {};
	int Values[6] = {};
	int Count = 0;
	int Lowest = 0;

	void Offer(FootClass * foot, int value)
	{
		if (Count < 6) {
			Feet[Count] = foot;
			Values[Count] = value;
			++Count;
			return;
		}
		if (value <= Lowest) {
			return;
		}
		// Quirk kept: every entry equal to the old lowest value is
		// replaced (none, the first time the list is full, as the lowest
		// stays 0 while it fills), and the new lowest is taken over the
		// other entries and the new value only.
		int lowest = value;
		for (int i = 0; i < Count; ++i) {
			if (Values[i] == Lowest) {
				Values[i] = value;
				Feet[i] = foot;
			} else if (Values[i] < lowest) {
				lowest = Values[i];
			}
		}
		Lowest = lowest;
	}
};

} // namespace

// gamemd 0x708080 TechnoClass::BaseIsAttacked(TechnoClass *)
void TechnoClass::BaseIsAttacked(TechnoClass * enemy)
{
	// The original asks the enemy's threat (slot 176) before it tests the
	// enemy for null, a fault for null; a null enemy returns here first.
	if (enemy == nullptr) {
		return;
	}
	int threat = enemy->GetThreatValue() * RulesClass::Instance->ComputerBaseDefenseResponse; // +0xB18
	int answered = 0;
	if (Owner->IsAlliedWith(static_cast<ObjectClass const *>(enemy))) { // +0x21C, 0x4F9A90
		return;
	}
	if (Owner->IsControlledByHuman()) { // 0x50B730
		return;
	}
	if (enemy->InLimbo) { // +0x81
		return;
	}
	if (SessionClass::Instance.GameMode == 0 && IsArmed()) { // 0xA8B238 (Campaign); slot 171
		return;
	}
	AbstractType const kind = enemy->WhatAmI();
	if (kind != AbstractType::Infantry && enemy->WhatAmI() != AbstractType::Unit) {
		return;
	}
	if (GetTechnoType()->Insignificant) { // slot 33, +0x232
		return;
	}
	bool const enemyFoot = (enemy->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0; // +0x14
	if (enemyFoot && static_cast<FootClass *>(enemy)->unknown_timer_650.GetTimeLeft() != 0) { // +0x650
		return;
	}
	TeamClass::SuspendTeams(RulesClass::Instance->SuspendPriority, Owner); // +0x14E0, 0x6EC250

	Answers answers;
	CoordStruct where;
	CoordStruct there;
	for (int i = 0; i < InfantryClass::Array.Count; ++i) { // 0xA83DE8
		if (threat <= 0) {
			break;
		}
		InfantryClass * const foot = InfantryClass::Array.Items[i];
		if (foot == nullptr || !foot->IsAlive) { // +0x90
			continue;
		}
		if (foot->GetOwningHouseIndex() != GetOwningHouseIndex()) { // slot 14
			continue;
		}
		if (!FreeForBase(foot) || !foot->RecruitableA || !foot->IsArmed() || !foot->RecruitableB) { // +0x421, +0x422
			continue;
		}
		if (!foot->GetMissionControl()->Recruitable && SessionClass::Instance.GameMode == 0) { // 0x5B3A00, +0x06
			continue;
		}
		if (foot->GetFireErrorWithoutRange(enemy, 0) == 5) { // slot 239: ILLEGAL
			continue;
		}
		CellStruct const here = CellOf(*GetDestination(&where, nullptr)); // slot 19
		CellStruct const at = CellOf(*foot->GetDestination(&there, nullptr));
		bool const onBridge = foot->IsOnBridge(nullptr); // slot 47
		if (!MapClass::Instance.AreCellsInSameZone(&at, &here, foot->Type->MovementZone, onBridge, false, false)) { // +0x6C0, +0x5B4; 0x56D100
			continue;
		}
		int value = Seam::FootClass_sub_4D97A0(foot, enemy);
		if (value == 0) {
			continue;
		}
		if (ArchiveTarget == this) { // +0x218
			value *= 100;
		}
		if (value < 0) {
			threat += value;
			continue;
		}
		answers.Offer(foot, value);
	}
	for (int i = 0; i < UnitClass::Array.Count; ++i) { // 0x8B4108
		if (threat <= 0) {
			break;
		}
		UnitClass * const foot = UnitClass::Array.Items[i];
		if (foot == nullptr || !foot->IsAlive) {
			continue;
		}
		if (foot->GetOwningHouseIndex() != GetOwningHouseIndex()) {
			continue;
		}
		if (!FreeForBase(foot) || !foot->RecruitableA || !foot->IsArmed() || !foot->RecruitableB) {
			continue;
		}
		if (!foot->GetMissionControl()->Recruitable && SessionClass::Instance.GameMode == 0) {
			continue;
		}
		if (foot->GetFireErrorWithoutRange(enemy, 0) == 5) {
			continue;
		}
		if (foot->Type->ResourceGatherer || foot->BunkerLinkedItem != nullptr) { // +0x6C4, +0x5EC; +0x2E4
			continue;
		}
		CellStruct const here = CellOf(*GetDestination(&where, nullptr));
		CellStruct const at = CellOf(*foot->GetDestination(&there, nullptr));
		bool const onBridge = foot->IsOnBridge(nullptr);
		if (!MapClass::Instance.AreCellsInSameZone(&at, &here, foot->Type->MovementZone, onBridge, false, false)) {
			continue;
		}
		int value = Seam::FootClass_sub_4D97A0(foot, enemy);
		if (value == 0) {
			continue;
		}
		// This object's own SlaveOwner (not the vehicle's) bars every
		// vehicle, asked after the value.
		if (SlaveOwner != nullptr) { // +0x2DC
			continue;
		}
		if (value > 0 && ArchiveTarget == this) {
			value *= 10;
		}
		if (value < 0) {
			threat += value;
			continue;
		}
		answers.Offer(foot, value);
	}

	if (threat > 0) {
		// The best first (an exchange sort; equal values keep their order).
		for (int i = 0; i < answers.Count - 1; ++i) {
			for (int j = i + 1; j < answers.Count; ++j) {
				if (answers.Values[i] < answers.Values[j]) {
					int const value = answers.Values[i];
					answers.Values[i] = answers.Values[j];
					answers.Values[j] = value;
					FootClass * const foot = answers.Feet[i];
					answers.Feet[i] = answers.Feet[j];
					answers.Feet[j] = foot;
				}
			}
		}
		for (int i = 0; i < answers.Count; ++i) {
			FootClass * const foot = answers.Feet[i];
			bool const baseDefense = foot->Team != nullptr && foot->Team->Type->IsBaseDefense;
			int const roll = ScenarioClass::Instance->Random.RandomRanged(0, 99); // +0x218
			foot->QueueMission(roll < 66 && !baseDefense ? Mission::Rescue : Mission::Area_Guard, false); // slot 122
			foot->ArchiveTarget = this;
			foot->SetTarget(enemy); // slot 242
			answered += foot->GetThreatValue();
			if (answered > threat) {
				break;
			}
		}
	}
	if (answered <= threat) {
		return;
	}
	if (enemyFoot) {
		// The executable copies a whole timer from the stack, its clock
		// word from a slot the GetDestination results last used; the
		// clock carries no data (runtime/timer.h) and is left as it is.
		CDTimerClass & timer = static_cast<FootClass *>(enemy)->unknown_timer_650;
		timer.StartTime = Unsorted::CurrentFrame; // 0xA8ED84
		timer.TimeLeft = FPU::Ftol(RulesClass::Instance->BaseDefenseDelay * 900.0); // +0x14D8; 0x7E27F8
	}
}
