#include "infantry/infantryclass.h"

#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "library/alpha2.h"
#include "library/beta4.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma10.h"
#include "library/gamma11.h"
#include "library/gamma2.h"
#include "library/gamma4.h"
#include "library/gamma5.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/randomizer.h"
#include "session/sessionclass.h"
#include "trigger/tagclass.h"
#include "types/technotypeclass.h"

namespace {

// The zero position (this file's copy at 0xA8F200).
CoordStruct ZeroCoords()
{
	return CoordStruct{InitialValues::g_a8f200, InitialValues::g_a8f204, InitialValues::g_a8f208};
}

// `object`'s tag, when it has one, hears `event` from `by` with the zero
// cell (0xA8F1E0), not forced and without a source.
void RaiseTag(ObjectClass * object, int event, ObjectClass * by)
{
	if (object->AttachedTag != nullptr) { // +0x34
		object->AttachedTag->RaiseEvent(event, by, CellStruct{InitialValues::g_a8f1e0, InitialValues::g_a8f1e2},
			false, nullptr); // 0x6E53A0
	}
}

// One of `sounds` (a type's sound list) drawn at random, played at
// `where`: Random() taken unsigned modulo the count (xor edx; div).
void PlayRandomOf(DynamicVectorClass<int> const & sounds, CoordStruct const & where)
{
	unsigned const draw = static_cast<unsigned>(Randomizer::Global.Random()); // 0x886B88; 0x65C780
	VocClass::PlayAt(sounds.Items[draw % static_cast<unsigned>(sounds.Count)], where, nullptr); // 0x7509E0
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

} // namespace

// gamemd 0x519630 InfantryClass::UpdatePosition(int)
void InfantryClass::UpdatePosition(int how)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	CoordStruct buffer;
	CellStruct here;
	CellStruct there;
	CoordStruct const start = Location; // +0x9C
	CellClass * const cell = map.GetTargetCell(Point2D{start.X, start.Y}); // 0x565730
	if (how != 2) {
		if (IsAlive) { // +0x90
			FootClass::UpdatePosition(how); // 0x4D85D0
		}
		return;
	}

	// Leaves `building`: no destination, scattered from its coordinates.
	auto leave = [&](BuildingClass * building) {
		SetDestination(nullptr, true);                     // slot 288
		Scatter(*building->GetCoords(&buffer), true, true); // slots 18, 93
	};
	// The end of the building branches: the soldier's tag hears 0x30 and
	// the soldier is gone.
	auto gone = [&]() {
		RaiseTag(this, 0x30, this);
		UnInit(); // slot 62
	};

	// Sent to garrison or storm the building it now stands in.
	if (GetCurrentMission() == Mission::Capture // slot 97
		&& (Type->Assaulter || Type->Occupier)  // +0x6C0; +0xEB5, +0xEB4
		&& Destination != nullptr && Destination->WhatAmI() == AbstractType::Building) { // +0x5A4; slot 11
		auto * const building = static_cast<BuildingClass *>(Destination);
		if (building == cell->GetBuilding()) { // 0x47C520
			if (!building->CanBeOccupiedBy(this)) { // 0x457CE0
				leave(building);
				return;
			}
			RaiseTag(building, 1, this);
			OccupyBuilding(building); // 0x522910
			return;
		}
	}

