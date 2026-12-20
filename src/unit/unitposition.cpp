// UnitClass::UpdatePosition (slot 99), wave 21b upper pass, read in the
// pseudocode and the disassembly of 0x739EC0 (the pseudocode loses the
// argument and several call arguments; every branch below follows the
// disassembly).
#include "unit/unitclass.h"

#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma10.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "anim/animclass.h"
#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "cell/cellclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "parasite/parasiteclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/randomizer.h"
#include "saveload/classids.h"
#include "spawn/slavemanagerclass.h"
#include "team/teamclass.h"
#include "trigger/tagclass.h"
#include "unittype/unittypeclass.h"

namespace {

// The zero position Scatter is given (0xB1CFE8).
CoordStruct ZeroCoords()
{
	return CoordStruct{InitialValues::g_b1cfe8, InitialValues::g_b1cfec, InitialValues::g_b1cff0};
}

// The zero cell the tag events are raised with (0xB1CFB8).
CellStruct ZeroCell()
{
	return CellStruct{InitialValues::g_b1cfb8, InitialValues::g_b1cfba};
}

// The cell a position lies in, each coordinate divided by 256 toward zero
// (cdq; and 0xFF; add; sar 8) and cut to 16 bits.
CellStruct CellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

bool SameCell(CellStruct const & a, CellStruct const & b)
{
	return a.X == b.X && a.Y == b.Y;
}

// `object`'s tag, when it has one, hears `event` from `by` with the zero
// cell, not forced and without a source.
void RaiseTag(ObjectClass * object, int event, ObjectClass * by)
{
	if (object->AttachedTag != nullptr) { // +0x34
		object->AttachedTag->RaiseEvent(event, by, ZeroCell(), false, nullptr); // 0x6E53A0
	}
}

// One of `sounds` drawn at random, played at `where`: Random() taken
// unsigned modulo the count (xor edx; div).
void PlayRandomOf(DynamicVectorClass<int> const & sounds, CoordStruct const & where)
{
	unsigned const draw = static_cast<unsigned>(Randomizer::Global.Random()); // 0x886B88; 0x65C780
	VocClass::PlayAt(sounds.Items[draw % static_cast<unsigned>(sounds.Count)], where, nullptr); // 0x7509E0
}

// Whether the locomotor is Hover: its IPersist (QueryInterface 0x818858,
// the old smart pointer released through 0x4B4D50) gives the class id
// (slot 3), compared with 0x7E9A40. Without a locomotor or an IPersist
// the executable raises E_POINTER (0x7DC720); false under FIX
// UnitPositionNoLocomotor (UpdatePosition).
bool LocomotorIsHover(ILocomotion ** holder)
{
	COM::IPersist * persist = nullptr;
	if (*holder != nullptr) {
		LocomotionClass::AssignPersist(&persist, holder); // 0x45AEA0's steps, in line
	}
	if (persist == nullptr) {
		if constexpr (!Fixes::Enabled) {
			ComSupport::Issue_Error(ComSupport::PointerError); // 0x7DC720
		}
		return false;
	}
	ClassID id{};
	persist->GetClassID(&id); // IPersist slot 3
	persist->Release();
	return Platform_SameId(id, ClassIds::HoverLocomotion);
}

// Slot 229 (+0x394), AddPassenger: every foot class has FootClass's
// entry (0x4DE630), a building TechnoClass's (0x710670).
void Board(TechnoClass * transport, FootClass * passenger)
{
	transport->AddPassenger(passenger); // slot 229
}

// What entering a transport or a building (QueryCanEnter answered) does
// first in both places: no archive target, off the bridge, the mission
// clock and the gattling back to zero, a mind controller lets go, and off
// the map.
void LeaveForInside(UnitClass * unit)
{
	unit->SetArchiveTarget(nullptr);   // 0x70C610
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): off the deck's list first.
		Library::Delta4::Leave_Deck(unit);
	}
	unit->OnBridge = false;            // +0x8C
	unit->MissionAccumulateTime = 0;   // +0xC4
	unit->SetGattlingValue(0);         // 0x70DE00
	unit->SetCurrentWeaponStage(0);    // 0x70DDD0
	if (unit->MindControlledBy != nullptr && unit->MindControlledBy->CaptureManager != nullptr) { // +0x2C0; +0x2BC
		unit->MindControlledBy->CaptureManager->FreeUnit(unit); // 0x471FF0
	}
	unit->Limbo(); // slot 53
}

} // namespace

