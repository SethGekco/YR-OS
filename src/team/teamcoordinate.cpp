#include "team/teamclass.h"

#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "team/scriptclass.h"
#include "team/teamhelpers.h"
#include "team/teamtypeclass.h"
#include "tube/tubeclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"

namespace
{

// A candidate of CalcCenter's search on action 10: an allied vehicle or
// soldier, alive and on the map, that is not in `team`.
bool Is_Center_Candidate(FootClass const * foot, TeamClass const * team)
{
	return TeamClass::IsUsable(foot) && foot->Owner->IsAlliedWith(team->Owner) // +0x21C; 0x4F9A50
		&& foot->Team != team;
}

} // namespace

using namespace TeamHelpers;

// gamemd 0x6EAEE0 TeamClass::CalcCenter(AbstractClass **, FootClass **) const (?)
void TeamClass::CalcCenter(AbstractClass ** center, FootClass ** closest) const
{
	*closest = nullptr;
	*center = nullptr;
	FootClass * const first = FirstUnit;
	if (first == nullptr) {
		return;
	}
	ScriptActionNode action;
	CurrentScript->GetCurrentAction(&action); // 0x691500; the script is not checked
	if (action.Action == 10) {
		int best = -1;
		FootClass * nearest = nullptr;
		DynamicVectorClass<UnitClass *> & units = UnitClass::Array; // 0x8B4108
		for (int i = 0; i < units.Count; ++i) {
			UnitClass * const unit = units.Items[i];
			if (!Is_Center_Candidate(unit, this)) {
				continue;
			}
			CoordStruct there;
			unit->GetCoords(&there); // slot 18
			CoordStruct here;
			first->GetCoords(&here);
			Vector3D<int> const difference(here.X - there.X, here.Y - there.Y, here.Z - there.Z); // 0x41C230
			int const distance = Math::Length(difference); // 0x41C380
			if (best == -1 || distance < best) {
				best = distance;
				nearest = unit;
			}
		}
		DynamicVectorClass<InfantryClass *> & infantry = InitialValues::InfantryClass_Array; // 0xA83DE8
		for (int i = 0; i < infantry.Count; ++i) {
			InfantryClass * const soldier = infantry.Items[i];
			if (!Is_Center_Candidate(soldier, this)) {
				continue;
			}
			CoordStruct there;
			soldier->GetCoords(&there);
			CoordStruct here;
			first->GetCoords(&here);
			// The same length, inlined here: the square root of the sum.
			int const distance = Inline_Distance(there, here);
			if (best == -1 || distance < best) {
				best = distance;
				nearest = soldier;
			}
		}
		if (nearest != nullptr) {
			if (nearest->TubeIndex < 0) { // +0x684
				*center = nearest;
			} else {
				// The exit cell of the tunnel the foot is in.
				TubeClass const * const tube = TubeClass::Array.Items[nearest->TubeIndex]; // 0x8B4138
				CellStruct const exit = tube->ExitCell; // +0x28
				*center = MapClass::Instance.GetCellAt(exit); // 0x5657A0
			}
			*closest = FirstUnit;
		}
		return;
	}
	int count = 0;
	int sumX = 0;
	int sumY = 0;
	int bestDistance = 0;
	FootClass * best = nullptr;
	for (FootClass * member = first; member != nullptr; member = member->NextTeamMember) {
		if (!TeamClass::IsUsable(member)
			|| (!member->IsInitiated && member->WhatAmI() != AbstractType::Aircraft)
			|| !member->IsInPlayfield) { // +0x3D5
			continue;
		}
		sumX += member->Location.X; // +0x9C
		sumY += member->Location.Y;
		++count;
		// A GuardSlower type weighs its slow members twice.
		if (Type->GuardSlower && member->vt_entry_4E0()) { // +0xA7; slot 312
			sumX += member->Location.X;
			sumY += member->Location.Y;
			++count;
		}
		// A naval transport that carries passengers is never the closest
		// member. A best distance of 0 counts as none yet (quirk kept).
		if (member->GetTechnoType()->Passengers <= 0 || !member->GetTechnoType()->Naval) { // +0x5E0, +0xCCE
			int const distance = member->DistanceFromSquared(Focus); // 0x5F6500
			if (bestDistance == 0 || distance < bestDistance) {
				bestDistance = distance;
				best = member;
			}
		}
	}
	if (count != 0) {
		Point2D const average{sumX / count, sumY / count};
		CellClass * const cell = MapClass::Instance.GetTargetCell(average); // 0x565730
		*center = cell;
		if (best == nullptr) {
			best = FirstUnit;
		}
		// A cell the member could not enter: the member is the center.
		if (best->IsCellOccupied(cell, static_cast<FacingType>(-1), -1, nullptr, true) != 0) { // slot 107
			*center = best;
		}
	}
	if (best != nullptr) {
		*closest = best;
	}
}

