#pragma once

#include "core/basicstructures.h"

// The power layer of the map object (YRpp PowerClass.h: PowerClass derives
// from RadarClass, and SidebarClass from it; the one object is the Map
// object at 0x87F7E8). As with RadarClass a standalone class (MERGE: the
// layer between RadarClass and SidebarClass once the Map object is
// declared with its full type); no field is declared yet.
class PowerClass
{
public:
	// The Map object seen as its power layer.
	static PowerClass Instance; // 0x87F7E8

	// The map's tip for gadget `id` as PowerClass has it (slot 33, +0x84;
	// YRpp's name, a virtual of DisplayClass there): for the power bar
	// (999) TXT_POWER_DRAIN filled with the player's PowerOutput and
	// PowerDrain (in PowerTipBuffer); anything else goes on to the radar
	// layer (RadarClass::GetToolTip).
	WideChar const * GetToolTip(unsigned id);

	// Slot 34 (+0x88) as PowerClass has it (YRpp DisplayClass::InitGUI):
	// the radar layer's first (RadarClass::InitGUI); then, with a tool
	// tip manager (ToolTipManager::GameInstance), the power bar's tip
	// (999, the text asked for): 8 pixels wide and the visible strip's
	// height (SidebarClass::StripHeight) high, at the sidebar's X (5 more
	// for the Allied side) and 0x45 below its top.
	void InitGUI();

	// (?) The power bar's tip GetToolTip formats (0x80 characters up to
	// the next variable). Named by behavior.
	static WideChar PowerTipBuffer[0x80]; // 0xAC4D30
};
