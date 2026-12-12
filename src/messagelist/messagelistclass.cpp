#include "messagelist/messagelistclass.h"

#include "runtime/fixes.h"
#include "runtime/systemtimer.h"
#include "ui/textlabelclass.h"

#include <cstdint>
#include <cstring>

// gamemd 0x40EBD0 TickStopwatch::Instance initializer (?)
// gamemd 0x40EC00 TickStopwatch::Instance exit routine (?)
// Running from the start of the program with nothing gathered; the clock
// word is not written. Its exit routine (0x40EC00) is a lone ret.
TickStopwatch TickStopwatch::Instance = {static_cast<int>(SystemTimer::GetTime()), {}, 0};

// gamemd 0x5F1390 TickStopwatch::Value() const (?)
int TickStopwatch::Value() const
{
	int ticks = Accumulated;
	if (Started != -1) {
		ticks += static_cast<int>(SystemTimer::GetTime()) - Started;
	}
	return ticks;
}

MessageListClass MessageListClass::Instance;

namespace
{

// The next line of the list (slot 1 of the label, as a label).
TextLabelClass * NextLabel(TextLabelClass const * label)
{
	return static_cast<TextLabelClass *>(label->GetNext());
}

} // namespace

// gamemd 0x5D39D0 MessageListClass::MessageListClass()
MessageListClass::MessageListClass()
{
	// The members' initializers are the zeroes the constructor stores; of
	// the buffers it only empties the typed line and the overflow line and
	// marks the fourteen message buffers free.
	EditBuffer[0] = 0;
	OverflowBuffer[0] = 0;
	for (WideChar & available : BufferAvail) {
		available = 1;
	}
	// Not in the original: the rest of the buffers is left as the memory
	// was (the one instance is static, so zero). Cleared here so a list
	// built anywhere reads the same.
	std::memset(EditBuffer + 1, 0, sizeof(EditBuffer) - sizeof(WideChar));
	std::memset(OverflowBuffer + 1, 0, sizeof(OverflowBuffer) - sizeof(WideChar));
	std::memset(MessageBuffers, 0, sizeof(MessageBuffers));
}

// gamemd 0x5D3A40 MessageListClass::~MessageListClass()
MessageListClass::~MessageListClass()
{
	Init(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 640);
}

// gamemd 0x5D3A60 MessageListClass::Init(int, int, int, int, int, int, int, int, int, int, int)
void MessageListClass::Init(int x, int y, int maxMessages, int maxCharacters, int /*height*/, int editX,
	int editY, int enableOverflow, int overflowStart, int overflowEnd, int width)
{
	Width = width - 8;
	// (A debug print of the width, 0x4068E0, is dropped.)

	// Every line leaves the list and is deleted.
	while (MessageList != nullptr) {
		TextLabelClass * const label = MessageList;
		MessageList = static_cast<TextLabelClass *>(label->Remove());
		delete label;
	}
	for (WideChar & available : BufferAvail) {
		available = 1;
	}
	if (IsEdit) {
		if (EditLabel != nullptr) {
			delete EditLabel;
		}
		EditLabel = nullptr;
	}

	MessageList = nullptr;
	MessagePos.X = x;
	MessagePos.Y = y;
	MaxMessageCount = maxMessages;
	if (maxMessages > MaxMessages) {
		MaxMessageCount = MaxMessages;
	}
	MaxCharacters = maxCharacters;
	if (maxCharacters > 0x70) {
		MaxCharacters = 0x70;
	}
	// Quirk kept: the `height` argument is never read; a line is 19 pixels.
	Height = 0x13;
	// Only the low byte of the argument is stored.
	EnableOverflow = static_cast<char>(enableOverflow) != 0;
	IsEdit = false;
	if (editX == -1 || editY == -1) {
		AdjustEdit = true;
		EditPos.X = x;
		EditPos.Y = y;
	} else {
		AdjustEdit = false;
		EditPos.X = editX;
		EditPos.Y = editY;
	}
	EditLabel = nullptr;
	EditBuffer[0] = 0;
	OverflowBuffer[0] = 0;
	EditCurrentPos = 0;
	EditInitialPos = 0;
	CursorCharacter = 0;
	OverflowStart = overflowStart;
	OverflowEnd = overflowEnd;
	if (MaxCharacters <= overflowEnd) {
		OverflowEnd = MaxCharacters - 1;
	}
	if (OverflowEnd <= overflowStart) {
		OverflowStart = OverflowEnd - 1;
	}
}

