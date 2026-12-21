// BuildingClass: the mission slots (wave 18, lower range).

#include "building/buildingclass.h"

#include "audio/vocclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma10.h"
#include "library/gamma12.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/comerror.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "saveload/classids.h"
#include "scenario/scenarioclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "types/technotypeclass.h"

namespace {

// Frames from minutes of 900 frames (0x7E27F8), truncated (_ftol).
int Frames(double minutes)
{
	return FPU::Ftol(FPU::Chop_Multiply(minutes, 900.0));
}

// 0 to 2 from the scenario's random numbers (0xA8B230, +0x218; 0x65C7E0).
int Jitter()
{
	return ScenarioClass::Instance->Random.RandomRanged(0, 2);
}

// The distance between two coordinates in leptons: the root (0x4CAC40) of
// the squares' sum, truncated (_ftol). The squares and their sum are
// exact in a double for map coordinates.
int Distance(CoordStruct const & from, CoordStruct const & to)
{
	double const x = static_cast<double>(to.X - from.X);
	double const y = static_cast<double>(to.Y - from.Y);
	double const z = static_cast<double>(to.Z - from.Z);
	return FPU::Ftol(Math::sqrt(x * x + z * z + y * y));
}

// The track a vehicle drives out of a weapons factory on.
int const FactoryExitTrack = 0x42;

// Whether `result` is a failure the COM support's holders raise: any but
// E_NOINTERFACE (0x80004002), compared as the 32-bit HRESULT.
bool RaisedFailure(long result)
{
	return static_cast<int>(result) < 0 && static_cast<unsigned>(result) != 0x80004002u;
}

// A locomotor's IPiggyback, or null (the executable's smart-pointer
// assignment: QueryInterface with 0x819088 through 0x45A050; a failure
// stores null).
IPiggyback * PiggybackOf(ILocomotion * locomotor)
{
	void * found = nullptr;
	long const result = locomotor->QueryInterface(LocomotionClass::IID_IPiggyback, &found); // slot 0
	// The original raises a COM error (0x7DC720) for a failure other than
	// E_NOINTERFACE (0x80004002); no locomotor of the game fails so.
	return static_cast<int>(result) < 0 ? nullptr : static_cast<IPiggyback *>(found);
}

// The centre of `cell` in leptons, on the ground.
CoordStruct CellCentre(CellStruct const & cell)
{
	return CoordStruct{cell.X * 256 + 0x80, cell.Y * 256 + 0x80, 0};
}

// `cell` moved by `offset`, word by word (16-bit sums).
CellStruct Moved(CellStruct const & cell, CellStruct const & offset)
{
	return CellStruct{static_cast<short>(cell.X + offset.X), static_cast<short>(cell.Y + offset.Y)};
}

} // namespace