// gamemd 0x6EB380 TeamClass::TookDamage(FootClass *, DamageState, ObjectClass *) (?)
void TeamClass::TookDamage(FootClass * member, DamageState state, ObjectClass * source)
{
	(void)member;
	if (source == nullptr || state == DamageState::Unaffected || Type->Suicide) { // +0xAF
		return;
	}
	if (!IsMoving) {
		SpawnCell = nullptr;
		NeedsReGrouping = true;
		IsReforming = true;
		return;
	}
	for (FootClass * other = FirstUnit; other != nullptr; other = other->NextTeamMember) {
		if (other == source) {
			return;
		}
	}
	FootClass * const first = FirstUnit;
	if (first == nullptr || first->WhatAmI() == AbstractType::Aircraft
		|| first->GetWeapon(0)->WeaponType == nullptr // slot 254
		|| Focus == source) {
		return;
	}
	if (Type->Annoyance) { // +0xA6
		SpawnCell = nullptr;
		NeedsReGrouping = true;
		IsReforming = true;
	}
	if (Focus != nullptr) {
		TechnoClass * const techno = AbstractClass::AsTechno(Focus); // 0x40DD70
		if (techno != nullptr && techno->GetWeapon(0)->WeaponType != nullptr) {
			if (SpawnCell == nullptr) {
				return;
			}
			CoordStruct coords;
			SpawnCell->GetCoords(&coords);
			if (techno->IsCloseEnoughToAttackCoords(&coords)) { // slot 236
				return;
			}
		}
	}
	// The source is asked what it is and the answer dropped.
	(void)source->WhatAmI();
	if constexpr (Library::Points) {
		// LIBRARY Gamma6 TeamRetaliate= (Ares 0.7): the members take the
		// offender.
		Library::Gamma6::Team_Retaliate(FirstUnit, Owner, source);
	}
}

// gamemd 0x6EC3D0 TeamClass::FetchLeader() const (?)
FootClass * TeamClass::FetchLeader() const
{
	FootClass * leader = FirstUnit;
	int best = -1;
	for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
		// The rating is read before the member is checked.
		int const rating = member->GetTechnoType()->LeadershipRating; // +0x5FC
		if (Is_Active_Member(member) && rating > best) {
			best = rating;
			leader = member;
		}
	}
	return leader;
}