// gamemd 0x5D3F60 MessageListClass::GetMessage(int)
WideChar * MessageListClass::GetMessage(int id) const
{
	for (TextLabelClass * label = MessageList; label != nullptr; label = NextLabel(label)) {
		if (reinterpret_cast<std::intptr_t>(label->UserData2) == id) {
			return label->Text;
		}
	}
	return nullptr;
}

// gamemd 0x5D3F90 MessageListClass::GetLabel(int)
TextLabelClass * MessageListClass::GetLabel(int id) const
{
	for (TextLabelClass * label = MessageList; label != nullptr; label = NextLabel(label)) {
		if (reinterpret_cast<std::intptr_t>(label->UserData2) == id) {
			return label;
		}
	}
	return nullptr;
}

// gamemd 0x5D41E0 MessageListClass::SetEditFocus()
void MessageListClass::SetEditFocus() const
{
	if (IsEdit) {
		EditLabel->SetFocus();
	}
}

// gamemd 0x5D41F0 MessageListClass::HasEditFocus()
bool MessageListClass::HasEditFocus() const
{
	if (IsEdit) {
		return EditLabel->IsFocused();
	}
	return false;
}

// gamemd 0x5D4400 MessageListClass::GetEditBuffer()
WideChar * MessageListClass::GetEditBuffer()
{
	return EditBuffer + EditInitialPos;
}

// gamemd 0x5D4410 MessageListClass::SetEditColor(int)
void MessageListClass::SetEditColor(int colorSchemeIndex)
{
	if (IsEdit) {
		EditLabel->ColorSchemeIndex = colorSchemeIndex;
	}
}

// gamemd 0x5D4430 MessageListClass::Manage()
int MessageListClass::Manage()
{
	int changed = 0;
	TextLabelClass * label = MessageList;
	if (label == nullptr) {
		return 0;
	}
	do {
		TextLabelClass * next;
		// The deadline lives in the pointer-sized UserData1 as a signed
		// tick count; 0 means the line stays.
		int const deadline = static_cast<int>(reinterpret_cast<std::intptr_t>(label->UserData1));
		if (deadline != 0 && TickStopwatch::Instance.Value() > deadline) {
			next = NextLabel(label);
			MessageList = static_cast<TextLabelClass *>(label->Remove());
			for (int i = 0; i < MaxMessages; ++i) {
				if (label->Text == MessageBuffers[i]) {
					BufferAvail[i] = 1;
				}
			}
			delete label;
			changed = 1;
		} else {
			next = NextLabel(label);
		}
		label = next;
	} while (label != nullptr);

	if (changed != 0) {
		ComputeY(); // inlined in the executable
	}
	return changed;
}

// gamemd 0x5D4AA0 MessageListClass::NumMessages()
int MessageListClass::NumMessages() const
{
	int count = 0;
	for (TextLabelClass * label = MessageList; label != nullptr; label = NextLabel(label)) {
		++count;
	}
	if (IsEdit && AdjustEdit) {
		++count;
	}
	return count;
}

// gamemd 0x5D4AD0 MessageListClass::SetWidth(int)
void MessageListClass::SetWidth(int width)
{
	width -= 8;
	Width = width;
	// (A debug print of the width, 0x4068E0, is dropped.)
	for (TextLabelClass * label = MessageList; label != nullptr; label = NextLabel(label)) {
		label->PixWidth = width;
	}
	if (IsEdit) {
		EditLabel->PixWidth = width;
	}
}

