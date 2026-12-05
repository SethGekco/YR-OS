#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

class ConvertClass;
class HouseClass;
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

	// 0x690F20: frees the name when there is one.
	~ScoreSoundClass();

	ScoreSoundClass(ScoreSoundClass const &) = delete;
	ScoreSoundClass & operator=(ScoreSoundClass const &) = delete;

	char * Name = nullptr; // +0x00
	void * Data = nullptr; // +0x04  not written by the converted code
	bool Loaded = false;   // +0x08
};

// (?) The old (RA2) score screen's state: the object the old presentation
// (Presentation, 0x68CD20) is a thiscall on. YR shows the campaign score
// through ScoreClass::Presentation (0x6C8E80) and no longer reaches the
// old screen, so nothing makes this object any more; its own constructor
// is the old presentation's prologue. Named by behavior (the campaign
// ScoreClass has no fields; this is another object).
class LegacyScoreClass
{
public:
	// (?) One line of the hall of fame (HALLFAME.DAT holds nine, 0x414
	// bytes, read and written whole). Named by behavior.
	struct HallOfFameEntry
	{
		char Name[0x68]; // +0x00  typed by Input_Name
		int Score;       // +0x68  the efficiency
		int Mission;     // +0x6C  ScenarioClass::TechLevel, the campaign mission's number
		int Side;        // +0x70  the player's country's SideIndex
	};

	// (?) The old score screen, the RA2 campaign's (0x68CD20; nothing in
	// the executable calls it). Its corner centres 640 by 400 on
	// DSurface::Hidden (X, Y); the mouse hidden (slot 3), the input queue
	// cleared (DoSomething) and the music changed to SCORE. SIDEFNT3.PAL
	// becomes MSFont::Palette (each byte moved up two bits) and its entry
	// 68 packed for the display unknown_18; a drawer of it (fonts) and
	// Work, a DSurface of Hidden's size cleared to 0 with SCORE.PCX drawn
	// on it; nine shapes read whole (never freed); the seven sound names
	// listed; the two fonts made; the animations emptied; SCORE.VQA
	// played; Work shown on Hidden and Alternate; Convert made. Then the
	// panels, each a shape's ten frames drawn on Hidden (Delay(4) after
	// each, kept on Work and Alternate), its title typed out (a
	// ScorePrintClass centred on its column, waited for): efficiency
	// (with the looping logo and the number), money, time, casualties
	// (with the bar graphs of Draw_Losses), then the hall of fame:
	// HALLFAME.DAT read when it exists, the player's line put in at the
	// rank found (see the quirks in the body), the nine lines typed; the
	// player's name asked for (Input_Name) when ranked, else
	// TXT_CLICK_CONTINUE and Wait_For_Key. The table is written back to
	// HALLFAME.DAT, the music stopped, everything made freed (the fields
	// cleared), Hidden cleared and shown and the music queue cleared.
	// Named by behavior.
	void Presentation();

	// (?) The hall of fame's name entry (0x68FBB0, with its part at
	// 0x68FD40): typed into `name` from its start, the cursor from (`x`,
	// `y`), until a key gives 13 (Enter). Each round: Wait_For_Focus's
	// work, then when a key waits (InputManagerClass Check, Get,
	// Key_Character) the game's callback and, with the cursor at x + 0x5A
	// or beyond, the rest of the queue dropped. Backspace (8): at x + 0x54
	// or beyond with a character other than a space under the cursor that
	// character is erased and a space typed in its place; otherwise the
	// last character is taken back (the cursor moves back its width and
	// one, its cell erased, the byte cleared, Play_Sound("Back")). A
	// character from 0x20 on (and that space) is typed while the cursor
	// plus Font's Width stays within x + 0x5A: what stands under the
	// cursor erased first when the character's width and one reach x +
	// 0x54, the byte and a NUL written, a ScorePrintClass of it at the
	// cursor (the narrow text read as 16-bit characters: quirk kept),
	// Play_Sound("Type"), and below x + 0x57 the cursor moved on by the
	// width and one (from there on each character replaces the last). An
	// erased cell is 16 rows from y + 1, put back from Work on Hidden and
	// Alternate. Then Blink_Cursor and Delay(1). Named by behavior.
	void Input_Name(char * name, int x, int y);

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

