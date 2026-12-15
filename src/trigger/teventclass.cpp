#include "trigger/teventclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma12.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "object/objectclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/timer.h"
#include "saveload/classids.h"
#include "scenario/scenarioclass.h"
#include "team/teamclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <cstdint>
#include <cstring>

// gamemd 0x71F5B0 TEventClass::GetKindCode(int) (?)
int TEventClass::GetKindCode(int eventKind)
{
	// The byte table at 0x71F63C, kind - 1 -> one of the jump table's
	// (0x71F60C) twelve cases.
	switch (eventKind) {
	case 1: case 3: case 5: case 9: case 10: case 11: case 24: case 25: case 26: case 30: case 44: case 53:
	case 55: case 56: case 58: case 59:
		return 0xD;
	case 12: case 13: case 15: case 16: case 45: case 46: case 47: case 51: case 52:
		return 0xA;
	case 27: case 28:
		return 0x16;
	case 36: case 37:
		return 0x1D;
	case 19: case 32: case 57:
		return 8;
	case 20:
		return 6;
	case 21: case 54:
		return 5;
	case 22:
		return 7;
	case 23:
		return 0xC;
	case 34:
		return 9;
	case 60: case 61:
		return 0x2B;
	default:
		return 0;
	}
}

// gamemd 0x71F680 TEventClass::GetAttachType(int eventKind)
// __fastcall static: the kind arrives in ECX.
unsigned TEventClass::GetAttachType(int eventKind)
{
	unsigned flags = 0;
	switch (eventKind) {
	case 0x00: case 0x01: case 0x04: case 0x08: case 0x18: case 0x19: case 0x1A:
	case 0x1F: case 0x35: case 0x36: case 0x3B:
		flags = 1;
		break;
	default:
		break;
	}
	switch (eventKind) {
	case 0x00: case 0x01: case 0x02: case 0x04: case 0x06: case 0x07: case 0x08:
	case 0x1D: case 0x21: case 0x22: case 0x23: case 0x26: case 0x27: case 0x28:
	case 0x29: case 0x2A: case 0x2B: case 0x2C: case 0x30: case 0x31:
		flags |= 2;
		break;
	default:
		break;
	}
	if (eventKind == 0x08 || eventKind == 0x18) {
		flags |= 4;
	}
	switch (eventKind) {
	case 0x03: case 0x05: case 0x08: case 0x09: case 0x0A: case 0x0B: case 0x0C:
	case 0x0F: case 0x10: case 0x11: case 0x12: case 0x13: case 0x14: case 0x15:
	case 0x16: case 0x1E: case 0x20: case 0x34: case 0x37: case 0x38: case 0x39:
	case 0x3A:
		flags |= 8;
		break;
	default:
		break;
	}
	switch (eventKind) {
	case 0x08: case 0x0D: case 0x0E: case 0x17: case 0x1B: case 0x1C: case 0x24:
	case 0x25: case 0x2D: case 0x2E: case 0x2F: case 0x32: case 0x33: case 0x3C:
	case 0x3D:
		flags |= 0x10;
		break;
	default:
		break;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma12 trigger events 62 to 88 (Ares 3.0).
		flags |= Library::Gamma12::Event_Attach(eventKind);
		// LIBRARY Delta3 events 500 to 535 and 600 (Phobos 0.3).
		flags |= Library::Delta3::Event_Attach(eventKind);
		// LIBRARY Delta4 events 601, 602, 604 and 605 (Phobos 0.4).
		flags |= Library::Delta4::Event_Attach(eventKind);
	}
	return flags;
}

// gamemd 0x71F950 TEventClass::GetStateA() const
bool TEventClass::GetStateA() const
{
	switch (EventKind) {
	case 0x01: case 0x02: case 0x03: case 0x04: case 0x06: case 0x07: case 0x12:
	case 0x13: case 0x14: case 0x15: case 0x16: case 0x17: case 0x18: case 0x19:
	case 0x1A: case 0x1D: case 0x1F: case 0x21: case 0x22: case 0x23: case 0x26:
	case 0x27: case 0x28: case 0x29: case 0x2A: case 0x2B: case 0x2C: case 0x30:
	case 0x31: case 0x32: case 0x35: case 0x36: case 0x3B:
		return true;
	default:
		return false;
	}
}

