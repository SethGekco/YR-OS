#pragma once

#include "core/basicstructures.h"
#include "runtime/indexclass.h"
#include "runtime/vectorclass.h"

// One tool tip the manager knows about: a gadget id, where it applies and
// its text. Names from YRpp's ToolTipManager.h, 0x1C bytes in the
// executable.
struct ToolTip
{
	// Everything zero.
	ToolTip();

	unsigned GadgetID;       // +0x00
	RectangleStruct Bounds;  // +0x04
	char const * Text;       // +0x14  a string table label; null: the manager's GetToolTipText(GadgetID) is asked
	bool Unknown_18;         // +0x18 YRpp: field_18
};

// What is on screen for the current tip (YRpp ToolTipManagerData): where,
// and the text. 0x210 bytes in the executable.
struct ToolTipManagerData
{
	RectangleStruct Dimension;  // +0x00
	WideChar HelpText[0x100];   // +0x10
};

// Shows tool tips for the gadgets under the mouse after a delay. Only the
// members the converted functions touch are declared; names from YRpp's
// ToolTipManager.h. Converted from gamemd 0x724510 / 0x724520 / 0x724530 /
// 0x724540 / 0x724550 / 0x724560 / 0x724570 / 0x724C00 / 0x724A30 /
// 0x724AD0 / 0x724BE0 and the five slots after the destructor (0x724AA0,
// 0x724AB0, 0x724B80, 0x724BB0, 0x724BD0). MERGE: the constructor 0x724000,
// the destructor 0x724C10, SetState 0x7241A0 (KillTimer) and ProcessMessage
// 0x724200 are window code; Add 0x724580, Remove 0x724730 and Find 0x7248C0
// are not converted yet (the ToolTipIndex they use is declared now: the
// IndexClass at +0x24C, right after ToolTips, whose CapacityIncrement is
// the word at +0x248).
class ToolTipManager
{
public:
	virtual ~ToolTipManager() = default;

	// Slot 1 (+0x04): whether the tip described by `from` may be shown.
	// The base says yes without looking.
	virtual bool Update(ToolTipManagerData & from);

	// Slot 2 (+0x08): the tip goes away: the manager's own Dimension is
	// zeroed and CurrentToolTip cleared, whatever `from` is.
	virtual void MarkToRedraw(ToolTipManagerData & from);

	// Slot 3 (+0x0C): draws the current tip, after Process() when
	// `onSidebar` is exactly true.
	virtual void Draw(bool onSidebar);

	// Slot 4 (+0x10): the base only had a debug print here.
	virtual void DrawText(ToolTipManagerData & from);

	// Slot 5 (+0x14): the text of a tip that has no label. The base has
	// none.
	virtual WideChar const * GetToolTipText(unsigned id);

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

	// The first registered tip whose Bounds hold `point` (both edges
	// count: x in [X, X + Width], y in [Y, Y + Height]); null when none.
	ToolTip * FindFromPosition(Point2D const & point) const;

	// Fills CurrentToolTipData for the current tip: its text (the string
	// table's for a labelled tip, else GetToolTipText) and the mouse
	// position; a tip without text, or one Update() refuses, is dropped.
	// Whether a tip is current afterwards.
	bool Process();

	// Takes the current tip off the screen (MarkToRedraw), if there is one.
	void Hide();

	ToolTip * CurrentToolTip;  // +0x04
	void * hWnd;               // +0x08  HWND in the original
	bool IsActive;             // +0x0C
	Point2D CurrentMousePosition;           // +0x10
	ToolTipManagerData CurrentToolTipData;  // +0x18
	int ToolTipDelay;          // +0x228
	int LastToolTipDelay;      // +0x22C
	int ToolTipLifeTime;       // +0x230
	DynamicVectorClass<ToolTip *> ToolTips;  // +0x234 (Count at +0x244)
	IndexClass<ToolTip *> ToolTipIndex;      // +0x24C the registered tips by gadget id (table +0x24C, count +0x250, size +0x254, sorted +0x258, archive +0x25C)
};
