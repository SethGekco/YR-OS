// InfantryClass::SetDestination and the jumpjet soldier's choice between
// flying and walking (wave 21a, foundation pass).

#include "infantry/infantryclass.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "runtime/comholder.h"
#include "runtime/fixes.h"

#include <algorithm>

namespace {

// The jumpjet locomotor's class id, {92612C46-F71F-11D1-AC9F-006008055BB5}
// (0x7E9AC0), and the walking one's, {4A582744-9839-11D1-B709-
// 00A024DDAFD1} (0x7E9A60).
ClassID const JumpjetLocomotorID{0x92612C46u, 0xF71F, 0x11D1, {0xAC, 0x9F, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
ClassID const WalkLocomotorID{0x4A582744u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};

// The cell of a position, each coordinate divided by 256 toward zero
// (cdq; and edx, 0xFF; add; sar 8), through CellStruct's constructor
// (0x42D470).
CellStruct CellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8)};
}

// The class id of the locomotor `*holder` holds, through its IPersist
// (`construct`: the holder made by 0x5233D0; else assigned by 0x45AEA0),
// compared with `id`. The executable raises E_POINTER (0x7DC720) without a
// locomotor or its IPersist.
bool LocomotorIs(LocomotionClass ** holder, ClassID const & id, bool construct)
{
	LocomotionClass * persist = nullptr;
	if (construct) {
		ComHolder::Construct_Persist(&persist, holder); // 0x5233D0
	} else if (*holder != nullptr) {
		LocomotionClass::AssignPersist(&persist, holder); // 0x45AEA0
	}
	bool same = false;
	bool asked = true;
	if constexpr (Fixes::Enabled) {
		// FIX InfantryNullLocomotor, the executable raises a COM error
		// (0x7DC720 with E_POINTER: a C++ exception nothing in the game
		// catches) for a soldier without a locomotor, or whose locomotor
		// does not answer the interface asked for; this takes no locomotor
		// as one that does nothing (here: no match).
		asked = persist != nullptr;
	}
	if (asked) {
		ClassID got;
		persist->GetClassID(&got); // IPersist slot 3
		same = Platform_SameId(got, id);
	}
	LocomotionClass::ReleaseHolder(&persist); // 0x4B4D50
	return same;
}

// Whether the locomotor is moving (ILocomotion slot 4). The executable
// raises E_POINTER without one (FIX InfantryNullLocomotor: not moving).
bool LocomotorMoving(LocomotionClass * locomotor)
{
	if constexpr (Fixes::Enabled) {
		if (locomotor == nullptr) { // FIX InfantryNullLocomotor
			return false;
		}
	}
	return locomotor->Is_Moving();
}

// A locomotor carrying another that may let it go now hands it back: the
// holder's locomotor is released and the one underneath takes its place
// (IPiggyback slots 7, 5 and 4).
void EndRide(LocomotionClass ** holder, IPiggyback * piggy)
{
	if (piggy == nullptr || !piggy->Is_Piggybacking() || !piggy->Is_Ok_To_End()) {
		return;
	}
	if (*holder != nullptr) {
		(*holder)->Release();
	}
	*holder = nullptr;
	piggy->End_Piggyback(holder);
}

} // namespace

