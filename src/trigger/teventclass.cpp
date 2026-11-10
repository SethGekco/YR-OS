#include "trigger/teventclass.h"

#include "types/technotypeclass.h"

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

DynamicVectorClass<TEventClass *> TEventClass::Array;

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
long TEventClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x4F0EC393, 0x11D20A55, 0x6000A7AC, 0xB55B0508.
	*id = ClassID{0x4F0EC393, 0x0A55, 0x11D2, {0xAC, 0xA7, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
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