// gamemd 0x6EB490 TeamClass::CoordinateAttack() (?)
void TeamClass::CoordinateAttack()
{
	if (Focus == nullptr) {
		Focus = QueuedFocus;
	}
	FootClass * const leader = FetchLeader(); // inlined in the original
	if (Focus != nullptr && Focus->WhatAmI() == AbstractType::Cell && FirstUnit != nullptr
		&& leader->WhatAmI() != AbstractType::Aircraft) {
		CellClass * const cell = static_cast<CellClass *>(Focus);
		// The point's Z is an uninitialized stack word in the original.
		CoordStruct const point{0, 0, 0};
		if (cell->GetSomeObject(point, false) != nullptr) { // 0x47C5A0
			Focus = cell->GetSomeObject(point, false);
		}
	}
	// Every eighth frame (the remainder of a negative frame number taken
	// the way the compiler does), a shot the leader may not fire marks the
	// target as not assigned. The original asks a null leader of an empty
	// team; nothing is asked here.
	if (Unsorted::CurrentFrame % 8 == 4 && leader != nullptr) {
		int const weapon = leader->SelectWeapon(Focus); // slot 185
		if (leader->GetFireError(Focus, weapon, true) == 5) { // slot 240; ILLEGAL
			TargetNotAssigned = true;
		}
	}
	if (Focus != nullptr) {
		ScriptActionNode action;
		CurrentScript->GetCurrentAction(&action);
		bool busy = false;
		for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
			if (member->IsAlive) {
				if (Is_Straggler(member)) {
					Gather_Straggler(this, member);
				}
				if (Is_Active_Member(member)) {
					if (action.Action == 15 && member->WhatAmI() == AbstractType::Infantry
						&& static_cast<InfantryClass *>(member)->Type->Infiltrate) { // +0x6C0, +0xEBE
						member->QueueMission(Mission::Capture, false);
						member->SetTarget(Focus);
					} else {
						Mission const mission = member->GetCurrentMission(); // slot 97, asked each time
						if (mission != Mission::Attack && member->GetCurrentMission() != Mission::Enter
							&& member->GetCurrentMission() != Mission::Capture
							&& member->GetCurrentMission() != Mission::Sabotage
							&& (member->GetCurrentMission() != Mission::Unload || !member->CanDeployNow())) { // slot 313
							member->SendToFirstLink(RadioCommand::NotifyUnlink); // slot 157
							member->QueueMission(Mission::Attack, false);
							member->SetTarget(nullptr);
							member->SetDestination(nullptr, true);
						}
					}
					if (member->Target != Focus && member->Target == nullptr) { // +0x2B4
						member->SetTarget(Focus);
					}
					// An aircraft with a weapon and no ammunition left does
					// not hold the step.
					if (member->WhatAmI() != AbstractType::Aircraft || member->GetWeapon(0)->WeaponType == nullptr
						|| member->Ammo > 0) {
						busy = true;
					}
					continue;
				}
			}
			// A dead or inactive member holds the step only when it is in
			// limbo and the type is Droppod.
			if (Type->Droppod && member->InLimbo) { // +0xB0
				busy = true;
			}
		}
		if (busy) {
			return;
		}
	}
	StepCompleted = true;
}

// gamemd 0x6EBF50 TeamClass::HandleLaggingMembers() (?)
bool TeamClass::HandleLaggingMembers()
{
	if (!IsLagging) {
		return false;
	}
	bool lagging = false;
	for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
		if (!Is_Active_Member(member)) {
			continue;
		}
		int stray = GetStrayDistance(); // inlined in the original
		if (member->WhatAmI() == AbstractType::Aircraft) {
			stray *= 3;
		}
		if (Type->GuardSlower && !member->vt_entry_4E0()) {
			stray /= 3;
		}
		// The closest member is read unchecked.
		CoordStruct anchor;
		ClosestMember->GetCoords(&anchor);
		CoordStruct position;
		member->GetCoords(&position);
		if (Inline_Distance(anchor, position) > stray) {
			if (member->Destination == nullptr) {
				member->QueueMission(Mission::Move, false);
				member->SetDestination(ClosestMember, true);
			}
			lagging = true;
		} else if (member->GetCurrentMission() != Mission::Guard) {
			member->QueueMission(Mission::Guard, false);
			member->SetDestination(nullptr, true);
		}
	}
	IsLagging = lagging;
	return lagging;
}


