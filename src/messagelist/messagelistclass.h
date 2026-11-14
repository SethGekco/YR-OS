#pragma once

#include "core/basicstructures.h"

class TextLabelClass;

// (?) The stopwatch the wall-clock deadlines of the messages and the menus
// are read from: the system timer's ticks (16 ms each) gathered while it
// runs. The three words at 0x887338; the executable has no name for it and
// YRpp none either, so the names are chosen by behavior. The static
// initializer 0x40EBD0 starts it when the program starts.
struct TickStopwatch
{
	int Started = -1;     // +0x00  the system timer when it was last started; -1 while it stands
	// +0x04: the (empty) system timer object the reading is asked of
	int Accumulated = 0;  // +0x08  the ticks gathered before `Started`

	// The reading (0x5F1390; most users inline it): the gathered ticks,
	// plus the system timer's ticks since `Started` while it runs.
	int Value() const;

	static TickStopwatch Instance; // 0x887338
};

// The lines of chat and event text over the tactical view and the line
// being typed (YRpp MessageListClass.h; 0x149C bytes). The lines are a
// list of text labels; each has a deadline on the tick stopwatch in its
// UserData1 (0: stays), the caller's id in UserData2 and one of fourteen
// text buffers of the list. Converted: 0x5D39D0-0x5D3A60, 0x5D3F60,
// 0x5D3F90, 0x5D41E0, 0x5D41F0, 0x5D4400-0x5D4430 and 0x5D4AA0-0x5D4BF0.
// AddMessage (messagelistadd.cpp) and Draw are converted too.
class MessageListClass
{
public:
	enum { MaxMessages = 14, BufferLength = 162 };

	MessageListClass();
	// Init with everything zero and a width of 640: every label deleted.
	~MessageListClass();

	// Empties the list and sets it up at (x, y) for at most `maxMessages`
	// lines (capped at 14) of `maxCharacters` characters (capped at 112).
	// (editX, editY) is where the typed line goes; -1 in either puts it at
	// the top of the list, the lines moving down for it. `height` is
	// ignored: a line is always 19 pixels high. The overflow window is
	// pulled inside the line (end below `maxCharacters`, start below the
	// end). The stored width is `width` - 8.
	void Init(int x, int y, int maxMessages, int maxCharacters, int height, int editX, int editY,
		int enableOverflow, int overflowStart, int overflowEnd, int width);

	// The text / the label of the first line with this id, or null.
	WideChar * GetMessage(int id) const;
	TextLabelClass * GetLabel(int id) const;

	// Gives the typed line the keyboard / whether it has it (false when
	// nothing is being typed).
	void SetEditFocus() const;
	bool HasEditFocus() const;

	// The typed text, after the prompt.
	WideChar * GetEditBuffer();
	// Recolours the typed line; nothing when none is being typed.
	void SetEditColor(int colorSchemeIndex);

	// Deletes every line whose deadline has passed on the tick stopwatch
	// and frees its buffer; 1 when one went (the rest are moved up), else
	// 0.
	int Manage();

	// The lines, plus one for a typed line that sits at the top.
	int NumMessages() const;
	// Stores `width` - 8 and gives it to every line and the typed line.
	void SetWidth(int width);

	// Cuts the first characters off `source` into `dest` (null: dropped):
	// up to the first (`scanDirection` 0) or the last (otherwise) blank or
	// control character among characters `minCharacters`..`maxCharacters`
	// (counted from 1, the end no further than the text), that character
	// included, or `minCharacters` when there is none. Answers the count
	// cut; 0 and nothing done when `minCharacters` is below 1.
	int TrimMessage(WideChar * dest, WideChar * source, int minCharacters, int maxCharacters,
		int scanDirection);

	// Adds a line: "name:" (when a name is given) and as much of `message`
	// as fits the list's width less eight pixels (whole words, at most
	// 111 characters); what is left over follows on lines of its own,
	// added silently. A full list loses its first line. The line gets the
	// colour scheme, `style` with bit 0x8000 set, the caller's `id`, a
	// deadline `timeout` ticks from now on the tick stopwatch (-1: it
	// stays) and one of the fourteen text buffers. Unless `silent` (YRpp:
	// SinglePlayer) the rules' IncomingMessage sound plays and the line
	// types itself out (in a LAN or Internet game only with that kind's
	// flag, SessionClass::AnimateLanMessages / AnimateInternetMessages). Answers the label of the first line; null for no text,
	// no font, no room beside the name, a full list without a first line,
	// or no free buffer.
	TextLabelClass * AddMessage(WideChar const * name, int id, WideChar const * message, int colorSchemeIndex,
		unsigned style, int timeout, bool silent);

	// Adds `message` to the end of the first line with this id that starts
	// with `name` (only with EnableOverflow; null name or message: 0). When
	// the two together reach MaxCharacters, as many characters come off the
	// front of the old text (TrimMessage, to a word break) as are too many;
	// otherwise words come off its front (ten characters or more each
	// time) while the whole line would be as wide as the list or wider.
	// The line's deadline becomes `timeout` ticks from now (-1: it stays).
	// 1 when a line took the text, else 0.
	int ConcatMessage(WideChar const * name, int id, WideChar const * message, int timeout);

	// Stacks the lines downwards from the list's Y, one line lower when a
	// typed line sits at the top.
	void ComputeY();

	// Draws the typed line (when one is being typed; the mouse hidden
	// meanwhile) with the cursor character behind its text while there is
	// room for one more character and the line has the keyboard, then
	// every line of the list.
	void Draw();

	TextLabelClass * MessageList = nullptr;        // +0x00
	Point2D MessagePos = {0, 0};                   // +0x04
	int MaxMessageCount = 0;                       // +0x0C
	int MaxCharacters = 0;                         // +0x10
	int Height = 0;                                // +0x14
	bool EnableOverflow = false;                   // +0x18
	bool IsEdit = false;                           // +0x19
	bool AdjustEdit = false;                       // +0x1A
	Point2D EditPos = {0, 0};                      // +0x1C
	TextLabelClass * EditLabel = nullptr;          // +0x24
	WideChar EditBuffer[BufferLength];             // +0x28
	WideChar OverflowBuffer[BufferLength];         // +0x16C
	unsigned EditCurrentPos = 0;                   // +0x2B0
	unsigned EditInitialPos = 0;                   // +0x2B4
	WideChar CursorCharacter = 0;                  // +0x2B8
	int OverflowStart = 0;                         // +0x2BC
	int OverflowEnd = 0;                           // +0x2C0
	int Width = 0;                                 // +0x2C4
	WideChar MessageBuffers[MaxMessages][BufferLength]; // +0x2C8
	WideChar BufferAvail[MaxMessages];             // +0x1480  1: the buffer of that index is free

	static MessageListClass Instance; // 0xA8BC60
};
