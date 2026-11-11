#include "side/sideclass.h"

#include "game/initialvalues.h"
#include "text/stricmp.h"

DynamicVectorClass<SideClass *> & SideClass::Array = InitialValues::g_8b4120;

// gamemd 0x6A46D0 SideClass::FindIndex(char const *) (?)
int SideClass::FindIndex(char const * id)
{
	// The count is read again on every pass.
	for (int i = 0; i < Array.Count; ++i) {
		if (Game_stricmp(Array.Items[i]->ID, id) == 0) {
			return i;
		}
	}
	return -1;
}

// gamemd 0x6A4550 SideClass::SideClass(char const *)
SideClass::SideClass(char const * id) : AbstractTypeClass(id)
{
	// HouseTypes starts empty (no storage, growing by 10).
	Create_ID();
	// DynamicVectorClass::AddItem inlined: when the list cannot grow the
	// side stays out of it.
	SideClass * const self = this;
	Array.AddItem(self);
}

// gamemd 0x6A4930 SideClass::~SideClass() (deleting)
SideClass::~SideClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true);
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	SideClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// HouseTypes' destructor (inlined in the original), then
	// AbstractTypeClass::~AbstractTypeClass (0x4109C0).
}

// gamemd 0x6A4920 SideClass::WhatAmI() const
AbstractType SideClass::WhatAmI() const
{
	return AbstractType::Side;
}

// gamemd 0x6A4910 SideClass::Size() const
int SideClass::Size() const
{
	return 0xB4;
}

#include "runtime/crc.h"

// gamemd 0x6A4710 SideClass::ComputeCRC(CRCEngine &) const
void SideClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc);
	crc(HouseTypes.Count); // +0xA8
}