// gamemd 0x4496B0 BuildingClass::Mission_Guard()
int BuildingClass::Mission_Guard()
{
	if (GetTechnoType()->IsGattling) { // slot 33; +0xCD5
		GattlingRateDown(MissionAccumulateTime); // 0x70E000; +0xC4
		MissionAccumulateTime = 0;
	}

	if (IsArmed()) { // slot 171
		IsReadyToCommence = true; // +0x6DD
		BuildingTypeClass const * const type = Type; // +0x520
		bool wait = type->EMPulseCannon; // +0x16C3: fires only when told to
		if (!wait) {
			// A superweapon building waits, unless the weapon needs an
			// auxiliary building the owner has none of: then it guards like
			// any armed building. Quirk: the weapon's type is read through
			// SuperClass::Array (0xA83CBC) at the type's index, the first
			// house's instance.
			int const weapon = type->SuperWeapon; // +0x16F0
			bool lacksAux = false;
			if (weapon != -1) {
				BuildingTypeClass const * const aux = SuperClass::Array.Items[weapon]->Type->AuxBuilding; // +0x28, +0xC8
				lacksAux = aux != nullptr && Owner->ActiveBuildingTypes.GetItemCount(aux->ArrayIndex) == 0; // +0x21C, +0x5550; 0x49FAE0; +0xDF8
			}
			wait = weapon != -1 && !lacksAux;
		}
		if (!wait && type->CanBeOccupied && GetOccupantCount() <= 0) { // +0x157B; slot 258
			wait = true; // an empty garrison
		}
		if (!wait && Target != nullptr) { // +0x2B4
			QueueMission(Mission::Attack, false); // slot 122
			NextMission();                         // slot 123
			return 1;
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta6 BuildingGuardRetryDelay=, GuardRetryDelay=
			// (Phobos 0.5).
			int delay = 0;
			if (Library::Delta6::Guard_Retry_Delay(type, &delay)) {
				return delay;
			}
		}
		return Frames(GetMissionControl()->AARate) + Jitter(); // 0x5B3A00; +0x18
	}

	BuildingTypeClass const * type = Type;
	if (type->HasStupidGuardMode) { // +0x16B5
		return 100;
	}
	switch (MissionStatus) { // +0xBC
	case 0:
		BeginMode(1); // 0x447780: the idle state
		MissionStatus = 1;
		break;
	case 1:
		if (type->UnitRepair || type->UnitReload || type->Bunker) { // +0x16A9, +0x16AA, +0x16AB
			// A linked techno entering that is within 64 leptons and moving
			// is to be repaired.
			for (int i = 0; i < RadioLinks.Capacity; ++i) { // +0xE8
				TechnoClass * const link = GetNthLink(i); // 0x65AD30
				if (link == nullptr || (link->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) { // +0x14
					continue;
				}
				if (link->GetCurrentMission() != Mission::Enter) { // slot 97
					continue;
				}
				CoordStruct linkAt;
				CoordStruct here;
				CoordStruct const & from = *link->GetCoords(&linkAt); // slot 18
				CoordStruct const & to = *GetCoords(&here);
				if (Distance(from, to) < 0x40
					&& SendCommand(RadioCommand::QueryMoving, link) == RadioCommand::AnswerPositive) { // slot 158
					QueueMission(Mission::Repair, false);
					return 1;
				}
			}
		}
		if (Type->WeaponsFactory) { // +0x16BD
			ClearFactoryBib(); // 0x449540
		}
		break;
	default:
		break;
	}

	type = Type;
	if (type->UnitReload && HasAnyLink()) { // 0x65AE30
		// LIBRARY Delta4 (Phobos 0.4): a damaged craft sitting on it too.
		if ((SendToFirstLink(RadioCommand::QueryReadiness) != RadioCommand::AnswerPositive // slot 157
				&& SendToFirstLink(RadioCommand::QueryMoving) == RadioCommand::AnswerPositive)
			|| (Library::Points && Library::Delta4::Docked_Damaged(this))) {
			QueueMission(Mission::Repair, false);
		}
	}
	int const frames = Frames(GetMissionControl()->Rate); // +0x10
	if (Type->UnitRepair) {
		return frames + Jitter();
	}
	return frames * 3 + Jitter();
}

// gamemd 0x44D880 BuildingClass::Mission_Unload()
int BuildingClass::Mission_Unload()
{
	if (GetOccupantCount() > 0) { // slot 258
		EjectOccupants(false, false); // 0x457DE0
	}

	BuildingTypeClass const * type = Type; // +0x520
	if constexpr (Library::Points) {
		// LIBRARY Gamma10 (Ares 0.E): a tunnel entrance lets its network's
		// occupants out, as an absorber.
		Library::Gamma10::Tunnel_Gather(this);
	}
	if ((Library::Points ? (type->UnitAbsorb || type->InfantryAbsorb || Library::Gamma10::Is_Tunnel(this))
			: (type->UnitAbsorb || type->InfantryAbsorb))
		&& Passengers.NumPassengers > 0) { // +0x16AE, +0x16AF; +0x114
		// An absorber lets its first passenger out.
		FootClass * const passenger = Passengers.RemoveFirstPassenger(); // 0x473430
		if (passenger != nullptr) {
			// The eight directions, starting from the one opposite the
			// building's facing (rounded to eighths). The first pass wants
			// the cell next to the building and the one beyond it free (it
			// sends the passenger to the farther one); when it fails at the
			// last direction the second pass wants only the nearer cell, and
			// starts at the second direction (quirk: the counter is reset
			// to 0 and then stepped).
			DirStruct facing;
			facing = PrimaryFacing.Current(); // 0x4C93D0; +0x388
			unsigned short const reverse = static_cast<unsigned short>(facing.Raw + 0x7FFF);
			int const start = ((reverse >> 12) + 1) >> 1;
			bool bothFree = true;
			bool placed = false;
			CellStruct near{};
			CellStruct far{};
			for (int i = 0; i < 8; ++i) {
				int const direction = (start + i) & 7;
				CellStruct centreCell;
				GetMapCoords(&centreCell); // slot 110
				CellStruct const offset = Unsorted::AdjacentCell[direction]; // 0x89F688
				near = Moved(centreCell, offset);
				far = Moved(near, offset);
				FacingType const towards = static_cast<FacingType>(direction);
				bool const farFree = passenger->IsCellOccupied(MapClass::Instance.GetCellAt(far), towards, // slot 107; 0x5657A0
					GetCellLevel(), nullptr, true) == 0; // 0x5F5F00
				bool const nearFree = passenger->IsCellOccupied(MapClass::Instance.GetCellAt(near), towards,
					GetCellLevel(), nullptr, true) == 0;
				if (!nearFree || (bothFree && !farFree)) {
					if (bothFree && i == 7) {
						bothFree = false;
						i = 0; // stepped to 1 by the loop
					}
					continue;
				}
				// A cell with flag 0x100 is passed over (without switching
				// passes).
				if ((MapClass::Instance.GetCellAt(near)->Flags & 0x100) != 0) { // +0x140
					continue;
				}
				++Unsorted::ScenarioInit; // 0xA8E7AC: the passenger goes down without the usual checks
				CoordStruct at = CellCentre(near);
				if (passenger->WhatAmI() == AbstractType::Infantry) { // slot 11
					CoordStruct spot;
					at = *MapClass::PickInfantrySublocation(&spot, at, false); // 0x4ACA10
				} else {
					// A free cell near the nearer one for the passenger's
					// speed type; the centre of the cell it lies in.
					CellStruct const zero{0, 0};
					CellStruct found;
					MapClass::Instance.NearByLocation(found, near, passenger->GetTechnoType()->SpeedType, -1, // 0x56DC20; slot 33; +0x67C
						static_cast<MovementZone>(0), false, 1, 1, false, false, false, true, zero, false, false);
					near = found;
					CoordStruct centre;
					MapClass::Instance.GetCellAt(near)->GetCoords(&centre); // slot 18
					// CellStruct from the coordinates, toward zero (0x42D470).
					CellStruct const cell{static_cast<short>(centre.X / 256), static_cast<short>(centre.Y / 256)};
					at = CellCentre(cell);
				}
				bool const out = passenger->Unlimbo(at, static_cast<DirType>(direction << 5)); // slot 54
				--Unsorted::ScenarioInit;
				if (!out) {
					break; // put back below
				}
				if (Type->InfantryAbsorb) {
					CoordStruct here;
					// LIBRARY Delta4 its own LeaveBioReactorSound= (Phobos 0.4).
					VocClass::PlayAt(Library::Points
							? Library::Delta4::Own_Sound(Type->LeaveBioReactorSound, RulesClass::Instance->LeaveBioReactorSound)
							: RulesClass::Instance->LeaveBioReactorSound,
						*GetCoords(&here), nullptr); // 0x7509E0; 0x8871E0, +0x274
					HouseClass * const house = passenger->Owner; // +0x21C
					if (house->IsHumanPlayer) { // +0x1EC
						passenger->ShouldEnterAbsorber = false; // +0x68F
					}
					if (!passenger->CountedAsOwnedSpecial) { // +0x438
						++house->OwnedInfantry; // +0x2F4
						passenger->CountedAsOwnedSpecial = true;
					}
					passenger->Absorbed = false; // +0x439
				}
				passenger->QueueMission(Mission::Move, false); // slot 122
				passenger->SetDestination(MapClass::Instance.GetCellAt(bothFree ? far : near), true); // slot 288
				if (Type->ExtraPowerBonus > 0) { // +0xEE8
					Owner->RecheckPower = true; // +0x21C, +0x5778
				}
				if constexpr (Library::Points) {
					Library::Gamma10::Tunnel_Left(this); // LIBRARY Gamma10: the entrance's sound
				}
				placed = true;
				break;
			}
			if (!placed) {
				// Nowhere to go: back inside.
				Passengers.AddPassenger(passenger); // 0x4733A0
				passenger->Undiscover();            // slot 71
			}
		}
		return Frames(GetMissionControl()->Rate) + Jitter();
	}

	if (!type->WeaponsFactory) { // +0x16BD
		// A super gap generator switches between its two radii.
		// LIBRARY Gamma12 gap radius above 127 (Ares 3.0), here and below.
		if (type->GapGenerator
			&& (Library::Points ? Library::Gamma12::Gap_Radius(type, type->SuperGapRadiusInCells, true)
								: type->SuperGapRadiusInCells) != 0) { // +0xCD1, +0xCD3
			bool recheck = true;
			if (!GapSuperCharged) { // +0x268
				DestroyGap(); // slot 262
				GapRadius = Library::Points ? Library::Gamma12::Gap_Radius(Type, Type->SuperGapRadiusInCells, true)
											: Type->SuperGapRadiusInCells; // +0x26C (signed)
				if (IsPowerOnline()) { // slot 212
					CreateGap(); // slot 261
					GapSuperCharged = true;
					HasExtraPowerDrain = true; // +0x669
				} else {
					GapRadius = Library::Points ? Library::Gamma12::Gap_Radius(Type, Type->GapRadiusInCells, false)
												: Type->GapRadiusInCells; // +0xCD2
					CreateGap();
					recheck = false;
				}
			} else {
				DestroyGap();
				GapSuperCharged = false;
				HasExtraPowerDrain = false;
				GapRadius = Library::Points ? Library::Gamma12::Gap_Radius(Type, Type->GapRadiusInCells, false)
											: Type->GapRadiusInCells;
				CreateGap();
			}
			if (recheck) {
				Owner->RecheckPower = true; // +0x5778
			}
		}
		QueueMission(Mission::Guard, false);
		return 1;
	}

	// A weapons factory lets its vehicle out. The exit: the cell left of
	// the eleventh cell around the footprint, on the ground (none for a
	// naval yard).
	CoordStruct exit{0, 0, 0};
	if (!type->Naval) { // +0xCCE
		CellStruct const offset = type->FoundationOutside[10]; // +0xED4, +0x28
		CellStruct centreCell;
		GetMapCoords(&centreCell);
		CellStruct const door = Moved(centreCell, offset);
		exit = CoordStruct{static_cast<short>(door.X - 1) * 256 + 0x80, door.Y * 256 + 0x80, 0};
	}
	switch (MissionStatus) { // +0xBC
	case 0: {
		// The vehicle inside guards; the door opens.
		if (TechnoClass * const link = GetNthLink(0)) { // 0x65AD30
			link->QueueMission(Mission::Guard, false);
			link->NextMission(); // slot 123
		}
		UnloadTimer.StartTimer11(Type->DeployTime); // +0x350; 0x4A51F0; +0x3C8
		NeedsRedraw = true; // +0x80
		MissionStatus = Type->Naval ? 4 : 1;
		DestroyNthAnim(BuildingAnimSlot::Idle); // 0x451E40
		// The production animation, damaged at yellow health or below.
		bool const damaged = !(GetHealthPercentage() > RulesClass::Instance->ConditionYellow); // 0x5F5C60; +0x1700
		BuildingTypeClass::BuildingAnimData const & anim =
			Type->BuildingAnim[static_cast<int>(BuildingAnimSlot::Production)]; // +0x116C
		char const * const name = damaged ? anim.Damaged : anim.Anim;
		if (name[0] != '\0') {
			PlayAnim(name, BuildingAnimSlot::Production, damaged, false, 0); // 0x451890
		}
		break;
	}
	case 1:
		if (!ClearFactoryBib()) { // 0x449540
			Debug::Log("Weapons factory bib clear - kicking out unit\n"); // 0x819098 (the log is compiled out)
			MissionStatus = 2;
		}
		break;
	case 2: {
		if (!UnloadTimer.AreStates01()) { // 0x4A51B0: the door is open
			break;
		}
		TechnoClass * const link = GetNthLink(0);
		if (link == nullptr) {
			UnloadTimer.StartTimer10(Type->DeployTime); // 0x4A5240: closing
			MissionStatus = 4;
			break;
		}
		link->QueueMission(Mission::Move, false);
		// The linked object is the vehicle inside (a foot; its locomotor is
		// read at +0x674).
		FootClass * const vehicle = static_cast<FootClass *>(link);
		ILocomotion ** const holder = &vehicle->Locomotor;
		COM::IPersist * persist = nullptr;
		if constexpr (Fixes::Enabled) {
			// FIX UnloadVehicleNoPersist: the executable raises a COM error
			// (0x7DC720, an exception nothing catches: the game ends) for a
			// vehicle without a locomotor or one that answers no IPersist
			// (E_POINTER, or the failure itself when it is not
			// E_NOINTERFACE); this leaves the vehicle inside.
			if (*holder != nullptr) {
				LocomotionClass::AssignPersist(&persist, holder); // 0x45AEA0
			}
			if (persist == nullptr) {
				break;
			}
		} else {
			if (*holder == nullptr) {
				ComSupport::Issue_Error(ComSupport::PointerError);
			}
			long const asked = LocomotionClass::AssignPersist(&persist, holder); // 0x45AEA0
			if (RaisedFailure(asked)) {
				ComSupport::Issue_Error(asked);
			}
			if (persist == nullptr) {
				ComSupport::Issue_Error(ComSupport::PointerError);
			}
		}
		ClassID id{};
		persist->GetClassID(&id); // IPersist slot 3
		if (Platform_SameId(id, ClassIds::TunnelLocomotion) || Platform_SameId(id, ClassIds::TeleportLocomotion)) {
			// A tunneling or teleporting vehicle drives out on a Drive
			// locomotor that carries its own one piggyback; a ride already
			// under way ends first.
			IPiggyback * riding = nullptr;
			if (*holder != nullptr) {
				LocomotionClass::TryPiggyback(&riding, holder); // 0x45AF20
			}
			if (riding != nullptr && riding->Is_Piggybacking()) { // IPiggyback slot 7
				if (*holder != nullptr) {
					(*holder)->Release();
				}
				*holder = nullptr;
				riding->End_Piggyback(holder); // slot 4
			}
			ILocomotion * made = nullptr;
			long const created = LocomotionClass::CreateInstance(&made, &ClassIds::DriveLocomotion, nullptr, 7); // 0x41C250
			if constexpr (Fixes::Enabled) {
				// FIX UnloadDriveNotMade: the executable raises a COM error
				// (the failure when it is not E_NOINTERFACE, then E_POINTER
				// for no locomotor: the game ends) when the Drive locomotor
				// cannot be made; this gives the references back and the
				// vehicle waits.
				if (made == nullptr) {
					if (riding != nullptr) {
						riding->Release();
					}
					persist->Release();
					break;
				}
			}
			if (RaisedFailure(created)) {
				ComSupport::Issue_Error(created);
			}
			if (made == nullptr) {
				ComSupport::Issue_Error(ComSupport::PointerError);
			}
			made->Link_To_Object(vehicle); // ILocomotion slot 3
			IPiggyback * const madePiggy = PiggybackOf(made);
			LocomotionClass::AssignPiggyback(&riding, madePiggy);
			if (madePiggy != nullptr) {
				madePiggy->Release();
			}
			if (riding != nullptr) {
				riding->Begin_Piggyback(*holder); // IPiggyback slot 3
				ILocomotion * const old = *holder;
				if (old != made) {
					*holder = made;
					made->AddRef();
					if (old != nullptr) {
						old->Release();
					}
				}
				(*holder)->Force_Track(FactoryExitTrack, exit); // ILocomotion slot 28
			} else {
				// No piggyback: the vehicle is destroyed (all its health as
				// C4 damage, defenses ignored).
				int damage = vehicle->Health; // +0x6C
				vehicle->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, true, false, nullptr); // slot 91; +0xFA8
			}
			made->Release();
			if (riding != nullptr) {
				riding->Release();
			}
		} else if (Platform_SameId(id, ClassIds::DriveLocomotion)) {
			(*holder)->Force_Track(FactoryExitTrack, exit);
		} else {
			// Any other locomotor heads for the cell four right and one down
			// of the building's.
			CellStruct centreCell;
			GetMapCoords(&centreCell);
			CellStruct const away{static_cast<short>(centreCell.X + 4), static_cast<short>(centreCell.Y + 1)};
			vehicle->SetDestination(MapClass::Instance.GetCellAt(away), true); // slot 288
		}
		vehicle->SetSpeedPercentage(0.5); // slot 337
		MissionStatus = 3;
		persist->Release();
		break;
	}
	case 3:
		if (!IsTether) { // +0x418: the vehicle is out
			UnloadTimer.StartTimer10(Type->DeployTime);
			MissionStatus = 4;
		}
		break;
	case 4:
		if (UnloadTimer.AreStates00() || Type->Naval) { // 0x4A51D0: shut
			EnterIdleMode(false, true); // slot 289
			NeedsRedraw = true;
		}
		break;
	default:
		break;
	}
	return Frames(GetMissionControl()->Rate) + Jitter();
}