// gamemd 0x5D4B20 MessageListClass::TrimMessage(wchar_t*, wchar_t*, int, int, int)
int MessageListClass::TrimMessage(WideChar * dest, WideChar * source, int minCharacters,
	int maxCharacters, int scanDirection)
{
	if (minCharacters < 1) {
		return 0;
	}
	int length = 0;
	while (source[length] != 0) {
		++length;
	}
	if (length < maxCharacters) {
		maxCharacters = length;
	}

	// The cut falls after the first (or last) character below 0x21 that is
	// not the terminator, within the window; with none it is the minimum.
	int cut = minCharacters;
	if (scanDirection == 0) {
		for (int n = minCharacters; n <= maxCharacters; ++n) {
			WideChar const c = source[n - 1];
			if (c != 0 && c < 0x21) {
				cut = n;
				break;
			}
		}
	} else {
		for (int n = maxCharacters; n >= minCharacters; --n) {
			WideChar const c = source[n - 1];
			if (c != 0 && c < 0x21) {
				cut = n;
				break;
			}
		}
	}

	// A minimum beyond the text: the executable copies `cut` characters
	// all the same (the terminator and what lies behind it), then moves
	// `length - cut + 1` characters: none for a minimum one past the
	// text, and a negative count (a move of four gigabytes, a fault)
	// beyond that.
	if constexpr (Fixes::Enabled) {
		// FIX TrimMessagePastText: for a minimum more than one past the
		// text the executable copies what lies behind the terminator and
		// moves a negative count of characters (four gigabytes, a fault);
		// this answers as for a minimum one past it: `dest` reads as the
		// whole text, the source is left as it was.
		if (cut > length + 1) {
			if (dest != nullptr) {
				std::memcpy(dest, source, static_cast<std::size_t>(length + 1) * sizeof(WideChar));
			}
			return cut;
		}
	}

	if (dest != nullptr) {
		std::memcpy(dest, source, static_cast<std::size_t>(cut) * sizeof(WideChar));
		dest[cut] = 0;
	}
	// The rest and its terminator move to the front (the byte count as the
	// executable's 32-bit arithmetic forms it).
	std::memmove(source, source + cut, static_cast<std::size_t>(static_cast<unsigned>((length - cut + 1) * 2)));
	return cut;
}

// gamemd 0x5D4BF0 MessageListClass::ComputeY()
void MessageListClass::ComputeY()
{
	int y = (IsEdit && AdjustEdit) ? Height + MessagePos.Y : MessagePos.Y;
	for (TextLabelClass * label = MessageList; label != nullptr; label = NextLabel(label)) {
		label->Y = y;
		y += Height;
	}
}

#include "bitfont/bitfont.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "drawing/textprint.h"
#include "graphics/surface.h"
#include "ui/wwmouseclass.h"

// gamemd 0x5D49A0 MessageListClass::Draw()
void MessageListClass::Draw()
{
	// The cursor as a one-character text, printed as a format (a '%' cursor
	// would be read as a conversion, as in the executable).
	WideChar cursor[2] = {0, 0};
	if (IsEdit) { // +0x19
		WWMouseClass::Instance->HideCursor(); // slot 3 on 0x887640
		EditLabel->Draw(true); // +0x24, slot 27
		// The executable hands the label's style (+0x2C) to the font getter,
		// which takes no notice of it.
		int const width = Drawing::GetFont()->GetTextWidth(EditLabel->Text, 0); // 0x4A60D0, 0x433ED0; +0x30
		if (CursorCharacter != 0 // +0x2B8
			&& static_cast<int>(EditCurrentPos - EditInitialPos) < MaxCharacters - 1 // +0x2B0, +0x2B4, +0x10
			&& EditLabel->IsFocused()) { // slot 22
			cursor[0] = CursorCharacter;
			Point2D const at{EditLabel->X + width, EditLabel->Y}; // +0x0C, +0x10
			RectangleStruct bounds;
			Point2D printed;
			Fancy_Text_Print_Wide(&printed, cursor, DSurface::Temp, DSurface::Temp->GetRect(&bounds), &at, // 0x4A61C0; 0x887314, slot 30
				ColorScheme::Array.Items[EditLabel->ColorSchemeIndex], nullptr, EditLabel->Style); // 0xB054D4; +0x34
		}
		WWMouseClass::Instance->ShowCursor(); // slot 4
	}
	if (MessageList != nullptr) {
		MessageList->DrawAll(true); // slot 11
	}
}

// gamemd 0x48C600 TickStopwatch::InstanceValue() (?)
int TickStopwatch::InstanceValue()
{
	return Instance.Value(); // 0x5F1390's steps on 0x887338 .. 0x887340, in line
}