	// Eaten by the building it stands in (a grinder, a bio reactor ...).
	if (GetCurrentMission() == Mission::Eaten) {
		auto * const building = static_cast<BuildingClass *>(cell->GetBuilding());
		if (building != nullptr && (building == Destination || building == Target)) { // +0x2B4
			RaiseTag(building, 1, this);
			TechnoTypeClass * const type = GetTechnoType(); // slot 33
			// LIBRARY Delta4 Grinding.PlayDieSound=no (Phobos 0.4): neither.
			if (type->VoiceDie.Count > 0 && Owner->IsControlledByCurrentPlayer() // +0x4BC (Count +0x4CC); +0x21C; 0x50B6F0
				&& !(Library::Points && Library::Delta4::Grinder_Silent(building))) {
				CoordStruct const where = Location;
				PlayRandomOf(type->VoiceDie, where);
			}
			if (type->DieSound.Count > 0 // +0x510 (Count +0x520)
				&& !(Library::Points && Library::Delta4::Grinder_Silent(building))) {
				CoordStruct const where = Location;
				PlayRandomOf(type->DieSound, where);
			}
			if constexpr (Library::Points) {
				// LIBRARY Delta3 Grinding.DisplayRefund= (Phobos 0.3).
				Library::Delta3::Grind_Start(building);
			}
			int const refund = GetRefund(); // slot 175
			building->Owner->GiveMoney(refund); // 0x4F9950
			RaiseTag(this, 0x30, this);
			if (building->Type->Grinding) { // +0x520; +0x16AD
				// LIBRARY Delta3 Grinding.Sound= (Phobos 0.3); Delta4 the
				// grinder's own EnterGrinderSound= (Phobos 0.4).
				VocClass::PlayAt(Library::Points
						? Library::Delta3::Grinder_Sound(building->Type,
							Library::Delta4::Own_Sound(building->Type->EnterGrinderSound, RulesClass::Instance->EnterGrinderSound))
						: RulesClass::Instance->EnterGrinderSound,
					*GetCoords(&buffer), nullptr); // 0x8871E0 +0x268; slot 18
				if (building->Anims[static_cast<int>(BuildingAnimSlot::Active)] != nullptr) { // +0x568
					building->DestroyNthAnim(BuildingAnimSlot::Active); // 0x451E40
					// fcompl + C0|C3: at or below the yellow fraction.
					bool const damaged = building->GetHealthPercentage() <= RulesClass::Instance->ConditionYellow; // 0x5F5C60; +0x1700
					building->PlayAnimOfSlot(BuildingAnimSlot::Special, damaged, false, 0); // 0x451750
				}
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 ReverseEngineersVictims (Ares 0.2).
				Library::Gamma2::Reverse_Engineer(building, this);
				// LIBRARY Delta3 Grinding.Weapon=, .DisplayRefund= (Phobos 0.3).
				Library::Delta3::Grinded(building, this);
			}
			UnInit();
			return;
		}
	}

