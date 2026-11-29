#pragma once

// The bottom of the map object's layer chain (YRpp GScreenClass.h; the
// vtable 0x7EA6FC, 22 slots): GScreenClass, MapClass, DisplayClass,
// RadarClass, PowerClass, SidebarClass, TabClass, ScrollClass, MouseClass
// (map/mouseclass.h). Only its three fields are declared here; its slots
// are members of MapClass (map/mapgscreen.cpp), where the layers above
// reach them, since the hierarchy has no virtuals in this tree.
class GScreenClass
{
public:
	// The screen part made (0x4F4220; MapClass's constructor, 0x565090,
	// runs it first): the shake offsets 0, the redraw mode 2 (a full
	// redraw), then the vtable 0x7EA6FC.
	GScreenClass();

	// The screen part taken down: its only body is the deleting form
	// (0x4F4C00, slot 4 of the vtable 0x7EA6FC): the vtable stored, the
	// object freed for bit 0 of its flag. MapClass's destructor stores the
	// same vtable last.
	~GScreenClass();

	// YRpp ScreenShakeX / ScreenShakeY (0x87F7EC / 0x87F7F0 in the Map
	// object): the view's shake offsets, drawn by a detonating warhead
	// between its ShakeXlo..ShakeXhi and ShakeYlo..ShakeYhi.
	int ScreenShakeX = 0;   // +0x04
	int ScreenShakeY = 0;   // +0x08
	// (?) YRpp Bitfield ("default is 2"): the redraw mode RedrawSidebar
	// records while it is not 2.
	int RedrawBitfield = 2; // +0x0C
};
