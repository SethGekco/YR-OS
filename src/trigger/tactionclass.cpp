#include "trigger/tactionclass.h"

#include "types/technotypeclass.h"

// gamemd 0x6E3B60 TActionClass::GetMode(int actionKind)
// __fastcall static: the kind arrives in ECX. The table is the executable's
// switch, kind by kind.
int TActionClass::GetMode(int actionKind)
{
	switch (actionKind) {
	case 0x01: case 0x02: case 0x03: case 0x06: case 0x09: case 0x0D: case 0x0E:
	case 0x24: case 0x25: case 0x26: case 0x4A: case 0x4B: case 0x71: case 0x77:
	case 0x78: case 0x79: case 0x7A: case 0x7B: case 0x7C: case 0x7E: case 0x82:
		return 0x0D;
	case 0x04: case 0x05: case 0x07: case 0x69:
		return 0x0C;
	case 0x08: case 0x11: case 0x12: case 0x3B: case 0x3F: case 0x40: case 0x41:
	case 0x42: case 0x59: case 0x5A: case 0x5E: case 0x5F: case 0x60: case 0x65:
	case 0x66: case 0x6D: case 0x70: case 0x74: case 0x80: case 0x87: case 0x89:
	case 0x8C:
		return 0x09;
	case 0x0A: case 0x64: case 0x75:
		return 0x02;
	case 0x0B: case 0x67:
		return 0x27;
	case 0x0C: case 0x16: case 0x35: case 0x36:
		return 0x0B;
	case 0x13: case 0x62:
		return 0x03;
	case 0x14:
		return 0x01;
	case 0x15:
		return 0x04;
	case 0x19: case 0x1A: case 0x1B: case 0x27: case 0x2C: case 0x49: case 0x4C:
	case 0x4D: case 0x4E: case 0x4F: case 0x54: case 0x6E: case 0x72: case 0x7F:
	case 0x8B: case 0x8E: case 0x8F: case 0x90:
		return 0x0A;
	case 0x1C: case 0x1D:
		return 0x16;
	case 0x1E: case 0x55: case 0x56: case 0x57:
		return 0x10;
	case 0x21: case 0x22: case 0x86:
		return 0x11;
	case 0x23:
		return 0x0F;
	case 0x28:
		return 0x15;
	case 0x29:
		return 0x17;
	case 0x2A:
		return 0x18;
	case 0x2B:
		return 0x1B;
	case 0x30:
		return 0x1E;
	case 0x34:
		return 0x19;
	case 0x37:
		return 0x1C;
	case 0x38: case 0x39:
		return 0x1D;
	case 0x3A:
		return 0x1F;
	case 0x46:
		return 0x1A;
	case 0x47: case 0x48:
		return 0x21;
	case 0x50: case 0x6B:
		return 0x22;
	case 0x58:
		return 0x23;
	case 0x63:
		return 0x26;
	case 0x68:
		return 0x28;
	case 0x6A: case 0x73:
		return 0x2B;
	case 0x6C:
		return 0x2C;
	case 0x7D:
		return 0x2D;
	case 0x81: case 0x84: case 0x85:
		return 0x2E;
	case 0x83:
		return 0x2F;
	default:
		return 0;
	}
}

// gamemd 0x6E3EE0 TActionClass::GetFlags(int actionKind)
// __fastcall static: the kind arrives in ECX.
int TActionClass::GetFlags(int actionKind)
{
	switch (actionKind) {
	case 0x0E: case 0x20: case 0x3C: case 0x3D: case 0x3E: case 0x5B: case 0x6F:
		return 2;
	default:
		return 0;
	}
}

#include "object/pointerexpirednotification.h"
#include "object/pointerexpirednotification.h"
#include "house/houseclass.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "trigger/tagclass.h"
#include "trigger/triggerclass.h"

DynamicVectorClass<TActionClass *> TActionClass::Array;

// gamemd 0x6DD000 TActionClass::TActionClass()
TActionClass::TActionClass()
	: AbstractClass()
{
	// The fields are zeroed (ArrayIndex to -1, TechnoID and Text to empty
	// strings), the four vtable pointers stored, and the object appended
	// to Array, NotifyInvalidType and NotifyInvalidActionOrEvent with
	// DynamicVectorClass::AddItem inlined; ArrayIndex is then the index
	// the search of Array finds, -1 when the append failed.
	ArrayIndex = -1;
	Array.AddItem(this);
	ArrayIndex = Array.FindItemIndex(this); // slot 4 of the vector
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(this);
	PointerExpiredNotification::NotifyInvalidActionOrEvent.Array.AddItem(this);
	Text[0] = '\0';
	Value = 0;
}