// gamemd 0x5221D0 InfantryClass::JumpjetShouldFly(CellStruct *, CellStruct *) (?)
bool InfantryClass::JumpjetShouldFly(CellStruct * from, CellStruct * to)
{
	// The height is asked twice; the first answer is not used. The owner
	// is read unchecked.
	// FIX InfantryNullOwner: the executable asks a null owner about the
	// ion storm and whether a human controls it (0x53A130, 0x50B730 read
	// through null); this counts a soldier without one as a computer
	// player's outside an ion storm.
	bool const owned = !Fixes::Enabled || Owner != nullptr;
	(void)GetHeight(); // slot 114
	if (owned && Owner->IonSensitivesShouldBeOffline()) { // +0x21C; 0x53A130
		return false;
	}
	if (GetHeight() > 0) {
		return true;
	}
	if (owned && Owner->IsControlledByHuman()) { // 0x50B730
		CellClass * const start = MapClass::Instance.GetCellAt(*from); // 0x5657A0
		if (start != nullptr && start->IsAtTunnelMouth()) { // 0x484AE0
			return false;
		}
	}
	// MovementZone 7 (infantry); the destination cell's bridge-head flag
	// (bit 8 of +0x140) for its level.
	auto const toBridge = [to]() {
		return (MapClass::Instance.GetCellAt(*to)->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0;
	};
	if (!MapClass::Instance.AreCellsInSameZone(from, to, 7, OnBridge, toBridge(), false)) { // +0x8C; 0x56D100
		return true;
	}
	if (from->X == to->X && from->Y == to->Y) {
		return false;
	}
	int const dy = to->Y - from->Y;
	int const dx = to->X - from->X;
	int const distance = std::max(dx < 0 ? -dx : dx, dy < 0 ? -dy : dy);
	if (distance == 1) {
		return false;
	}
	if (distance >= 4) {
		return true;
	}
	if (!MapClass::Instance.IsWithinUsableArea(*from, true) || !MapClass::Instance.IsWithinUsableArea(*to, true)) { // 0x578460
		return true;
	}
	// A walk of more than 7 path steps is flown.
	return AStarClass::Instance.AttemptPath(from, to, this, OnBridge, toBridge(), static_cast<MovementZone>(7)) > 7; // 0x42D170
}

// gamemd 0x51AA40 InfantryClass::SetDestination(AbstractClass *, bool)
void InfantryClass::SetDestination(AbstractClass * destination, bool unknown)
{
	// A human's soldier in one of its four deploy sequences takes no
	// destination at all. (The house is read unchecked here and below:
	// FIX InfantryNullOwner, a soldier without one counts as a computer's.)
	HouseClass * const house = GetOwningHouse(); // slot 15
	if ((!Fixes::Enabled || house != nullptr) && house->IsControlledByHuman() && IsInDeploySequence()) { // 0x50B730; +0x6C4: 27..30
		return;
	}
	// A jumpjet soldier sent to its own cell takes nothing either.
	if (Type->JumpJet && destination != nullptr) { // +0x6C0; +0xD94
		CoordStruct here;
		CellStruct const mine = CellOf(*GetCoords(&here)); // slot 18
		CoordStruct there;
		CellStruct const target = CellOf(*destination->GetCoords(&there));
		if (target.X == mine.X && target.Y == mine.Y) {
			return;
		}
	}
	// The rocker link is cut on both sides.
	if (DirectRockerLinkedUnit != nullptr) { // +0x2A8
		DirectRockerLinkedUnit->DirectRockerLinkedUnit = nullptr;
		DirectRockerLinkedUnit = nullptr;
	}
	// Moving toward a new place from a cell it may stand in: the
	// locomotor stops, unless a walking soldier attacking is given its
	// destination again. (The arguments of IsClearToMove are pushed before
	// the coordinates are asked for.)
	if (LocomotorMoving(Locomotor) && destination != nullptr) { // +0x674
		CoordStruct here;
		GetCoords(&here); // slot 18
		CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{here.X, here.Y}); // 0x565730
		if (cell->IsClearToMove(Type->SpeedType, true, false, -1, static_cast<MovementZone>(0), -1,
				true)) { // +0x67C; 0x4834A0
			if (Type->JumpJet || CurrentMission != Mission::Attack || Destination != destination) { // +0xAC; +0x5A4
				StopMoving(); // slot 320
			}
		}
	}
	// A human's crawling soldier given its destination again stands up,
	// unless its type is a Fraidycat or a Cyborg.
	if ((!Fixes::Enabled || Owner != nullptr) && Owner->IsControlledByHuman() && destination != nullptr // FIX InfantryNullOwner
		&& Destination == destination
		&& Crawling // +0x6DB
		&& !Type->Fraidycat && !Type->Cyborg) { // +0xEBF; +0xEAC
		PlayAnim(Sequence::Up, false, false); // slot 342
	}
	if ((GetCurrentMission() == Mission::Enter || QueuedMission == Mission::Enter) && !HasAnyLink()) { // slot 97; +0xB4; 0x65AE30
		// Entering something without a radio contact.
		TechnoClass * const techno = AbstractClass::AsTechno(destination); // 0x40DD70
		if (techno != nullptr) {
			if (techno->HasAnyLink()) {
				// The place is busy: a vehicle or a building to enter is
				// queued up for (QueueUpToEnter, the destination when it is of
				// the same kind as the busy one, else null), the archive
				// target cleared, and the soldier stays where it is
				// (FootClass's body with no destination).
				AbstractType const kind = techno->WhatAmI(); // slot 11
				if (kind == AbstractType::Unit || kind == AbstractType::Building) {
					QueueUpToEnter = destination != nullptr && destination->WhatAmI() == kind
						? static_cast<TechnoClass *>(destination)
						: nullptr; // +0x500
					SetArchiveTarget(nullptr); // 0x70C610
					destination = nullptr;
				} else {
					SetArchiveTarget(destination);
				}
			} else if (SendCommand(RadioCommand::RequestLink, techno) == RadioCommand::AnswerPositive) { // slot 158
				// In contact now: loading is asked for; an answer of
				// loading ends here (FootClass's body is not reached).
				RadioCommand const answer = SendToFirstLink(RadioCommand::RequestLoading); // slot 157
				if (answer == RadioCommand::AnswerLoading) {
					return;
				}
				if (answer != RadioCommand::AnswerPositive) {
					SendToFirstLink(RadioCommand::NotifyUnlink);
				}
			}
		}
	} else {
		PathDirections[0] = -1; // +0x5E0
	}
	// A jumpjet soldier walking (on its walking locomotor) toward a new
	// place puts it first in its NavQueue and is sent to its own cell
	// instead (none on a bridge head).
	if (destination != nullptr && Type->JumpJet && LocomotorMoving(Locomotor)
		&& LocomotorIs(&Locomotor, WalkLocomotorID, false)) { // dword compare of the 16 bytes
		NavQueue.InsertAfter(destination, -1); // +0x5AC, inserted at the head (in line)
		CellClass * const cell = GetCell(); // slot 113
		destination = cell != nullptr && (cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) == 0 ? cell : nullptr;
	}
	// A jumpjet soldier at rest chooses between flying and walking.
	if (Type->JumpJet && destination != nullptr && !LocomotorMoving(Locomotor)) {
		CoordStruct there;
		CellStruct to = CellOf(*destination->GetCoords(&there)); // slot 18
		CoordStruct going;
		CellStruct from = CellOf(*GetDestination(&going, nullptr)); // slot 19
		bool fly = JumpjetShouldFly(&from, &to);
		bool const jumpjet = Type->JumpJet && LocomotorIs(&Locomotor, JumpjetLocomotorID, true); // byte compare
		if (Type->HoverAttack) { // +0x390
			fly = true;
		}
		if (jumpjet) {
			if (!fly) {
				// To walk: a ride the jumpjet carries ends first; then a
				// walking locomotor, linked to the soldier, takes over with
				// the jumpjet riding on it.
				IPiggyback * piggy = nullptr;
				if (Locomotor != nullptr) {
					LocomotionClass::TryPiggyback(&piggy, &Locomotor); // 0x45AF20
					EndRide(&Locomotor, piggy);
				}
				// The game registers the walking locomotor; the executable
				// raises a COM error for a failed creation (FIX
				// InfantryLandNoWalker: the soldier keeps its locomotor).
				LocomotionClass * walker = nullptr;
				LocomotionClass::CreateInstance(&walker, &WalkLocomotorID, nullptr, 7); // 0x41C250
				bool made = true;
				if constexpr (Fixes::Enabled) {
					made = walker != nullptr; // FIX InfantryLandNoWalker
				}
				if (made) {
					walker->Link_To_Object(static_cast<ObjectClass *>(this)); // ILocomotion slot 3
					IPiggyback * walkerPiggy = nullptr;
					LocomotionClass::TryPiggyback(&walkerPiggy, &walker);
					LocomotionClass::AssignPiggyback(&piggy, walkerPiggy); // 0x5233A0
					if (walkerPiggy != nullptr) {
						walkerPiggy->Release();
					}
					if (piggy != nullptr) {
						piggy->Begin_Piggyback(Locomotor); // IPiggyback slot 3
						ComHolder::Assign(&Locomotor, walker); // 0x523370
					}
					walker->Release();
				}
				if (piggy != nullptr) {
					piggy->Release();
				}
			}
		} else if (fly && Locomotor != nullptr) {
			// To fly: the walker hands the jumpjet back.
			IPiggyback * piggy = nullptr;
			LocomotionClass::TryPiggyback(&piggy, &Locomotor);
			EndRide(&Locomotor, piggy);
			if (piggy != nullptr) {
				piggy->Release();
			}
		}
	}
	FootClass::SetDestination(destination, unknown); // 0x4D94B0
}
