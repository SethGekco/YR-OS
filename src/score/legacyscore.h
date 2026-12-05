#pragma once

#include "runtime/vectorclass.h"

class ScoreAnimClass;
class ScoreFontClass;
class Surface;

// (?) A sound of the old score screen's list (0xC bytes, no vtable): its
// name, kept only when there is a sound device. Named by behavior.
class ScoreSoundClass
{
public:
	// Every field cleared, then, with a sound device (Audio::HasDevice),
	// Name a copy of `name` (_strdup). `unused` is not read (`ret 8`).
	// gamemd 0x690EF0 ScoreSoundClass::ScoreSoundClass(char const *, int) (?)
	ScoreSoundClass(char const * name, int unused);

	// Not a game function: 0x690F20 (outside the ledger) frees the name.
	~ScoreSoundClass();

	ScoreSoundClass(ScoreSoundClass const &) = delete;
	ScoreSoundClass & operator=(ScoreSoundClass const &) = delete;

	char * Name = nullptr; // +0x00
	void * Data = nullptr; // +0x04  not written by the converted code
	bool Loaded = false;   // +0x08
};

// (?) The old (RA2) score screen's state: the object the old presentation
// (0x68CD20, outside the ledger) is a thiscall on. YR shows the campaign
// score through ScoreClass::Presentation (0x6C8E80) and no longer reaches
// the old screen, so nothing makes this object any more; its own
// constructor is the old presentation's prologue. Named by behavior (the
// campaign ScoreClass has no fields; this is another object).
class LegacyScoreClass
{
public:
	// The bar graph of two counts (the RA2 screen's casualties and
	// buildings, one bar each): `first` at the screen's X + `xOffset`,
	// `second` 0x84 to its right, both standing on the screen's Y + 0xF4.
	// The bars are 15 wide, three stripes each painted on Work
	// (FillRectTrans, slot 7: 4 pixels at opacity 25, 7 at 50, 4 at 25;
	// first in (0xFD, 0xB5, 0x1C), second in (0xFA, 0x1C, 0x1C)); the
	// larger count gets 140 rows and the other its share (count * 140 /
	// larger, a larger of 0 taken as 1), or 5 rows a unit when the larger
	// is below 20. Then, two rows a round from 1 to the taller bar (each
	// round one Delay tick), each bar grows on DSurface::Hidden (copied
	// from Work, from the bottom up) with its count above it counting up
	// (count * rows / tallest, at most the count; "%d" through Font's
	// Print, slot 3, frame offset 2) while the last round's label is
	// copied away from DSurface::Alternate; a finished bar shows its
	// count. With a sound device the sound list is searched for
	// "BarGraph" (_stricmp) each round and the answer is not used. At the
	// end both bars and counts are put on Alternate too, and Delay waits
	// 20 ticks. Integer arithmetic wraps as the executable's.
	// gamemd 0x68F060 LegacyScoreClass::Draw_Bar_Graph(int, int, int) (?)
	void Draw_Bar_Graph(int first, int second, int xOffset);

	// (?) The blinking cursor of the old screen's name entry at (`x`, `y`
	// + 14), an 11 by 1 line on DSurface::Hidden: a cursor at another `x`
	// than the last one's (LastCursorX, 0 at first) is erased from
	// DSurface::Alternate (slot 2) first. While CursorShown the cursor is
	// drawn (slot 12, x to x + 10 in unknown_18's colour), otherwise its
	// place is copied from Work. Every 5 system ticks (a timer started on
	// the first call with none left) CursorShown flips. No caller in the
	// executable. Named by behavior.
	// gamemd 0x68FFE0 LegacyScoreClass::Blink_Cursor(int, int) (?)
	void Blink_Cursor(int x, int y);

	// (?) Blink_Cursor's state, static in the executable (only it reads
	// them): the last cursor's x (0xB05588) and whether the cursor is
	// drawn now (0xB05560). Named by behavior.
	static int LastCursorX;
	static int CursorShown;

	// `ticks` rounds (at least one) of: the animations' round
	// (Animate_Score_Objs), the screen's 640 by 400 at (X, Y) of
	// DSurface::Hidden shown on DSurface::Primary at the same place in the
	// game window's client area (GetClientRect, ClientToScreen; the mouse,
	// WWMouseClass::Instance when there is one, hidden from Hidden around
	// the copy: slots 15 and 16), then a wait of one system tick (16 ms)
	// pumping the game (Game::CallBack, Message_Pump, Sleep(0)). While the
	// game window is in the background (DSurface::IsFocused clear) the
	// tick's timer is stopped and, unless the focus is back by then, the
	// animations are paused (slot 1), the wait sleeps half a second at a
	// time pumping messages until the focus returns, the animations are
	// resumed (slot 2) and the timer started again.
	// gamemd 0x690160 LegacyScoreClass::Delay(int) (?)
	void Delay(int ticks);

	// The animations' round: ScorePrintClass::Printing cleared; a pending
	// redraw of the shell (MSEngine::RedrawPending, cleared) fills Hidden
	// with 0 (slot 6) and copies Alternate over it whole (slot 1); then
	// every animation updates (slot 3, with Work) and one that finished is
	// deleted (slot 0) and taken out of the list. Quirk kept: the one that
	// moved into its place is not updated in this round.
	// gamemd 0x690360 LegacyScoreClass::Animate_Score_Objs() (?)
	void Animate_Score_Objs();

	// (?) `anim` added to Animations (DynamicVectorClass::AddItem in line:
	// false when the list is full and cannot grow). Named by behavior;
	// nothing calls it.
	bool Add_Animation(ScoreAnimClass * anim);

	// (?) `anim` is not in Animations (FindItemIndex through the vector's
	// vtable answers -1). The old presentation (0x68CD20) asks it. Named
	// by behavior.
	bool Lacks_Animation(ScoreAnimClass * anim) const;

	// (?) The page shown: the hidden surface's 640 x 400 at (X, Y) copied
	// to the primary surface at the window's client corner plus (X, Y),
	// the mouse hidden around it (WWMouseClass slots 15 and 16), as Delay
	// does in line. Named by behavior; nothing calls it.
	void Copy_To_Screen();

	// (?) While the game's window has no focus (DSurface::IsFocused):
	// every animation paused (slot 1), the messages pumped every 500 ms
	// until the focus is back, then every animation resumed (slot 2); as
	// Delay does in line. Named by behavior; nothing calls it.
	void Wait_For_Focus();

	// (?) The sound named `name` looked for among Sounds (_stricmp) when
	// there is a name and a sound device (Audio::HasDevice); nothing is
	// done with it (the playing is not in the executable either). Named
	// by behavior; nothing calls it.
	void Play_Sound(char const * name);

	int X = 0;                        // +0x00  the screen's corner: (width - 640) / 2
	int Y = 0;                        // +0x04  (height - 400) / 2
	Surface * Work = nullptr;         // +0x08  the bars' surface, handed to the animations
	ScoreFontClass * Font = nullptr;  // +0x0C
	int unknown_10 = 0;               // +0x10
	int unknown_14 = 0;               // +0x14
	int unknown_18 = 0;               // +0x18  a colour the old presentation packs
	DynamicVectorClass<ScoreAnimClass *> Animations; // +0x1C
	DynamicVectorClass<ScoreSoundClass *> Sounds;    // +0x34
};