// gamemd 0x71F9C0 TEventClass::GetStateB() const
bool TEventClass::GetStateB() const
{
	switch (EventKind) {
	case 0x01: case 0x06: case 0x1F: case 0x2C: case 0x3B:
		return false;
	default:
		return true;
	}
}

#include "object/pointerexpirednotification.h"
#include "object/pointerexpirednotification.h"

// gamemd 0x71E620 TEventClass::Array initializer (?)
// gamemd 0x71E660 TEventClass::Array exit routine (?)
DynamicVectorClass<TEventClass *> TEventClass::Array;

// gamemd 0x71E800 TEventClass::TEventClass(NoInitClass const &) (?)
TEventClass::TEventClass(NoInit tag)
	: AbstractClass(tag) // 0x4101C0
{
}

// gamemd 0x71E6A0 TEventClass::TEventClass()
TEventClass::TEventClass()
	: AbstractClass()
{
	// ArrayIndex starts at -1, the other fields at zero, the four vtable
	// pointers are stored, and the object is appended to Array,
	// NotifyInvalidActionOrEvent and NotifyInvalidType with
	// DynamicVectorClass::AddItem inlined; ArrayIndex becomes the index
	// the search of Array finds (-1 when the append failed).
	ArrayIndex = -1;
	Array.AddItem(this);
	ArrayIndex = Array.FindItemIndex(this); // slot 4 of the vector
	PointerExpiredNotification::NotifyInvalidActionOrEvent.Array.AddItem(this);
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(this);
	Value = 0;
}

// gamemd 0x71F880 TEventClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL TEventClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x4F0EC393, 0x11D20A55, 0x6000A7AC, 0xB55B0508.
	*id = ClassIds::TEvent;
	return 0;
}

// gamemd 0x71F800 TEventClass::PointerExpired(AbstractClass *, bool)
void TEventClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	// As in TActionClass::PointerExpired: the executable would read address
	// 0x28 for a null object with no next event; the null stays here.
	if (NextEvent != nullptr && static_cast<AbstractClass *>(NextEvent) == object) {
		NextEvent = NextEvent->NextEvent;
	}
	if (reinterpret_cast<AbstractClass *>(TeamType) == object) {
		TeamType = nullptr;
	}
}

#include "runtime/crc.h"
#include "team/teamtypeclass.h"

// gamemd 0x71F820 TEventClass::ComputeCRC(CRCEngine &) const
void TEventClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
	if (NextEvent != nullptr) {
		crc(NextEvent->Fetch_ID());
	}
	crc(EventKind);
	if (TeamType != nullptr) {
		crc(TeamType->Fetch_ID());
	}
	crc(Value);
}

// gamemd 0x71FA30 TEventClass::GetHouse() const (?)
HouseClass * TEventClass::GetHouse() const
{
	return House;
}

// gamemd 0x71FA40 TEventClass::SetHouse(HouseClass *) (?)
void TEventClass::SetHouse(HouseClass * house)
{
	House = house; // +0x54
}

