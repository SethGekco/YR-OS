#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

// One tool tip the manager knows about: a gadget id, where it applies and
// its text. Names from YRpp's ToolTipManager.h (ToolTipManagerData), 0x1C
// bytes in the executable.
struct ToolTip
{
	unsigned GadgetID;       // +0x00
	RectangleStruct Bounds;  // +0x04
	char const * Text;       // +0x14
	bool Unknown_18;         // +0x18 YRpp: field_18
};

// Shows tool tips for the gadgets under the mouse after a delay. Only the
// members the converted functions touch are declared; names from YRpp's
// ToolTipManager.h. Converted from gamemd 0x724510 / 0x724520 / 0x724530 /
// 0x724540 / 0x724550 / 0x724560 / 0x724570 / 0x724C00. The vtable has
// six slots (Update, MarkToRedraw, Draw, DrawText, GetToolTipText after the
// destructor), none converted; a derived class may add them.
class ToolTipManager
{
public:
	virtual ~ToolTipManager() = default;

	// The delay before a tip shows, in milliseconds, and a saved copy of
	// it.
	int GetTimerDelay() const;
	void SetTimerDelay(int milliseconds);
	void SaveTimerDelay();
	void RestoreTimeDelay();

	// How long a shown tip stays, in milliseconds.
	int GetLifeTime() const;
	void SetLifeTime(int milliseconds);

	// How many tips are registered.
	int GetToolTipCount() const;

	// Whether a tip is on screen.
	bool IsToolTipShowing() const;

	ToolTip * CurrentToolTip;  // +0x04
	int ToolTipDelay;          // +0x228
	int LastToolTipDelay;      // +0x22C
	int ToolTipLifeTime;       // +0x230
	DynamicVectorClass<ToolTip *> ToolTips;  // +0x234 (Count at +0x244)
};