	Mission const now = GetCurrentMission();
	if (now == Mission::Capture || now == Mission::Area_Guard || now == Mission::Patrol) {
		// A strange building (slot 32: a building that is a vehicle) as the
		// destination: hijacked once the soldier stands in its cell.
		bool hijackable = false;
		if (Destination != nullptr && (Destination->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) { // +0x14
			hijackable = static_cast<ObjectClass *>(Destination)->IsStrange() // slot 32
				&& Destination != nullptr && Destination->WhatAmI() == AbstractType::Building;
		}
		if (hijackable) {
			auto * const building = static_cast<BuildingClass *>(Destination);
			CellStruct const & at = *building->GetMapCoords(&there); // slot 110
			if (SameCell(*GetMapCoords(&here), at)) {
				RaiseTag(building, 1, this);
				building->Disappear(false);                         // slot 55
				building->SetOwningHouse(Owner, true);              // slot 245
				building->HijackerInfantryType = Type->ArrayIndex;  // +0x338; +0xDF8
				building->GotHijacked();                            // slot 184
				if (AttachedTag != nullptr && AttachedTag->ShouldReplace()) { // 0x6E57C0
					building->AttachTrigger(AttachedTag);           // 0x5F5B50
				}
				gone();
				return;
			}
			// The executable raises a COM error (0x7DC720, E_POINTER)
			// without a locomotor (+0x674).
			// FIX InfantryNullLocomotor, its destination counts as the zero
			// position.
			CoordStruct const heading = (Fixes::Enabled && Locomotor == nullptr) ? ZeroCoords() : Locomotor->Destination(); // ILocomotion slot 5
			CoordStruct const zero = ZeroCoords();
			if ((heading.X == zero.X && heading.Y == zero.Y && heading.Z == zero.Z)
				|| SameCell(*GetMapCoords(&here), CellOf(heading))) {
				SetDestination(Destination, true);
				return;
			}
		}

		auto * const building = static_cast<BuildingClass *>(cell->GetBuilding());
		if (building != nullptr && (building == Destination || building == Target)) {
			RaiseTag(building, 1, this);
			if (Type->Engineer) { // +0xEC3
				if (building->WhatAmI() == AbstractType::Building && building->Type->BridgeRepairHut) { // +0x16B6
					if (Owner->IsControlledByCurrentPlayer()
						&& RadarEventClass::Create(14, *GetMapCoords(&here))) { // 0x65FA70
						VoxClass::Play("EVA_BridgeRepaired", -1, -1); // 0x825538; 0x752700
					}
					if (RulesClass::Instance->RepairBridgeSound != -1) { // +0x248
						CoordStruct const where = building->Location;
						VocClass::PlayAt(RulesClass::Instance->RepairBridgeSound, where, nullptr);
					}
					// A wooden bridge when a cell of the 5 x 5 around has a
					// tile of the wooden bridge set (0xABAD1C, 16 tiles) or an
					// overlay 0x4A..0x65. The original looks the cell up twice
					// per step (once for the tile, once for the overlay).
					bool wood = false;
					for (int dy = -2; dy < 3; ++dy) {
						for (int dx = -2; dx < 3; ++dx) {
							CellStruct const & mine = *GetMapCoords(&here);
							CellStruct const near{static_cast<short>(mine.X + dx), static_cast<short>(mine.Y + dy)};
							CellClass const * const neighbour = map.GetCellAt(near); // 0x5657A0
							int const tile = neighbour->IsoTileTypeIndex; // +0x38
							int const overlay = neighbour->OverlayTypeIndex; // +0x44
							if ((tile >= IsometricTileTypeClass::WoodBridgeSet && tile < IsometricTileTypeClass::WoodBridgeSet + 16)
								|| (overlay >= 0x4A && overlay <= 0x65)) {
								wood = true;
							}
						}
					}
					if constexpr (Library::Points) {
						// LIBRARY Alpha2 TrainBridgeSet (1.05): a rail bridge
						// near (and no concrete one) is mended as a concrete
						// one.
						Library::Alpha2::Push_Rail_Work(!wood && Library::Alpha2::Rail_Bridge_Near(*GetMapCoords(&here)));
					}
					if (wood) {
						map.RepairWoodBridgeAt(*GetMapCoords(&here)); // 0x570050
					} else {
						map.RepairConcreteBridgeAt(*GetMapCoords(&here)); // 0x573540
					}
					if constexpr (Library::Points) {
						Library::Alpha2::Pop_Rail_Work();
					}
					for (int i = InfantryClass::Array.Count - 1; i >= 0; --i) { // 0xA83DE8 (Count 0xA83DF8)
						InfantryClass::Array.Items[i]->PointerExpired(building, false); // slot 10
					}
					building->GotHijacked();
				} else if (!Owner->IsAlliedWith(building) // 0x4F9A90
					&& !(building->Owner->Type->MultiplayPassive && building->Type->CanBeOccupied // +0x34; +0x1A6; +0x157B
						&& !(Library::Points && Library::Beta4::Neutral_Locked(building)))) {
					// LIBRARY Beta6 (NPSE 2.0): a neutral one with a TechLevel
					// is an enemy's (the test above).
					bool capturable = false;
					if (building->WhatAmI() == AbstractType::Building) {
						capturable = building->Type->Capturable; // +0x1572
					}
					bool own = false;  // Gamma 2's Multi Engineer in place of gamemd's
					bool hurt = false; // the building damaged, not captured
					if constexpr (Library::Points) {
						// LIBRARY Gamma2 Multi Engineer (Ares 0.2): above
						// EngineerCaptureLevel= the building is damaged.
						own = Library::Gamma2::In_Series();
						hurt = capturable && Library::Gamma2::Engineer_Enter(this, building);
					}
					if (hurt) {
						// Damaged; the engineer is used up below.
					} else if (!own && SessionClass::Instance.GameMode != 0 && SessionClass::Instance.Config.MultiEngineer // 0xA8B238; 0xA8B26C
						&& building->GetHealthPercentage() > RulesClass::Instance->ConditionRed) { // +0x1708
						// The building is hurt toward half the red fraction:
						// Health less Strength x ConditionRed / 2, but no more
						// than Strength x (1 - ConditionRed / 2) / 2 (0x7E1718
						// is 1.0, 0x7E1738 is 0.5).
						double const red = RulesClass::Instance->ConditionRed;
						double const strength = static_cast<double>(building->GetTechnoType()->Strength); // +0xA0
						int const cut = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(strength, red), 0.5)); // 0x7C5F00
						double const left = static_cast<double>(building->Health - cut); // +0x6C
						double const most = FPU::Chop_Multiply(strength,
							FPU::Chop_Multiply(FPU::Chop_Subtract(1.0, FPU::Chop_Multiply(red, 0.5)), 0.5));
						int damage = FPU::Ftol(most < left ? most : left);
						building->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, this, true, false, nullptr); // slot 91; +0xFA8
					} else if (capturable) {
						if (building->CurrentMission == Mission::Selling || building->IsBeingWarpedOut()) { // +0xAC; slot 117
							leave(building);
							return;
						}
						RaiseTag(building, 1, this);
						building->Owner->HasBeenThieved = true; // +0x244
						if (AttachedTag != nullptr && AttachedTag->ShouldReplace()) {
							building->AttachTrigger(AttachedTag);
						}
						if constexpr (Library::Points) {
							// LIBRARY Delta4 (Phobos 0.4): freed from its mind
							// controller first.
							Library::Delta4::Free_Captured(building);
							// LIBRARY Beta4 fix 68 (NPatch Extended): the same.
							Library::Beta4::Free_Captured(building);
						}
						building->SetOwningHouse(Owner, true);
						building->HijackerInfantryType = Type->ArrayIndex;
						building->GotHijacked();
					}
				} else {
					bool rubble = false;
					if constexpr (Library::Points) {
						// LIBRARY Gamma2 Advanced Rubble (Ares 0.2): rubble
						// at full health is rebuilt all the same.
						rubble = Library::Gamma1::Rubble_Repairable(building);
					}
					// LIBRARY Gamma11 EngineerRepairable= (Ares 2.0).
					if ((Library::Points ? building->Health == building->GetTechnoType()->Strength
											   || !Library::Gamma11::Engineer_Repairable(building->Type)
										 : building->Health == building->GetTechnoType()->Strength)
						&& !rubble) {
						leave(building);
						return;
					}
					if constexpr (Library::Points) {
						// LIBRARY Gamma1 Rubble.Intact= (Ares 0.1): rubble is
						// rebuilt and the engineer stays out.
						if (BuildingClass * const rebuilt = Library::Gamma1::Rebuild_Rubble(building)) {
							leave(rebuilt);
							// Gamma6 Rubble.Intact.Remove= (Ares 0.8): then
							// the rubble goes.
							Library::Gamma1::Finish_Rubble(rebuilt);
							return;
						}
						// LIBRARY Delta6 EngineerRepairAmount= (Phobos 0.5).
						Library::Delta6::Engineer_Repair(building, this);
					}
					building->OnFinishRepair(); // slot 259
				}
			} else if (Type->Agent) { // +0xEC4
				if constexpr (Library::Points) {
					// LIBRARY Gamma4 spying on allied buildings (Ares 0.4):
					// the spy comes out.
					if (Library::Gamma4::Infiltration_Refused(building, Owner)) {
						leave(building);
						return;
					}
				}
				building->Infiltrate(Owner); // 0x4571E0
			} else {
				if constexpr (Library::Points) {
					// LIBRARY Gamma7 Saboteur= (Ares 0.A): the building is
					// sabotaged and the saboteur is gone.
					if (Library::Gamma7::Sabotage(this, building)) {
						gone();
						return;
					}
				}
				leave(building);
				return;
			}
			gone();
			return;
		}
		if (Destination == nullptr) {
			if (CurrentMission != Mission::Area_Guard) { // +0xAC
				EnterIdleMode(false, true); // slot 289
			}
			CoordStruct const where = Location;
			if (map.GetTargetCell(Point2D{where.X, where.Y})->GetBuilding() != nullptr) {
				Scatter(ZeroCoords(), true, false);
			}
		}
	}

	// What stands in the soldier's cell: a vehicle thief looks for a unit,
	// an aircraft, a building; anyone else the other way round (on the
	// bridge when the soldier is, +0x8C).
	ObjectClass * inside;
	if (Type->VehicleThief) { // +0xEC6
		inside = GetCell()->GetUnit(OnBridge); // slot 111; 0x47EBA0
		if (inside == nullptr) {
			inside = GetCell()->GetAircraft(OnBridge); // 0x47EBF0
			if (inside == nullptr) {
				inside = GetCell()->GetBuilding();
			}
		}
	} else {
		inside = GetCell()->GetBuilding();
		if (inside == nullptr) {
			inside = GetCell()->GetAircraft(OnBridge);
			if (inside == nullptr) {
				inside = GetCell()->GetUnit(OnBridge);
			}
		}
	}
	// The same in a destination cell, always on the bridge.
	ObjectClass * atDestination = nullptr;
	if (Destination != nullptr && Destination->WhatAmI() == AbstractType::Cell) {
		CoordStruct const & where = *Destination->GetCoords(&buffer); // slot 18
		CellClass * const target = map.GetTargetCell(Point2D{where.X, where.Y});
		if (Type->VehicleThief) {
			atDestination = target->GetUnit(true);
			if (atDestination == nullptr) {
				atDestination = target->GetAircraft(true);
				if (atDestination == nullptr) {
					atDestination = target->GetBuilding();
				}
			}
		} else {
			atDestination = target->GetBuilding();
			if (atDestination == nullptr) {
				atDestination = target->GetAircraft(true);
				if (atDestination == nullptr) {
					atDestination = target->GetUnit(true);
				}
			}
		}
	}

	if (GetCurrentMission() == Mission::Enter && inside != nullptr
		&& (Destination == inside || Target == inside || (atDestination != nullptr && inside == atDestination))) {
		RaiseTag(inside, 1, this);
		auto * const techno = static_cast<TechnoClass *>(inside);
		if (inside->WhatAmI() == AbstractType::Building) {
			auto * const building = static_cast<BuildingClass *>(inside);
			if (building == GetCell()->GetBuilding()
				&& SendToFirstLink(RadioCommand::RequestCompleteEnter) == RadioCommand::AnswerPositive) { // slot 157
				MissionAccumulateTime = 0; // +0xC4
				SetGattlingValue(0);       // 0x70DE00
				SetCurrentWeaponStage(0);  // 0x70DDD0
				if (MindControlledBy != nullptr && MindControlledBy->CaptureManager != nullptr) { // +0x2C0; +0x2BC
					MindControlledBy->CaptureManager->FreeUnit(this); // 0x471FF0
				}
				if (building->Type->InfantryAbsorb) { // +0x16AF
					// LIBRARY Delta4 its own EnterBioReactorSound= (Phobos 0.4).
					VocClass::PlayAt(Library::Points
							? Library::Delta4::Own_Sound(building->Type->EnterBioReactorSound,
								RulesClass::Instance->EnterBioReactorSound)
							: RulesClass::Instance->EnterBioReactorSound,
						*GetCoords(&buffer), nullptr); // +0x270
					Absorbed = true; // +0x439
				}
				Limbo(); // slot 53
				if (building->IsAbsorbAllowed() && CountedAsOwnedSpecial) { // 0x4598A0; +0x438
					--Owner->OwnedInfantry; // +0x2F4
					CountedAsOwnedSpecial = false;
				}
				// LIBRARY Gamma10 (Ares 0.E): no link kept with a tunnel
				// entrance, as with an absorber.
				if (!(Library::Points ? (building->Type->InfantryAbsorb || Library::Gamma10::Is_Tunnel(building))
						: building->Type->InfantryAbsorb)) {
					SendCommand(RadioCommand::RequestLink, building); // slot 158
				} else if (building->Type->ExtraPowerBonus > 0) { // +0xEE8
					building->Owner->RecheckPower = true; // +0x5778
				}
				building->Passengers.AddPassenger(this); // +0x114; 0x4733A0
				if constexpr (Library::Points) {
					Library::Gamma10::Tunnel_Entered(building); // LIBRARY Gamma10: the entrance's sound
				}
				AbortMotion(); // 0x4DF0D0
				return;
			}
		} else if (SameCell(*GetMapCoords(&here), *inside->GetMapCoords(&there)) && inside == Destination) {
			if (SendCommand(RadioCommand::QueryCanEnter, techno) == RadioCommand::AnswerPositive) {
				SetArchiveTarget(nullptr); // 0x70C610
				if constexpr (Library::Points) {
					// LIBRARY Delta4 (Phobos 0.4): off the deck's list first.
					Library::Delta4::Leave_Deck(this);
				}
				OnBridge = false;
				MissionAccumulateTime = 0;
				SetGattlingValue(0);
				SetCurrentWeaponStage(0);
				if (MindControlledBy != nullptr && MindControlledBy->CaptureManager != nullptr) {
					MindControlledBy->CaptureManager->FreeUnit(this);
				}
				Limbo();
				if (techno->GetTechnoType()->OpenTopped) { // +0x5E4
					techno->EnteredOpenTopped(this); // 0x710470
				}
				Transporter = techno; // +0x11C
				// Slot 229: FootClass's body for every class a cell lists as
				// a unit or an aircraft.
				techno->AddPassenger(this); // slot 229
				Undiscover(); // slot 71
				return;
			}
			SetDestination(nullptr, true);
			QueueMission(Mission::Guard, false); // slot 122
			Scatter(ZeroCoords(), true, true);
			return;
		}
	}

	// LIBRARY Gamma5 C4 veteran ability (Ares 0.5): the veteran or elite
	// ability's C4 as well.
	if (GetCurrentMission() == Mission::Sabotage
		&& (Type->C4 || (Library::Points && Library::Gamma5::C4_Ability(this)))) { // +0xEC2
		auto * const building = static_cast<BuildingClass *>(cell->GetBuilding());
		if (building != nullptr && building == Destination) {
			RaiseTag(building, 1, this);
			if (building->GetCurrentMission() != Mission::Selling && !building->IsIronCurtained()) { // slot 88
				if (building->C4Applied) { // +0x6DF
					SetDestination(nullptr, true);
					int const rate = GetROF(1); // slot 198
					RearmTimer.StartTime = Unsorted::CurrentFrame; // +0x2EC; 0xA8ED84
					// RearmTimer.Clock gets an uninitialized stack word in
					// the original; it carries no data and is left as it is.
					RearmTimer.TimeLeft = rate;
					Scatter(*building->GetCoords(&buffer), true, true);
					return;
				}
				building->C4Applied = true;
				double const delay = RulesClass::Instance->C4Delay; // +0x1750, in minutes
				building->Flash(FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(delay, 900.0), 0.5))); // slot 82; 0x7E27F8, 0x7E1738
				int const fuse = FPU::Ftol(FPU::Chop_Multiply(delay, 900.0));
				building->C4AppliedBy = this;                         // +0x540
				building->C4Timer.StartTime = Unsorted::CurrentFrame; // +0x528 (Clock: the stack word again, left)
				building->C4Timer.TimeLeft = fuse;
			}
			AbortMotion();
			Uncloak(false); // slot 279
			int const rate = GetROF(1);
			RearmTimer.StartTime = Unsorted::CurrentFrame;
			RearmTimer.TimeLeft = rate;
			Scatter(*building->GetCoords(&buffer), true, true);
			return;
		}
		CoordStruct const & mine = *GetCoords(&buffer);
		if (map.GetTargetCell(Point2D{mine.X, mine.Y}) == Destination) {
			// A charge on the cell it stands in (a bridge): BridgeStrength
			// damage with the C4 warhead there, the first credited to the
			// soldier.
			CoordStruct where = Location;
			MapClass::DamageArea(where, RulesClass::Instance->BridgeStrength, this, RulesClass::Instance->C4Warhead, true, nullptr); // 0x489280; +0x1740
			StopMoving(); // slot 320
			DirStruct const facing = PrimaryFacing.Current(); // +0x388; 0x4C93D0
			unsigned const face = ((static_cast<unsigned>(facing.Raw) >> 12) + 1) >> 1 & 7;
			CoordStruct const away{Location.X + Unsorted::AdjacentCoord[face].X, Location.Y + Unsorted::AdjacentCoord[face].Y,
				Location.Z}; // 0x89F6D8
			Scatter(away, true, true);
			QueueMission(Mission::Move, false);
			bool down = Destination == nullptr;
			if (!down) {
				CoordStruct const & goal = *Destination->GetCoords(&buffer); // slot 18
				down = map.GetTargetCell(Point2D{goal.X, goal.Y})->Land == LandType::Water; // +0xEC
			}
			if (down) {
				Mark(MarkType::Down); // slot 73
			}
			where = Location;
			MapClass::DamageArea(where, RulesClass::Instance->BridgeStrength, nullptr, RulesClass::Instance->C4Warhead, true, nullptr);
			where = Location;
			MapClass::DamageArea(where, RulesClass::Instance->BridgeStrength, nullptr, RulesClass::Instance->C4Warhead, true, nullptr);
			if (!IsAlive) {
				return;
			}
			Mark(MarkType::Down);
		}
	}

	if (IsTether) { // +0x418
		SendToFirstLink(RadioCommand::NotifyUnloaded);
		if (Type->VoiceComment.Count > 1) { // +0xE88 (Count +0xE98)
			CoordStruct const where = Location;
			VocClass::PlayAt(Type->VoiceComment.Items[1], where, nullptr);
		}
		// Every outer sub-cell taken (bits 2..4): the content scatters.
		if (OnBridge) {
			if ((cell->AltOccupationFlags & 0x1C) == 0x1C) { // +0x128
				cell->ScatterContent(ZeroCoords(), true, true, true); // 0x481670
			}
		} else if ((cell->OccupationFlags & 0x1C) == 0x1C) { // +0x124
			cell->ScatterContent(ZeroCoords(), true, true, false);
		}
	}

	if (QueuedMission == Mission::None && Destination == nullptr && Target == nullptr // +0xB4
		&& !HasAnyLink()) { // 0x65AE30
		EnterIdleMode(false, true);
	}
	NextMission();                                  // slot 123
	vt_entry_48C(false, false, false, nullptr);     // slot 291
	UpdateSight(false, false, false, nullptr, 0);   // slot 290
	CoordStruct where = Location;
	map.RevealArea3(&where, 0, LastSightRange + 3, false); // 0x567DA0; +0x260
	where = Location;
	CellClass * const ground = map.GetTargetCell(Point2D{where.X, where.Y});
	LandType const land = ground->Land;
	// The executable raises a COM error (E_POINTER) without a locomotor.
	// FIX InfantryNullLocomotor, it counts as not moving.
	bool const moving = (!Fixes::Enabled || Locomotor != nullptr) && Locomotor->Is_Moving(); // ILocomotion slot 4
	// LIBRARY Delta4 (Phobos 0.4): not one whose SpeedType moves there.
	if (!moving && !Type->C4 && !HasAbility(14) && (land == LandType::Rock || land == LandType::Water) // 0x70D0D0
		&& (!OnBridge || (ground->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) == 0) // +0x140
		&& !(Library::Points && Library::Delta4::May_Stand(this, static_cast<int>(land)))) {
		// Standing still where a soldier cannot stand: it dies there.
		int damage = Health; // +0x6C
		ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, true, false, nullptr); // slot 91
		return;
	}
	if (IsAlive) {
		FootClass::UpdatePosition(how);
	}
}