	// (?) The wait at the end of the old screen (0x68EC20; `unused` is
	// not read, `ret 4`): every round the input manager's DoSomething
	// (0x54F720) runs, in a modem game (GameMode 1 or 2) a heartbeat
	// packet (command 0x6A, NullModemClass::Response_Time, the session's
	// +0x28F8 low byte) goes out when more than 0x28 ticks of the tick
	// stopwatch (compared unsigned) passed since the last, one message is
	// read and dropped and the modem serviced, then Delay(1). After 20
	// rounds a key (InputManagerClass::Check) ends the wait, with one more
	// DoSomething; from the 21st round on DoSomething is no longer called
	// before the check. Named by behavior.
	void Wait_For_Key(int unused);

	// (?) A house's efficiency (0x68ED80; a __thiscall that does not read
	// `this`, here static): over every house allied both ways with `house`
	// or `house` itself, the counts of active building, vehicle, infantry
	// and aircraft types (remaining) and the killed buildings and units
	// (taken with remaining as the total); the build economy remaining /
	// total and the money economy Available_Money / (StartingCredits +
	// HarvestedCredits), each a float (0 when the divisor is not above 0),
	// summed, times 0.5 and 100, truncated. The executable's Debug::Log
	// lines are dropped. Named by behavior.
	static int Efficiency(HouseClass * house);

	// (?) The two bar graphs of losses (0x68EF20): the killed buildings
	// and units of the houses allied both ways with
	// HouseClass::CurrentPlayer (and the player's own) against the rest's,
	// the buildings at 0xE3 and the units at 0x11B; the player's bar first
	// when the player's country is of side 0, second otherwise. The
	// Debug::Log lines are dropped. Named by behavior.
	void Draw_Losses();

	// (?) The player's money (Available_Money, "%d" through sprintf)
	// typed out by a ScorePrintClass in Font at (X + 0x24E less 12 a
	// character, Y + 0xD6), added to Animations (AddItem in line); then
	// Delay(1) while it is in the list (0x68F8A0). Quirk: the text is
	// narrow but the animation reads it as 16-bit characters. No caller in
	// the executable. Named by behavior.
	void Print_Money();

	// (?) `seconds` as hours:minutes:seconds ("%02ld:%02ld:%02ld", more
	// than 99 hours shown as 99:59:59) typed out by a ScorePrintClass in
	// TimeFont, centred on X + 0x21E (half the text width, rounded toward
	// zero, to the left) at Y + 0x142, added to Animations; then Delay(1)
	// while it is in the list (0x68F9B0). Named by behavior.
	void Print_Time(unsigned int seconds);

	// (?) `value`, at most `limit`, formatted by `format` (swprintf into a
	// 0x40-character stack buffer) and printed in Font on `surface` with
	// its bottom at `y` (Print, frame offset 2); answers the rectangle
	// (x, y less Font's Height, the text width, the Height) (0x68FB10).
	// No caller in the executable. Named by behavior.
	RectangleStruct Print_Number(Surface * surface, WideChar const * format, int value, int limit, int x, int y);

	int X = 0;                        // +0x00  the screen's corner: (width - 640) / 2
	int Y = 0;                        // +0x04  (height - 400) / 2
	Surface * Work = nullptr;         // +0x08  the bars' surface, handed to the animations
	ScoreFontClass * Font = nullptr;  // +0x0C
	ScoreFontClass * TimeFont = nullptr; // +0x10 (?) the time line's font (Print_Time)
	ConvertClass * Convert = nullptr; // +0x14 (?) the panels' shapes' drawer (MSFont::Palette on the primary surface)
	int unknown_18 = 0;               // +0x18  SIDEFNT3.PAL's entry 68 packed for the display (Presentation)
	DynamicVectorClass<ScoreAnimClass *> Animations; // +0x1C
	DynamicVectorClass<ScoreSoundClass *> Sounds;    // +0x34
};