namespace {

// CDTimerClass's "nothing left" test as the event code has it inlined: a
// started timer has run out when the frames since its start reach
// TimeLeft; one never started (StartTime -1) only with TimeLeft 0.
bool TimerRanOut(CDTimerClass const & timer)
{
	int left = timer.TimeLeft; // +0x08
	if (timer.StartTime != -1) { // +0x00
		int const elapsed = Unsorted::CurrentFrame - timer.StartTime;
		if (elapsed >= left) {
			return true;
		}
		left -= elapsed;
	}
	return left == 0;
}

// The techno type named `id`, searched from the end of the type array as
// the two "tech type" events do (a strcmp on the type's ID, +0x24); null
// when none has the name.
TechnoTypeClass * TechnoTypeNamed(char const * id)
{
	DynamicVectorClass<TechnoTypeClass *> const & types = TechnoTypeClass::Array; // 0xA8EB00
	for (int i = types.Count - 1; i >= 0; --i) {
		if (std::strcmp(types.Items[i]->ID, id) == 0) {
			return types.Items[i];
		}
	}
	return nullptr;
}

// The kinds something has to raise (the byte table at 0x71F284): the test
// is false unless the event that happened is the kind itself, and false
// in the Armageddon mode. The four "build ... type" kinds (0x13 to 0x16)
// are in the table too, but the code jumps past it for them.
bool MustBeRaised(int kind)
{
	switch (kind) {
	case 0x01: case 0x02: case 0x03: case 0x04: case 0x06: case 0x07: case 0x12:
	case 0x17: case 0x18: case 0x19: case 0x1A: case 0x1D: case 0x1F: case 0x21:
	case 0x22: case 0x23: case 0x26: case 0x27: case 0x28: case 0x29: case 0x2A:
	case 0x2B: case 0x2C: case 0x30: case 0x31: case 0x32: case 0x35: case 0x36:
	case 0x3B:
		return true;
	default:
		return false;
	}
}

} // namespace