// gamemd 0x522910 InfantryClass::OccupyBuilding(BuildingClass *) (?)
void InfantryClass::OccupyBuilding(BuildingClass * building)
{
	if (!Type->Occupier) { // +0x6C0; +0xEB4
		if (!Type->Assaulter) { // +0xEB5
			return;
		}
		building->KillOccupants(this); // 0x4585C0
		SetDestination(nullptr, true);  // slot 288
		CoordStruct buffer;
		Scatter(*building->GetCoords(&buffer), true, true); // slots 18, 93
		return;
	}
	Limbo(); // slot 53
	building->Occupants.AddItem(this); // +0x684; DynamicVectorClass::AddItem inlined
	building->UpdateThreatInCell(building->GetCell()); // slot 111; 0x70F6E0
	if (building->Occupants.Count == 1) { // +0x694
		building->Mark(MarkType::Change); // slot 73
		if (Owner->IsControlledByCurrentPlayer()) { // +0x21C; 0x50B6F0
			VoxClass::Play("EVA_StructureGarrisoned", -1, -1); // 0x8255B0; 0x752700
			CoordStruct buffer;
			VocClass::PlayAt(RulesClass::Instance->BuildingGarrisonedSound, *GetCoords(&buffer), nullptr); // +0x1BC; 0x7509E0
		}
	}
	if (Owner->IsHumanPlayer) { // +0x1EC
		ShouldGarrisonStructure = false; // +0x691
		ShouldEnterOccupiable = false;   // +0x690
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Bunker.Raidable= (Ares 0.1): a raided building
		// changes hands.
		Library::Gamma1::Raid(building, this);
	}
}