// gamemd 0x6EBAD0 TeamClass::CoordinateMove() (?)
void TeamClass::CoordinateMove()
{
	bool arrived = true;
	bool anyActive = false;
	FootClass * member = FirstUnit;
	if (member == nullptr) {
		return;
	}
	if (Focus == nullptr) {
		Focus = QueuedFocus;
		if (Focus == nullptr) {
			return;
		}
	}
	if (HandleLaggingMembers()) {
		return;
	}
	for (; member != nullptr; member = member->NextTeamMember) {
		if (Is_Straggler(member) && Gather_Straggler(this, member)) {
			arrived = false;
		}
		if (member->GetCurrentMission() == Mission::Unload || member->QueuedMission == Mission::Unload) { // +0xB4
			arrived = false;
		}
		if (!Is_Active_Member(member)) {
			continue;
		}
		if (member->GetCurrentMission() == Mission::Unload || member->QueuedMission == Mission::Unload) {
			continue;
		}
		int stray = GetStrayDistance();
		if (member->IsInAir()) { // slot 21
			stray *= 2;
		}
		anyActive = true;
		int const distance = member->DistanceFrom3D(Focus);
		bool far = distance > stray;
		if (!far && member->GetHeight() < 0) { // slot 114
			ScriptActionNode next;
			CurrentScript->GetNextAction(&next); // 0x691540
			far = next.Action != 3;
		}
		if (!far && member->WhatAmI() == AbstractType::Aircraft && member->GetZ() > 0) { // slot 116
			CoordStruct position;
			member->GetCoords(&position);
			if (MapClass::Instance.GetTargetCell(Point2D{position.X, position.Y}) != Focus) {
				ScriptActionNode next;
				CurrentScript->GetNextAction(&next);
				far = next.Action != 3;
			}
		}
		if (far) {
			if (Type->Aggressive && member->Target != nullptr) { // +0xAD
				if (!member->unknown_bool_68E) {
					continue;
				}
				member->SetTarget(nullptr);
			}
			if (member->GetCurrentMission() != Mission::Move) {
				member->QueueMission(Mission::Move, false);
				if (member->ReadyToNextMission()) { // slot 128
					member->NextMission(); // slot 123
				}
			}
			if (member->Destination == nullptr) {
				member->SetDestination(Focus, true);
			}
			AbstractClass * const destination = member->Destination;
			if (destination != Focus) {
				if (member->GetTechnoType()->BalloonHover // +0xD6A
					|| (member->WhatAmI() == AbstractType::Aircraft
						&& destination == member->GetCell())) { // slot 111
					member->SetDestination(Focus, true);
				}
			}
			arrived = false;
		} else if (member->GetCurrentMission() == Mission::Move) {
			// Arrived: a mover close enough to its destination that has
			// stopped (or one without a destination) and has no target
			// drops the destination and idles.
			bool done = member->Destination == nullptr;
			if (!done && member->DistanceFrom3D(member->Destination) <= RulesClass::Instance->CloseEnough) { // +0x1718
				done = !Locomotor_Is_Moving(member);
			}
			if (done && member->Target == nullptr) {
				member->SetDestination(nullptr, true);
				member->EnterIdleMode(false, true); // slot 289
			}
		}
		// A member with a destination still holds the step, unless it is an
		// aircraft over its destination cell or a BalloonHover techno within
		// the stray distance.
		bool const overCell = member->WhatAmI() == AbstractType::Aircraft && member->Destination == member->GetCell();
		bool const hovering = (member->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
			&& member->GetTechnoType()->BalloonHover && distance < stray;
		if (member->Destination != nullptr && !overCell && !hovering) {
			arrived = false;
		}
	}
	if (anyActive && arrived && IsMoving) {
		StepCompleted = true;
	}
}

// gamemd 0x6EB870 TeamClass::Regroup() (?)
bool TeamClass::Regroup()
{
	bool regrouped = true;
	for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
		if (!member->IsAlive) {
			continue;
		}
		if (Is_Straggler(member)) {
			Gather_Straggler(this, member);
		}
		if (!Is_Active_Member(member)) {
			continue;
		}
		int const stray = GetStrayDistance();
		if (member->DistanceFrom3D(SpawnCell) > stray
			&& (member->GetCurrentMission() != Mission::Area_Guard || member->Target == nullptr)) {
			if (member->Destination == nullptr) {
				regrouped = false;
				member->QueueMission(Mission::Move, false);
				CoordStruct coords;
				SpawnCell->GetCoords(&coords);
				// The cell of the spawn point (division by 256, toward zero),
				// passed through FootClass 0x4DA020.
				CellStruct const cell{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
				CellStruct adjusted;
				CellStruct const result = *member->sub_4DA020(&adjusted, &cell);
				member->SetDestination(MapClass::Instance.GetCellAt(result), true);
			}
		} else if (member->GetCurrentMission() != Mission::Area_Guard) {
			member->QueueMission(Mission::Guard, false);
			member->SetDestination(nullptr, true);
		}
	}
	if (regrouped) {
		NeedsReGrouping = false;
	}
	return regrouped;
}