// gamemd 0x6E3B40 TActionClass::RadarBlackout(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::RadarBlackout(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (house == nullptr) {
		return false;
	}
	house->CreateRadarOutage(Value);
	return true;
}

// gamemd 0x6E2A10 TActionClass::DeleteTrigger(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::DeleteTrigger(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (TriggerType != nullptr) {
		// From the last trigger down; the count is read once.
		for (int i = TriggerClass::Array.Count - 1; i >= 0; --i) {
			if (TriggerClass::Array.Items[i]->Type == TriggerType) {
				TriggerClass::Array.Items[i]->Destroy();
			}
		}
	}
	return true;
}

// gamemd 0x6E2A50 TActionClass::DeleteTag(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::DeleteTag(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (TagType != nullptr) {
		// The original reads the count once and walks up to it although
		// every deletion shortens the array: past the live count it reads
		// stale slots, which hold a live tag already examined or one just
		// deleted (a read of freed memory, then a second delete when the
		// freed tag still shows the type). Here the walk ends at the live
		// count, which examines every tag exactly once.
		for (int i = 0; i < TagClass::Array.Count; ++i) {
			TagClass * const tag = TagClass::Array.Items[i];
			if (tag->Type == TagType) {
				delete tag; // slot 8; takes itself out of Array
				--i;
			}
		}
	}
	return true;
}

// gamemd 0x6E02B0 TActionClass::WakeupAllIdle(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::WakeupAllIdle(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	for (int i = 0; i < TechnoClass::ArrayCount; ++i) {
		TechnoClass * const techno = TechnoClass::ArrayItems[i];
		if (techno->GetCurrentMission() == Mission::Sleep && techno->Health > 0 && techno->IsAlive
			&& techno->IsOnMap && !techno->InLimbo && techno->Owner != house) {
			techno->QueueMission(Mission::Guard, false); // slot 122
		}
	}
	return true;
}

// gamemd 0x6E0250 TActionClass::SetVeinGrowth(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetVeinGrowth(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	ScenarioClass::Instance->VeinGrowthEnabled = static_cast<unsigned char>(Value) != 0;
	return true;
}

// gamemd 0x6E0270 TActionClass::SetTiberiumGrowth(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetTiberiumGrowth(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	ScenarioClass::Instance->TiberiumGrowthEnabled = static_cast<unsigned char>(Value) != 0;
	return true;
}

// gamemd 0x6E0290 TActionClass::SetIceGrowth(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetIceGrowth(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	ScenarioClass::Instance->IceGrowthEnabled = static_cast<unsigned char>(Value) != 0;
	return true;
}

// gamemd 0x6E3B20 TActionClass::ToggleTrainCrate(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::ToggleTrainCrate(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	ScenarioClass::Instance->TrainCrate = !ScenarioClass::Instance->TrainCrate;
	return true;
}

// gamemd 0x6E3D70 TActionClass::GetClassID(ClassID *) const
long TActionClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x4F0EC392, 0x11D20A55, 0x6000A7AC, 0xB55B0508.
	*id = ClassID{0x4F0EC392, 0x0A55, 0x11D2, {0xAC, 0xA7, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x6DD2C0 TActionClass::PointerExpired(AbstractClass *, bool)
void TActionClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	// The executable reads NextAction->NextAction whenever the two pointers
	// are equal, also when both are null (a read of address 0x28); nothing
	// announces a null object, so that case leaves the null in place here.
	if (NextAction != nullptr && static_cast<AbstractClass *>(NextAction) == object) {
		NextAction = NextAction->NextAction;
	}
	if (reinterpret_cast<AbstractClass *>(TeamType) == object) {
		TeamType = nullptr;
	}
	if (reinterpret_cast<AbstractClass *>(TriggerType) == object) {
		TriggerType = nullptr;
	}
	if (reinterpret_cast<AbstractClass *>(TagType) == object) {
		TagType = nullptr;
	}
}

#include "runtime/crc.h"
#include "team/teamtypeclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/triggertypeclass.h"

// gamemd 0x6E3E50 TActionClass::ComputeCRC(CRCEngine &) const
void TActionClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
	if (NextAction != nullptr) {
		crc(NextAction->Fetch_ID());
	}
	crc(ActionKind);
	if (TeamType != nullptr) {
		crc(TeamType->Fetch_ID());
	}
	if (TagType != nullptr) {
		crc(TagType->Fetch_ID());
	}
	if (TriggerType != nullptr) {
		crc(TriggerType->Fetch_ID());
	}
	crc(Value);
}