// gamemd 0x71E940 TEventClass::HasOccured(int, HouseClass *, ObjectClass *, CDTimerClass *, bool *, TechnoClass *)
bool TEventClass::HasOccured(int eventKind, HouseClass * house, ObjectClass * object, CDTimerClass * timer,
	bool * persistent, TechnoClass * source)
{
	int const kind = EventKind; // +0x2C
	if constexpr (Library::Points) {
		// LIBRARY Gamma12 trigger events 62 to 88 (Ares 3.0).
		int const answer = Library::Gamma12::Event_Occured(this, eventKind, house, persistent);
		if (answer != -1) {
			return answer != 0;
		}
		// LIBRARY Delta3 events 500 to 535 and 600 (Phobos 0.3).
		int const variable = Library::Delta3::Event_Occured(this, eventKind);
		if (variable != -1) {
			return variable != 0;
		}
		// LIBRARY Delta4 events 601, 602, 604 and 605 (Phobos 0.4).
		int const owned = Library::Delta4::Event_Occured(this, eventKind, house, object, persistent);
		if (owned != -1) {
			return owned != 0;
		}
	}

	// The kinds that only read the game's state (jump table at 0x71F218).
	switch (kind) {
	case 0x0D: // ElapsedTime
	case 0x33: // RandomDelay
		// The trigger's timer; no null test.
		return TimerRanOut(*timer);
	case 0x0E: // MissionTimerExpired: only a timer that was started
		if (ScenarioClass::Instance->MissionTimer.StartTime == -1) { // +0x11E8
			return false;
		}
		return TimerRanOut(ScenarioClass::Instance->MissionTimer);
	case 0x1B:   // GlobalSet
	case 0x1C:   // GlobalCleared
	case 0x24:   // LocalSet
	case 0x25: { // LocalCleared
		// The variable's value is written into the stack slot of the
		// `persistent` parameter and read back from there. A variable that
		// does not exist writes nothing, so the answer is then the low
		// byte of that pointer: reproduced as such (it reads no memory).
		bool value = (reinterpret_cast<std::uintptr_t>(persistent) & 0xFF) != 0;
		if (kind == 0x1B || kind == 0x1C) {
			ScenarioClass::Instance->GetGlobalVariable(Value, &value);
		} else {
			ScenarioClass::Instance->GetLocalVariable(Value, &value);
		}
		return (kind == 0x1B || kind == 0x24) ? value : !value;
	}
	case 0x2D: // AmbientLightBelow (or equal)
		return ScenarioClass::Instance->AmbientCurrent <= Value; // +0x352C
	case 0x2E: // AmbientLightAbove (or equal)
		return ScenarioClass::Instance->AmbientCurrent >= Value;
	case 0x2F: // ElapsedScenarioTime: Value in seconds of 15 frames
		return Value <= Unsorted::CurrentFrame / 15;
	case 0x3C: { // TechTypeExists: at least Value technos of the type named String
		TechnoTypeClass * const type = TechnoTypeNamed(String); // +0x38
		if (type == nullptr) {
			return false;
		}
		// Counted from the end of the techno array; the count is compared
		// after every techno, so a Value of 0 or less is true as soon as
		// there is any techno at all, and false without one.
		DynamicVectorClass<TechnoClass *> const & technos = TechnoClass::Array; // 0xA8EC78
		int found = 0;
		for (int i = technos.Count - 1; i >= 0; --i) {
			if (technos.Items[i]->GetTechnoType() == type) { // slot 33
				++found;
			}
			if (found >= Value) {
				return true;
			}
		}
		return false;
	}
	case 0x3D: { // TechTypeDoesntExist: false for a name no type has
		TechnoTypeClass * const type = TechnoTypeNamed(String);
		if (type == nullptr) {
			return false;
		}
		DynamicVectorClass<TechnoClass *> const & technos = TechnoClass::Array;
		for (int i = technos.Count - 1; i >= 0; --i) {
			if (technos.Items[i]->GetTechnoType() == type) {
				return false;
			}
		}
		return true;
	}
	default:
		break;
	}

	if (kind == 0) {
		return false;
	}
	if (!(kind >= 0x13 && kind <= 0x16) && MustBeRaised(kind)) {
		if (eventKind != kind) {
			return false;
		}
		if (Unsorted::ArmageddonMode) { // 0xA8ED6B
			return false;
		}
	}

	// EnteredBy, ZoneEntryBy, CrossesHorizontalLine, CrossesVerticalLine,
	// EnteredOrOverflownBy: by an object, of the house with country index
	// Value when one is given.
	if (kind == 0x01 || kind == 0x19 || kind == 0x1A || kind == 0x18 || kind == 0x3B) {
		if (eventKind != kind) {
			return false;
		}
		// LIBRARY Gamma7 (Ares 0.A): Player @ X, here and below.
		if (Value != -1
			&& (Library::Points ? Library::Gamma7::Event_House(Value) : HouseClass::FindByCountryIndex(Value))
				== nullptr) { // +0x34
			return false;
		}
		if (object == nullptr) {
			return false;
		}
		if (Value != -1) {
			int const owner = object->GetOwningHouseIndex(); // slot 14
			if (owner
				!= (Library::Points ? Library::Gamma7::Event_House(Value) : HouseClass::FindByCountryIndex(Value))
					   ->ArrayIndex) { // +0x30
				return false;
			}
		}
		*persistent = true;
		House = object->GetOwningHouse(); // slot 15; +0x54
		return true;
	}
	if (kind == 0x35) { // SpyAsHouse: the object is disguised as that house
		if (eventKind != kind) {
			return false;
		}
		if (object == nullptr) {
			return false;
		}
		if (Value == -1) {
			return false;
		}
		if ((Library::Points ? Library::Gamma7::Event_House(Value) : HouseClass::FindByCountryIndex(Value))
			== nullptr) {
			return false;
		}
		if (object->GetDisguiseHouse(true) == nullptr) { // slot 52
			return false;
		}
		HouseClass * const shown = object->GetDisguiseHouse(true); // asked twice
		if (shown->ArrayIndex
			!= (Library::Points ? Library::Gamma7::Event_House(Value) : HouseClass::FindByCountryIndex(Value))
				   ->ArrayIndex) {
			return false;
		}
		*persistent = true;
		return true;
	}
	if (kind == 0x36) { // SpyAsInfantry: disguised as the infantry type with index Value
		if (eventKind != kind) {
			return false;
		}
		if (object == nullptr) {
			return false;
		}
		ObjectTypeClass * const disguise = object->GetDisguise(true); // slot 51
		// The original asks the disguise its kind without a null test and
		// faults on an object that has none; no disguise is no match here.
		if (disguise == nullptr) {
			return false;
		}
		if (disguise->WhatAmI() != AbstractType::InfantryType) { // slot 11, 0x10
			return false;
		}
		if (Value == -1) {
			return false;
		}
		if (disguise->GetArrayIndex() != Value) { // slot 16
			return false;
		}
		*persistent = true;
		return true;
	}
	if (kind == 0x22) { // ComesNearWaypoint: within 0x500 leptons of waypoint Value
		if (eventKind != kind) {
			return false;
		}
		CoordStruct waypointBuffer;
		CoordStruct const waypoint = *ScenarioClass::Instance->GetWaypointCoords3D(&waypointBuffer, Value);
		CoordStruct positionBuffer;
		// No null test on the object.
		CoordStruct const * const position = object->GetCoords(&positionBuffer); // slot 18
		double const dx = position->X - waypoint.X;
		double const dy = position->Y - waypoint.Y;
		double const dz = position->Z - waypoint.Z;
		return FPU::Ftol(Math::sqrt(dx * dx + dz * dz + dy * dy)) <= 0x500;
	}
	if (kind == 0x2C) { // AttackedByHouse: the attacker's owner has house index Value
		if (eventKind != kind) {
			return false;
		}
		if (source == nullptr) {
			return false;
		}
		// LIBRARY Gamma7 (Ares 0.A): Player @ X.
		if ((Library::Points ? Library::Gamma7::Event_House_Index(Value) : Value)
			!= source->Owner->ArrayIndex) { // +0x21C, +0x30
			return false;
		}
	}

	// The kinds about the trigger's house (jump table at 0x71F2C0);
	// skipped without one.
	if (house != nullptr) {
		switch (kind) {
		case 0x0C: // CreditsExceed (or equal); IHouse::Available_Money
			if (static_cast<int>(house->Available_Money()) < Value) {
				return false;
			}
			break;
		case 0x34: // CreditsBelow (or equal)
			if (static_cast<int>(house->Available_Money()) > Value) {
				return false;
			}
			break;
		case 0x0F: // DestroyedBuildingsNum
			if (house->TotalKilledBuildings < Value) { // +0x5488
				return false;
			}
			break;
		case 0x10: // DestroyedUnitsNum
			if (house->TotalKilledUnits < Value) { // +0x5434
				return false;
			}
			break;
		case 0x11: // NoFactoriesLeft: no building on the map that produces something
			if (house->OwnedBuildings > 0) { // +0x2F0
				for (int i = 0; i < house->Buildings.Count; ++i) { // +0x68
					BuildingClass const * const building = house->Buildings.Items[i];
					if (building != nullptr && !building->InLimbo // +0x81
						&& building->Type->Factory != AbstractType::None) { // +0x520, +0xEB8
						return false;
					}
				}
			}
			break;
		case 0x12: // CiviliansEvacuated
			if (!house->CiviliansEvacuated) { // +0x1F9
				return false;
			}
			break;
		case 0x13: // BuildBuildingType
			if (house->LastBuiltBuildingType != Value) { // +0x26C
				return false;
			}
			*persistent = true;
			break;
		case 0x14: // BuildUnitType: compared with the aircraft slot (+0x274)
			if (house->LastBuiltAircraftType != Value) {
				return false;
			}
			*persistent = true;
			break;
		case 0x15: // BuildInfantryType
			if (house->LastBuiltInfantryType != Value) { // +0x270
				return false;
			}
			*persistent = true;
			break;
		case 0x16: // BuildAircraftType: compared with the vehicle slot (+0x278)
			if (house->LastBuiltVehicleType != Value) {
				return false;
			}
			*persistent = true;
			break;
		case 0x17: { // TeamLeavesMap: a team of the event's type, empty and leaving
			int i = 0;
			for (; i < TeamClass::ArrayCount; ++i) { // 0x8B40F8
				TeamClass const * const team = TeamClass::ArrayItems[i]; // 0x8B40EC
				if (team->Type == TeamType && team->FirstUnit == nullptr && team->IsLeavingMap) { // +0x24, +0x54, +0x82
					*persistent = true;
					break;
				}
			}
			if (i == TeamClass::ArrayCount) {
				return false;
			}
			break;
		}
		case 0x20: // BuildingExists: the house has an active building of type Value
			if (house->ActiveBuildingTypes.GetItemCount(Value) == 0) { // +0x5550
				return false;
			}
			*persistent = true;
			break;
		case 0x39: // BuildingDoesNotExist
			if (house->ActiveBuildingTypes.GetItemCount(Value) != 0) {
				return false;
			}
			*persistent = true;
			break;
		default:
			break;
		}
	}

	// The kinds about the house with country index Value (jump table at
	// 0x71F328); true without such a house. Every kind that gets here
	// reads Value as a country, whatever else it means to the kind.
	// LIBRARY Gamma7 (Ares 0.A): Player @ X; an empty slot's or a
	// defeated player's event does not fire.
	HouseClass * const subject
		= Library::Points ? Library::Gamma7::Event_House(Value) : HouseClass::FindByCountryIndex(Value);
	if (subject == nullptr) {
		return Library::Points ? Library::Gamma7::Event_Without_House(Value) : true;
	}
	switch (kind) {
	case 0x03: // ThievedBy
		if (!subject->HasBeenThieved) { // +0x244
			return false;
		}
		break;
	case 0x05: // HouseDiscovered
		if (!subject->DiscoveredByPlayer) { // +0x1F4
			return false;
		}
		break;
	case 0x09: // DestroyedUnitsAll: no active vehicle or infantry type
		if (subject->ActiveUnitTypes.GetTotal() > 0) { // +0x5564
			return false;
		}
		if (subject->ActiveInfantryTypes.GetTotal() > 0) { // +0x5578
			return false;
		}
		break;
	case 0x0A: // DestroyedBuildingsAll
		if (subject->OwnedBuildings > 0) { // +0x2F0
			return false;
		}
		break;
	case 0x0B: // DestroyedAll
		if (subject->OwnedBuildings > 0) {
			return false;
		}
		if (subject->ActiveUnitTypes.GetTotal() > 0) {
			return false;
		}
		if (subject->ActiveInfantryTypes.GetTotal() > 0) {
			return false;
		}
		break;
	case 0x1E: // LowPower: below 1.0 (an unordered comparison counts as low)
		if (subject->GetPowerPercentage() >= 1.0) {
			return false;
		}
		break;
	case 0x3A: // PowerFull: 1.0 or more
		if (!(subject->GetPowerPercentage() >= 1.0)) {
			return false;
		}
		break;
	case 0x37: // DestroyedUnitsNaval
		if (subject->OwnedNavy > 0) { // +0x2EC
			return false;
		}
		break;
	case 0x38: // DestroyedUnitsLand: no unit that is not naval, no infantry
		if (subject->OwnedUnits - subject->OwnedNavy > 0) { // +0x2E8
			return false;
		}
		if (subject->OwnedInfantry > 0) { // +0x2F4
			return false;
		}
		break;
	default:
		break;
	}
	return true;
}