// Slot 99 (+0x18C). Every case first: a vehicle that deploys tries it
// (for `how` 0 and 2) and stops there if that killed it. `how` 2 (the
// vehicle reached a cell) is the rest of the body before the tail: the
// crush of a crushable overlay, TryCrushCell (slot 333) on the cell and
// FootClass's body when the vehicle still lives.
// gamemd 0x739EC0 UnitClass::UpdatePosition(int)
void UnitClass::UpdatePosition(int how)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	CellStruct buffer;
	CellStruct const myCell = *GetMapCoords(&buffer); // slot 110; kept for the tail

	if ((how == 2 || how == 0) && IsDeploying) { // +0x68C
		TryToDeploy(); // 0x7393C0
		if (!IsAlive) { // +0x90
			return;
		}
	}

	if (how == 2) {
		TechnoClass * const link = GetNthLink(0); // 0x65AD30

		// A powered unit without a powered centre goes out, unless a
		// building stands in its cell.
		if (Type->PoweredUnit && !Owner->GainedPoweredCenter(Type) // +0x6C4 +0x410; +0x21C; 0x50E1B0
			&& GetCell()->GetBuilding() == nullptr) { // slot 111; 0x47C520
			Deactivate(); // 0x70FC90
		}

		BuildingClass * const here = static_cast<BuildingClass *>(GetCell()->GetBuilding());
		// (Eaten without a building there skips the bio reactor's test,
		// which needs one.)
		if (GetCurrentMission() == Mission::Eaten // slot 97
			&& here != nullptr && (here == Destination || here == Target)) { // +0x5A4; +0x2B4
			// Eaten by the building it drove into (a grinder): every
			// passenger, their passengers and the parasite inside are
			// paid out to the building's owner.
			RaiseTag(here, 1, this);
			CoordStruct where;
			// LIBRARY Delta4 Grinding.PlayDieSound=no (Phobos 0.4): neither.
			if (GetTechnoType()->VoiceDie.Count > 0 && Owner->IsControlledByCurrentPlayer() // slot 33; +0x4CC; 0x50B6F0
				&& !(Library::Points && Library::Delta4::Grinder_Silent(here))) {
				where = Location; // +0x9C
				PlayRandomOf(GetTechnoType()->VoiceDie, where);
			}
			if (GetTechnoType()->DieSound.Count > 0 // +0x520
				&& !(Library::Points && Library::Delta4::Grinder_Silent(here))) {
				where = Location;
				PlayRandomOf(GetTechnoType()->DieSound, where);
			}
			if constexpr (Library::Points) {
				// LIBRARY Delta3 Grinding.DisplayRefund= (Phobos 0.3).
				Library::Delta3::Grind_Start(here);
			}
			here->Owner->GiveMoney(GetRefund()); // slot 175; 0x4F9950
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 (Ares 0.2): the hijacker inside paid out too.
				int const hijacker = Library::Gamma2::Hijacker_Refund(this);
				if (hijacker != 0) {
					here->Owner->GiveMoney(hijacker);
				}
			}
			while (Passengers.FirstPassenger != nullptr) { // +0x118
				FootClass * const passenger = RemoveFirstPassenger(); // 0x4DE710
				if (passenger == nullptr) {
					continue;
				}
				while (passenger->Passengers.FirstPassenger != nullptr) {
					FootClass * const inner = passenger->RemoveFirstPassenger();
					if (inner != nullptr) {
						here->Owner->GiveMoney(inner->GetRefund());
						inner->UnInit(); // slot 62
					}
				}
				here->Owner->GiveMoney(passenger->GetRefund());
				passenger->UnInit();
			}
			if (ParasiteEatingMe != nullptr) { // +0x694
				here->Owner->GiveMoney(ParasiteEatingMe->GetRefund());
				ParasiteClass * const parasite = ParasiteEatingMe->ParasiteImUsing; // +0x69C
				// Started in line for 50 frames; the Clock word gets a
				// stale stack word (it carries no data).
				parasite->SuppressionTimer.StartTime = Unsorted::CurrentFrame; // +0x2C; 0xA8ED84
				parasite->SuppressionTimer.TimeLeft = 50;
				parasite->ExitUnit(); // 0x62A4A0
			}
			RaiseTag(this, 48, this);
			if (here->Type->Grinding) { // +0x520; +0x16AD
				CoordStruct coords;
				// LIBRARY Delta3 Grinding.Sound= (Phobos 0.3); Delta4 the
				// grinder's own EnterGrinderSound= (Phobos 0.4).
				VocClass::PlayAt(Library::Points
						? Library::Delta3::Grinder_Sound(here->Type,
							Library::Delta4::Own_Sound(here->Type->EnterGrinderSound, RulesClass::Instance->EnterGrinderSound))
						: RulesClass::Instance->EnterGrinderSound,
					*GetCoords(&coords), nullptr); // +0x268; slot 18
				if (here->Anims[static_cast<int>(BuildingAnimSlot::Active)] != nullptr) { // +0x568
					here->DestroyNthAnim(BuildingAnimSlot::Active); // 0x451E40
					bool const damaged = here->GetHealthPercentage() <= RulesClass::Instance->ConditionYellow; // 0x5F5C60; +0x1700
					here->PlayAnimOfSlot(BuildingAnimSlot::Special, damaged, false, 0); // 0x451750
				}
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 ReverseEngineersVictims (Ares 0.2).
				Library::Gamma2::Reverse_Engineer(here, this);
				// LIBRARY Delta3 Grinding.Weapon=, .DisplayRefund= (Phobos 0.3).
				Library::Delta3::Grinded(here, this);
			}
			UnInit(); // slot 62
			return;
		} else if (here != nullptr // LIBRARY Gamma10 (Ares 0.E): a tunnel entrance too
			&& (Library::Points ? (here->Type->UnitAbsorb || Library::Gamma10::Is_Tunnel(here)) : here->Type->UnitAbsorb)
			&& GetCurrentMission() == Mission::Enter // +0x16AE
			&& Destination == here) {
			// Absorbed by the building (a bio reactor).
			if (SendCommand(RadioCommand::QueryCanEnter, here) != RadioCommand::AnswerPositive) { // slot 158
				SetDestination(nullptr, true);        // slot 288
				QueueMission(Mission::Guard, false);  // slot 122
				Scatter(ZeroCoords(), true, true);    // slot 93
				return;
			}
			LeaveForInside(this);
			here->Passengers.AddPassenger(this); // +0x114; 0x4733A0
			if constexpr (Library::Points) {
				Library::Gamma10::Tunnel_Entered(here); // LIBRARY Gamma10: the entrance's sound
			}
			Undiscover(); // slot 71
			if (here->Type->ExtraPowerBonus > 0) { // +0xEE8
				here->Owner->RecheckPower = true; // +0x5778
			}
			return;
		}

		// Docking with a repair building (Enter or Patrol): at the dock's
		// cell a hovercraft takes a UnitRepair building as its destination;
		// at its destination the vehicle completes the entry and powers off.
		Mission const mission = GetCurrentMission();
		if ((mission == Mission::Enter || GetCurrentMission() == Mission::Patrol) && link != nullptr
			&& link->WhatAmI() == AbstractType::Building) {
			CoordStruct mine;
			CoordStruct dock;
			// Both positions go to their cell's centre and back to the
			// cell (the same cells).
			CellStruct const from = CellOf(*GetCoords(&mine));          // slot 18
			CellStruct const to = CellOf(*link->GetDockCoords(&dock, this)); // slot 42
			if (SameCell(from, to)) {
				if (LocomotorIsHover(&Locomotor) && static_cast<BuildingClass *>(link)->Type->UnitRepair // +0x674; +0x16A9
					&& Destination == nullptr) {
					Destination = link; // stored directly, not through slot 288
				}
				if (link == Destination) {
					FootClass::UpdatePosition(2); // 0x4D85D0
					SendToFirstLink(RadioCommand::RequestCompleteEnter); // slot 157
					// FIX UnitPositionNoLocomotor: the executable raises a
					// COM error (0x7DC720, E_POINTER) for a missing
					// locomotor, here, below and in LocomotorIsHover; this
					// powers nothing off, counts it as not moving and not
					// Hover.
					if constexpr (Fixes::Enabled) {
						if (Locomotor != nullptr) {
							Locomotor->Power_Off(); // ILocomotion slot 23
						}
					} else {
						if (Locomotor == nullptr) {
							ComSupport::Issue_Error(ComSupport::PointerError);
						}
						Locomotor->Power_Off();
					}
					return;
				}
			}
		}

		// Tethered to a building at the cell north of it while entering:
		// unless the building lets it complete the entry (answers 1 or 5),
		// it scatters.
		if (IsTether && link != nullptr && link->WhatAmI() == AbstractType::Building // +0x418
			&& GetCurrentMission() == Mission::Enter) {
			CellStruct const north{myCell.X, static_cast<short>(myCell.Y - 1)};
			if (map.GetCellAt(north)->GetBuilding() == link) { // 0x5657A0
				RadioCommand const answer = SendCommand(RadioCommand::RequestCompleteEnter, link);
				if (answer != RadioCommand::AnswerPositive && answer != RadioCommand::unknown_5) {
					Scatter(ZeroCoords(), true, false);
				}
			}
		}

		// Entering a transport in the same cell (a building, else an
		// aircraft, else a unit there; itself stands for the next object).
		ObjectClass * found = GetCell()->GetBuilding();
		if (found == nullptr) {
			found = GetCell()->GetAircraft(OnBridge); // 0x47EBF0
			if (found == nullptr) {
				found = GetCell()->GetUnit(OnBridge); // 0x47EBA0
			}
		}
		if (found == this) {
			found = AbstractClass::AsTechno(found->NextObject); // +0x30; 0x40DD70
		}
		TechnoClass * const transport = static_cast<TechnoClass *>(found);
		if (GetCurrentMission() == Mission::Enter && transport != nullptr && transport != this) {
			CellStruct theirs;
			CellStruct ours;
			CellStruct const & a = *transport->GetMapCoords(&theirs); // slot 110
			CellStruct const & b = *GetMapCoords(&ours);
			if (SameCell(b, a) && ContainsLink(transport) // 0x65AD50
				&& transport->GetTechnoType()->Passengers > 0) { // +0x5E0
				if (SendCommand(RadioCommand::QueryCanEnter, transport) != RadioCommand::AnswerPositive) {
					SetDestination(nullptr, true);
					QueueMission(Mission::Guard, false);
					Scatter(ZeroCoords(), true, true);
					return;
				}
				LeaveForInside(this);
				Board(transport, this); // slot 229
				if (transport->GetTechnoType()->OpenTopped) { // +0x5E4
					transport->EnteredOpenTopped(this); // 0x710470
				}
				Transporter = transport; // +0x11C
				if (Type->OpenTopped) {
					SetTargetForPassengers(nullptr); // 0x710550
				}
				Undiscover(); // slot 71
				return;
			}
		}

		// Tethered and not entering (or entering something other than its
		// link): the vehicle tells its link it is unloaded and follows the
		// answer.
		if (IsTether
			&& (GetCurrentMission() != Mission::Enter
				|| (AbstractClass::AsTechno(Destination) != nullptr && GetNthLink(0) != Destination))
			&& GetCurrentMission() != Mission::Unload) {
			// At its destination: none, or the cell it stands in.
			bool atDestination = Destination == nullptr;
			if (Destination != nullptr && Destination->WhatAmI() == AbstractType::Cell) { // slot 11
				CellStruct const standing = CellOf(Location);
				if (SameCell(static_cast<CellClass *>(Destination)->MapCoords, standing)) { // +0x24
					atDestination = true;
				}
			}
			bool settled = map.GetTargetCell(Point2D{Location.X, Location.Y})->GetBuilding() != nullptr // 0x565730
				&& !atDestination;
			if (!settled) {
				TechnoClass * const dock = GetNthLink(0);
				// In a weapons factory that is its link: nothing (never
				// true here; the first test found no building in the cell).
				if (!atDestination && dock != nullptr && dock->WhatAmI() == AbstractType::Building
					&& static_cast<BuildingClass *>(dock)->Type->WeaponsFactory // +0x16BD
					&& map.GetTargetCell(Point2D{Location.X, Location.Y})->GetBuilding() == dock) {
					settled = true;
				}
				if (!settled) {
					RadioCommand const answer = SendToFirstLink(RadioCommand::NotifyUnloaded);
					if constexpr (Library::Points) {
						// LIBRARY Delta6 HarvesterScanAfterUnload= (Phobos 0.5).
						Library::Delta6::Note_Unloaded(this);
					}
					if (answer == RadioCommand::AnswerLeave) {
						AbstractClass * const destination = Destination;
						if (destination != nullptr && destination != GetCell()) {
							if ((destination->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) { // +0x14
								SendCommand(RadioCommand::RequestLoading, static_cast<TechnoClass *>(destination));
							}
						} else {
							BuildingClass * const factory = dock != nullptr && dock->WhatAmI() == AbstractType::Building
								? static_cast<BuildingClass *>(dock) : nullptr;
							if (Type->Harvester || Type->Weeder) { // +0xE0E; +0xE0F
								QueueMission(Mission::Harvest, true);
							} else if (SlaveManager != nullptr) { // +0x2D8
								SlaveManager->StartScanning(); // 0x6B0CC0
							} else if (!Owner->IsControlledByHuman() && factory != nullptr // 0x50B730
								&& factory->Type->WeaponsFactory) {
								// A computer's vehicle out of its factory goes
								// where the house sends it, then guards there.
								CellStruct place;
								CellStruct const cell = *Owner->WhereToGo(&place, this); // 0x500200
								if (cell.X == InitialValues::g_b1cfb8 && cell.Y == InitialValues::g_b1cfba) {
									SetArchiveTarget(nullptr);
								} else {
									QueueMission(Mission::Move, false);
									SetDestination(map.GetCellAt(cell), true);
									NextMission(); // slot 123
									SetArchiveTarget(map.GetCellAt(cell));
									QueueMission(Mission::Area_Guard, false);
								}
							} else if (ArchiveTarget != nullptr && ArchiveTarget != Destination) { // +0x218
								SetDestination(ArchiveTarget, true);
							} else {
								AbortMotion(); // 0x4DF0D0
								Scatter(ZeroCoords(), true, false);
							}
						}
					} else if (answer != RadioCommand::AnswerNegative && (Type->Harvester || Type->Weeder)) {
						if (ArchiveTarget != nullptr) {
							QueueMission(Mission::Harvest, false);
							// LIBRARY Delta6 HarvesterScanAfterUnload= (Phobos 0.5): nearer ore.
							SetDestination(Library::Points ? Library::Delta6::Return_Target(this, ArchiveTarget) : ArchiveTarget, true);
							SetArchiveTarget(nullptr);
						} else if (Destination == nullptr) {
							Scatter(ZeroCoords(), true, false);
						}
					}
				}
			}
			// Still in a building's cell with nowhere to go: away.
			if (map.GetTargetCell(Point2D{Location.X, Location.Y})->GetBuilding() != nullptr && Destination == nullptr
				&& NavQueue.Count == 0 && unknown_abstract_array_588.Count == 0) { // +0x5BC; +0x598
				Scatter(ZeroCoords(), true, true);
			}
		}

		// A guard that left the map from inside the playfield is gone.
		if (GetCurrentMission() == Mission::Guard) {
			CoordStruct const where = Location;
			if (!map.CoordinatesLegal(where) && IsInPlayfield) { // 0x568350; +0x3D5
				if (Team != nullptr) { // +0x5D4
					Team->IsLeavingMap = true; // +0x82
				}
				Stun(); // slot 232
				UnInit();
				return;
			}
		}

		vt_entry_48C(false, false, false, nullptr);     // slot 291
		UpdateSight(false, false, false, nullptr, 0);   // slot 290
		CoordStruct where = Location;
		map.RevealArea3(&where, 0, LastSightRange + 3, false); // 0x567DA0; +0x260
		if (!Unloading && ReadyToNextMission()) { // +0x6D1; slot 128
			NextMission();
		}

		// A harvester (weeder) leaving its refinery (waste facility) lets
		// go of it.
		for (int pass = 0; pass < 2; ++pass) {
			bool const kind = pass == 0 ? Type->Harvester : Type->Weeder;
			if (!kind || GetCurrentMission() == Mission::Unload || CurrentMission == Mission::Enter // +0xAC
				|| QueuedMission == Mission::Enter || Unloading) { // +0xB4
				continue;
			}
			TechnoClass * const dock = GetNthLink(0);
			if (dock != nullptr && dock->WhatAmI() == AbstractType::Building) { // the IRTTITypeInfo interface's slot 3
				BuildingTypeClass const * const dockType = static_cast<BuildingClass *>(dock)->Type;
				if (pass == 0 ? dockType->Refinery : dockType->Weeder) { // +0x16BB; +0x16BC
					SendToFirstLink(RadioCommand::NotifyUnlink);
				}
			}
		}

		// Nowhere to go and no path: the rearm timer starts for a quarter
		// of the first weapon's rate (the Clock word gets a stale stack
		// word, carrying no data).
		if (Destination == nullptr && PathDirections[0] == -1 && !Type->MobileFire) { // +0x5E0; +0x6AE
			int const rof = GetROF(1); // slot 198
			RearmTimer.StartTime = Unsorted::CurrentFrame; // +0x2EC
			RearmTimer.TimeLeft = rof / 4;
		}

		// Standing still where the vehicle may not stand (the locomotor's
		// answer 7, YRpp Move::No): it scatters when entering, else blows
		// up there.
		where = Location;
		CellClass * const ground = map.GetTargetCell(Point2D{where.X, where.Y});
		LandType const land = ground->Land; // +0xEC
		bool moving = false;
		if constexpr (Fixes::Enabled) {
			moving = Locomotor != nullptr && Locomotor->Is_Moving(); // FIX UnitPositionNoLocomotor (as above)
		} else {
			if (Locomotor == nullptr) {
				ComSupport::Issue_Error(ComSupport::PointerError); // 0x7DC720
			}
			moving = Locomotor->Is_Moving(); // ILocomotion slot 4
		}
		if (!moving && IsCellOccupied(ground, static_cast<FacingType>(-1), -1, nullptr, true) == 7 // slot 107
			&& (!OnBridge || (ground->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) == 0) // +0x140
			&& !IsSinking) { // +0x3CD
			if (CurrentMission != Mission::Enter) {
				// The animation is made even without a type (the
				// executable picks it after the allocation succeeded).
				CoordStruct const blast = Location;
				AnimTypeClass * const anim = MapClass::SelectDamageAnimation(Health, RulesClass::Instance->C4Warhead, land, blast); // +0x6C; +0xFA8; 0x48A4F0
				GameNew<AnimClass>(anim, blast, 0, 1, 0x2600u, Game::GetExplosionZAdjust(blast), false); // 0x421EA0; 0x48ACE0
				int damage = Health;
				CoordStruct coords;
				MapClass::FlashbangWarheadAt(damage, RulesClass::Instance->C4Warhead, *GetCoords(&coords), false, 0); // 0x48A620
				ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, true, false, nullptr); // slot 91
				return;
			}
			Scatter(ZeroCoords(), true, true);
		}
	}

	// A crusher (type or ability 17) in a cell with a crushable overlay
	// (or a wall, for a MovementZone 12 vehicle) crushes it.
	CellClass * const cell = map.GetCellAt(myCell);
	if ((Type->Crusher || HasAbility(17)) && cell->OverlayTypeIndex != -1) { // +0xD28; 0x70D0D0; +0x44
		OverlayTypeClass * const overlay = OverlayTypeClass::ArrayItems[cell->OverlayTypeIndex]; // 0xA83D84
		if (overlay->Crushable || (overlay->Wall && Type->MovementZone == 12)) { // +0x22D; +0x2A8; +0x5B4
			CoordStruct coords;
			VocClass::PlayAt(overlay->CrushSound, *GetCoords(&coords), nullptr); // +0x1F0
			cell->DamageWall(-1); // 0x480CB0
			IsCrushingSomething = false; // +0x6B5
			// LIBRARY Delta4 CrushOverlayExtraForwardTilt= (Phobos 0.4).
			RockingForwardsPerFrame = FPU::Chop_To_Float(FPU::Chop_Add(static_cast<double>(RockingForwardsPerFrame),
				static_cast<double>(Library::Points ? Library::Delta4::Crush_Overlay_Tilt(this) : 0.02f))); // +0x334; 0x7F4E38
		}
	}
	TryCrushCell(*GetMapCoords(&buffer), false); // slots 110, 333
	if (IsAlive) {
		FootClass::UpdatePosition(how);
	}
}
