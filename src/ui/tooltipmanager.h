#pragma once

#include "core/basicstructures.h"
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

// The manager's tips by gadget id: the executable's IndexClass instantiation
// with an unsigned key (YRpp IndexClass<unsigned int, ToolTip *>), 0x14
// bytes, with its own copies of the three search functions (0x724FA0,
// 0x724FC0, 0x725070). It is its own struct here, not runtime/indexclass.h's
// template, because of a quirk only this instantiation has: the pairs are
// sorted with a SIGNED comparison of the ids (the comparator at 0x725040)
// and then searched with an UNSIGNED one, so once an id of 0x80000000 or
// more is in the table next to smaller ones a lookup can miss an id that is
// there. Gadget ids are small in the game.
struct ToolTipIndexClass
{
	struct Node
	{
		unsigned ID;     // +0x00
		ToolTip * Data;  // +0x04
	};

	ToolTipIndexClass() = default;
	// Frees the table (inlined in the manager's destructor 0x7240B0, where
	// the fields are zeroed after it: IndexClass::Clear).
	~ToolTipIndexClass();
	ToolTipIndexClass(ToolTipIndexClass const &) = delete;
	ToolTipIndexClass & operator=(ToolTipIndexClass const &) = delete;

	// Whether the pair found last has `id`.
	bool Is_Archive_Same(unsigned const & id) const;

	// Sorts the table when it is not sorted (which forgets the archive)
	// and binary-searches it for `id`; null for an empty table or an
	// absent id. Does not set the archive.
	Node * Search_For_Node(unsigned const & id);

	// The bare binary search of `count` sorted pairs at `table`.
	static Node * Search_Sorted(Node * table, int count, unsigned const & id);

	// qsort's comparator (0x725040, not a ledger function): 0 for equal
	// ids, else 1 when the left id is the greater as a SIGNED number and
	// -1 when not.
	static int Compare(void const * left, void const * right);

	Node * IndexTable = nullptr;  // +0x00
	int IndexCount = 0;           // +0x04
	int IndexSize = 0;            // +0x08
	bool IsSorted = false;        // +0x0C
	Node * Archive = nullptr;     // +0x10  the pair found last, or null
};

// Shows tool tips for the gadgets under the mouse after a delay. Only the
// members the converted functions touch are declared; names from YRpp's
// ToolTipManager.h. Converted from gamemd 0x724510 / 0x724520 / 0x724530 /
// 0x724540 / 0x724550 / 0x724560 / 0x724570 / 0x724C00 / 0x724A30 /
// 0x724AD0 / 0x724BE0 and the five slots after the destructor (0x724AA0,
// 0x724AB0, 0x724B80, 0x724BB0, 0x724BD0), and Add 0x724580, Remove
// 0x724730, Find 0x7248C0, the constructor 0x724000, SetState 0x7241A0 and
// ProcessMessage 0x724200 (the window timer and cursor through
// platform/wintimer.h), and the destructor 0x7240B0 (deleting 0x724C10,
// since wave 25a), which frees every tip in ToolTips: a test that puts a
// tip of its own there takes it out first.
class ToolTipManager
{
public:
	// The Win32 MSG the message pump hands ProcessMessage (0x1C bytes); only
	// Message and WParam are read. Field names from Win32. MERGE: the
	// shared one when the pump (0x5D4D50) is converted.
	struct WindowMessage
	{
		void * Window;      // +0x00 HWND
		unsigned Message;   // +0x04
		unsigned WParam;    // +0x08
		long LParam;        // +0x0C
		unsigned Time;      // +0x10
		Point2D Point;      // +0x14
	};

	// The id of the manager's window timer, 'TTIP'.
	static constexpr unsigned TimerID = 0x54544950;

	// Kept for tests: value-initialize it (`ToolTipManager tips{}`).
	ToolTipManager() = default;

	// The game's: for `window`, no current tip, inactive, a delay of 1000
	// milliseconds and a life time of 10000, no tips. LastToolTipDelay,
	// CurrentMousePosition and CurrentToolTipData are left alone.
	explicit ToolTipManager(void * window);

	// Slot 0 (0x7240B0, deleting 0x724C10): the window timer stopped
	// (KillTimer(hWnd, TimerID), whether it runs or not); a current tip
	// taken away through slot 2 (the class's own MarkToRedraw by then, also
	// in a derived manager); the index table freed and zeroed; every
	// non-null tip in ToolTips freed and ToolTips emptied (slot 3); then
	// the index's and ToolTips' own destructors.
	virtual ~ToolTipManager();

	// Switches the tips on or off; nothing when already so. Switching off
	// stops the window timer and takes a tip on screen away (slot 2). The
	// debug print of the new state is compiled out.
	void SetState(bool active);

	// What an active manager does with a window message: a mouse move
	// (re)starts the delay timer (ToolTipDelay) and takes a shown tip away;
	// with no delay, or while DebugCellTips is set, it looks at once. When
	// the delay timer (TimerID) goes off it stops; a tip on screen goes
	// away (its life time is over), otherwise the tip under the cursor
	// becomes current and, when Process() shows it, the timer runs for
	// ToolTipLifeTime. A button pressed or let go (left, right, middle)
	// stops the timer and takes a tip away. Anything else, or an inactive
	// manager: nothing.
	void ProcessMessage(WindowMessage const * message);

	// (?) A debug switch (the bool at 0xA8F7D8, toggled by
	// CursorPositionCommandClass::Execute 0x537EF0, read by 0x4AE4F0 which
	// then shows the cursor's cell coordinates as the map's tip): tips are
	// looked for on every mouse move, without the delay. Named by behavior.
	static bool DebugCellTips;

	// The game's tool tip manager (YRpp: CCToolTip::Instance; a CCToolTip,
	// derived from this class, not declared here). Null until the display
	// code makes it.
	static ToolTipManager * GameInstance; // 0x887368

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

	// Registers a copy of `tip` (a new 0x1C-byte block) under its
	// GadgetID. False when that id is registered already, when the copy
	// cannot be allocated or when ToolTips is full and cannot grow (the
	// copy is freed again). Quirk kept: when the index table cannot grow
	// the tip stays in ToolTips without an index entry and the answer is
	// still true, so Find and Remove never see it.
	bool Add(ToolTip const & tip);

	// Forgets the tip registered under `id` and frees it; when it is the
	// one on screen that goes away first (MarkToRedraw, slot 2). Nothing
	// for an id that is not registered.
	void Remove(unsigned id);

	// Whether a tip is registered under `id`; `out`, when not null,
	// receives a copy of it (all 0x1C bytes).
	bool Find(unsigned id, ToolTip * out);

	ToolTip * CurrentToolTip;  // +0x04
	void * hWnd;               // +0x08  HWND in the original
	bool IsActive;             // +0x0C
	Point2D CurrentMousePosition;           // +0x10
	ToolTipManagerData CurrentToolTipData;  // +0x18
	int ToolTipDelay;          // +0x228
	int LastToolTipDelay;      // +0x22C
	int ToolTipLifeTime;       // +0x230
	DynamicVectorClass<ToolTip *> ToolTips;  // +0x234 (Count at +0x244)
	ToolTipIndexClass ToolTipIndex;          // +0x24C the registered tips by gadget id (table +0x24C, count +0x250, size +0x254, sorted +0x258, archive +0x25C)
};