// The vector functions the executable holds for TEventClass *: byte for byte the
// template bodies of runtime/vectorclass.h (each compared with the
// instantiation the template was converted from).
// gamemd 0x71FE60 VectorClass<TEventClass *>::~VectorClass() (deleting)
// gamemd 0x71FEB0 DynamicVectorClass<TEventClass *>::~DynamicVectorClass() (deleting)
template VectorClass<TEventClass *>::~VectorClass();
// gamemd 0x71FC00 VectorClass<TEventClass *>::operator==(VectorClass<TEventClass *> const &) const
template bool VectorClass<TEventClass *>::operator==(VectorClass<TEventClass *> const &) const;
// gamemd 0x71FC40 VectorClass<TEventClass *>::SetCapacity(int, TEventClass * *)
template bool VectorClass<TEventClass *>::SetCapacity(int, TEventClass * *);
// gamemd 0x71FD80 DynamicVectorClass<TEventClass *>::SetCapacity(int, TEventClass * *)
template bool DynamicVectorClass<TEventClass *>::SetCapacity(int, TEventClass * *);
// gamemd 0x71FCF0 VectorClass<TEventClass *>::Clear()
template void VectorClass<TEventClass *>::Clear();
// gamemd 0x71FBA0 DynamicVectorClass<TEventClass *>::Clear()
template void DynamicVectorClass<TEventClass *>::Clear();
// gamemd 0x71FD20 VectorClass<TEventClass *>::FindItemIndex(TEventClass * const &) const
template int VectorClass<TEventClass *>::FindItemIndex(TEventClass * const &) const;
// gamemd 0x71FE30 DynamicVectorClass<TEventClass *>::FindItemIndex(TEventClass * const &) const
template int DynamicVectorClass<TEventClass *>::FindItemIndex(TEventClass * const &) const;
// gamemd 0x71FD60 VectorClass<TEventClass *>::GetItemIndex(TEventClass * const *) const
// gamemd 0x71FBD0 VectorClass<TEventClass *>::GetItemIndex(TEventClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<TEventClass *>::GetItemIndex(TEventClass * const *) const;
// gamemd 0x71FBF0 VectorClass<TEventClass *>::GetItem(int) const
template TEventClass * VectorClass<TEventClass *>::GetItem(int) const;

