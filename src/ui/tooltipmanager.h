#pragma once

#include "core/basicstructures.h"

// One registered tooltip. Names from YRpp's ToolTipManager.h. Its
// constructor (0x6D1810) is not converted yet.
struct ToolTip
{
	unsigned GadgetID;       // +0x00
	RectangleStruct Bounds;  // +0x04
	char const * Text;       // +0x14
	bool Unknown_18;         // +0x18 YRpp: field_18
};

// The tooltips of a window and their timing. Names from YRpp's
// ToolTipManager.h; only the fields the converted methods touch are declared
// (the real vtable has Update, MarkToRedraw, Draw, DrawText, GetToolTipText
// after the destructor). Converted from gamemd 0x724520 / 0x724530 /
// 0x724540 / 0x724C00. SetState (0x7241A0) kills a Win32 timer and waits for
// a platform layer.
class ToolTipManager
{
public:
	virtual ~ToolTipManager() = default;

	// The delay before a tooltip shows, in milliseconds, and a saved copy of
	// it the game swaps in and out while a dialog is up.
	void SetTimerDelay(int milliseconds);
	void SaveTimerDelay();
	void RestoreTimeDelay();

	// Whether a tooltip is up.
	bool IsToolTipShowing() const;

	ToolTip * CurrentToolTip;  // +0x04
	int ToolTipDelay;          // +0x228
	int LastToolTipDelay;      // +0x22C
};
