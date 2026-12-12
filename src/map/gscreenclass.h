#pragma once

#include "core/basicstructures.h"
#include "platform/cominterfaces.h"
#include "platform/systemcall.h"

// The map object as the game hands it out through COM (the running-object
// table in WinMain, ApplicationClass's and TiberianSunClassFactory's
// answers): IGameMap, {96F02EC7-6FE8-11D1-B6FD-00A024DDAFD1} (0x7EA6E8).
// IUnknown's three slots, then one of its own; every slot is __stdcall,
// `this` on the stack (OPENYR_SYSTEM_CALL). GScreenClass's vtable holds
// the shared return-zero stub 0x4C9150 in slot 3; MapClass's entry is
// 0x5656D0 (MapClass::IsCellMapped).
static_assert(sizeof(CellStruct) == 4); // complete before the interface (see locomotion/locomotionclass.h)
struct OPENYR_NOVTABLE IGameMap : public COM::IUnknown
{
	virtual unsigned OPENYR_SYSTEM_CALL IsCellMapped(CellStruct cell) const = 0; // slot 3, +0x0C: 1 or 0 in all of EAX
};

// The bottom of the map object's layer chain (YRpp GScreenClass.h; the
// vtable 0x7EA6FC, 22 slots): GScreenClass, MapClass, DisplayClass,
// RadarClass, PowerClass, SidebarClass, TabClass, ScrollClass, MouseClass
// (map/mouseclass.h). As in the executable the object begins with the
// IGameMap vtable pointer (+0x00), its three fields after it. Slots 0 to 2
// are its own (one body each for every layer's vtable), slot 3 a stub
// (MapClass's body in the layers above), slot 4 the destructor. Its other slots (5 to 21) are members of
// MapClass (map/mapgscreen.cpp), where the layers above reach them; they
// are not virtual in this tree yet.
class GScreenClass : public IGameMap
{
public:
	// The screen part made (0x4F4220; MapClass's constructor, 0x565090,
	// runs it first): the shake offsets 0, the redraw mode 2 (a full
	// redraw), then the vtable 0x7EA6FC.
	GScreenClass();

	// The screen part taken down: its only body is the deleting form
	// (0x4F4C00, slot 4 of the vtable 0x7EA6FC): the vtable stored, the
	// object freed for bit 0 of its flag; no field is touched. MapClass's
	// destructor stores the same vtable last. Slot 4 of every layer's
	// vtable, virtual as there.
	// gamemd 0x4F4C00 GScreenClass::~GScreenClass() (deleting)
	virtual ~GScreenClass() = default;

	// Slot 0 (IUnknown::QueryInterface; every layer's vtable holds the
	// same entry): for IUnknown ({00000000-0000-0000-C000-000000000046},
	// 0x7F7C90) or IGameMap ({96F02EC7-6FE8-11D1-B6FD-00A024DDAFD1},
	// 0x7EA6E8) `*out` is this object, with one more reference (slot 1),
	// and the answer 0 (S_OK); any other id answers 0x80004002
	// (E_NOINTERFACE) and leaves `*out` as it was; a null `out` answers
	// 0x80004003 (E_POINTER). (map/mapgscreen.cpp)
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) override;
	// Slots 1 and 2 (AddRef, Release): the map is never counted or freed
	// through them; both answer 1. (The executable's two stubs, shared by
	// eight other vtables.)
	unsigned long OPENYR_SYSTEM_CALL AddRef() override;
	unsigned long OPENYR_SYSTEM_CALL Release() override;

	// IGameMap slot 3: GScreenClass's own vtable holds the shared
	// return-zero stub 0x4C9150 here, which nothing can call (it does not
	// pop the arguments): answering 0 is its effect. MapClass overrides it
	// (0x5656D0).
	unsigned OPENYR_SYSTEM_CALL IsCellMapped(CellStruct cell) const override
	{
		(void)cell;
		return 0;
	}

	// YRpp ScreenShakeX / ScreenShakeY (0x87F7EC / 0x87F7F0 in the Map
	// object): the view's shake offsets, drawn by a detonating warhead
	// between its ShakeXlo..ShakeXhi and ShakeYlo..ShakeYhi.
	int ScreenShakeX = 0;   // +0x04
	int ScreenShakeY = 0;   // +0x08
	// (?) YRpp Bitfield ("default is 2"): the redraw mode RedrawSidebar
	// records while it is not 2.
	int RedrawBitfield = 2; // +0x0C
};