// gamemd 0x71F930 TEventClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL TEventClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}

#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

void TEventClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractClass::Pack_Image(image);
	Put32(image, 0x24, static_cast<unsigned>(ArrayIndex));
	Put32(image, 0x28, IdOf(NextEvent));
	Put32(image, 0x2C, static_cast<unsigned>(EventKind));
	Put32(image, 0x30, IdOf(TeamType));
	Put32(image, 0x34, static_cast<unsigned>(Value));
	std::memcpy(image + 0x38, String, sizeof String);
	Put32(image, 0x54, IdOf(House));
}

void TEventClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractClass::Unpack_Image(image);
	ArrayIndex = static_cast<int>(Get32(image, 0x24));
	NextEvent = FromId<TEventClass>(Get32(image, 0x28));
	EventKind = static_cast<int>(Get32(image, 0x2C));
	TeamType = FromId<TeamTypeClass>(Get32(image, 0x30));
	Value = static_cast<int>(Get32(image, 0x34));
	std::memcpy(String, image + 0x38, sizeof String);
	House = FromId<HouseClass>(Get32(image, 0x54));
}

// gamemd 0x71F8C0 TEventClass::Load(IStream *)
long OPENYR_SYSTEM_CALL TEventClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor (0x4101C0) and the vtables again: the
	// language's part.
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&NextEvent)); // +0x28
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&TeamType));  // +0x30
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&House));     // +0x54
	return 0;
}

#include "team/teamtypeclass.h"

#include <cstdio>
#include <cstring>

// gamemd 0x71F390 TEventClass::PrepareSaveToINI(char*)
void TEventClass::PrepareSaveToINI(char * buffer) const
{
	// The executable works out how the kind's arguments are written (the
	// switch of the event kinds) and uses only one answer of it: 0x2B, a
	// number and a text, for kinds 0x3C and 0x3D.
	bool const numberAndText = EventKind == 0x3C || EventKind == 0x3D; // +0x2C
	char * const end = buffer + std::strlen(buffer);
	// wsprintfA (user32) in the executable; it writes at most 1,024
	// characters, which these lines never reach.
	if (TeamType != nullptr) { // +0x30
		std::sprintf(end, "%d,%d,%s", EventKind, 1, TeamType->ID); // 0x844714; +0x24
	} else if (numberAndText) {
		std::sprintf(end, "%d,%d,%d,%s", EventKind, 2, Value, String); // 0x8258DC; +0x34, +0x38
	} else {
		std::sprintf(end, "%d,%d,%d", EventKind, 0, Value); // 0x8189B0
	}
}
