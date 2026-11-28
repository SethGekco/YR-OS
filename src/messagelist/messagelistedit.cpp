// MessageListClass: the typed line (wave 18a, foundation pass).

#include "messagelist/messagelistclass.h"

#include "bitfont/bitfont.h"
#include "drawing/drawing.h"
#include "runtime/fixes.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/textlabelclass.h"

#include <cstring>
#include <new>

namespace {

// The empty wide string at 0x887734.
WideChar const EmptyPrompt[1] = {0};

// The next line of the list (slot 1 of the label, as a label).
TextLabelClass * NextLabel(TextLabelClass const * label)
{
	return static_cast<TextLabelClass *>(label->GetNext());
}

} // namespace

// gamemd 0x5D4210 MessageListClass::AddEdit(int, TextPrintType, wchar_t*, char, int)
TextLabelClass * MessageListClass::AddEdit(int colorSchemeIndex, unsigned style, WideChar const * prompt,
	char cursorCharacter, int width)
{
	if (IsEdit) { // +0x19
		EditLabel->SetFocus(); // +0x24, slot 20
		return nullptr;
	}
	if (AdjustEdit) { // +0x1A
		// NumMessages inlined (the typed line's own count is 0 here: none
		// is up); one more for the typed line.
		int count = 0;
		for (TextLabelClass * label = MessageList; label != nullptr; label = NextLabel(label)) {
			++count;
		}
		if (IsEdit && AdjustEdit) {
			++count;
		}
		if (count + 1 > MaxMessageCount) { // +0x0C
			TextLabelClass * const first = MessageList; // +0x00
			// FIX MessageListEditNoLine: with no line and no room at all (a
			// MaxMessageCount of 0 or less) the executable calls Remove
			// (slot 9) through a null label; this removes nothing then.
			if (!Fixes::Enabled || first != nullptr) {
				MessageList = static_cast<TextLabelClass *>(first->Remove()); // slot 9
				for (int i = 0; i < MaxMessages; ++i) {
					if (first->Text == MessageBuffers[i]) { // +0x30; +0x2C8
						BufferAvail[i] = 1; // +0x1480
					}
				}
				delete first; // slot 0 with 1
			}
		}
	}
	WideChar const * const text = prompt != nullptr ? prompt : EmptyPrompt; // 0x887734
	CursorCharacter = static_cast<WideChar>(static_cast<short>(static_cast<signed char>(cursorCharacter))); // +0x2B8, movsbw
	std::memset(EditBuffer, 0, sizeof(EditBuffer)); // +0x28, 0x51 dwords
	// wcscpy (0x7CA489); the original has no bound, a prompt is short.
	int length = 0;
	while (text[length] != 0 && length < BufferLength - 1) {
		EditBuffer[length] = text[length];
		++length;
	}
	EditBuffer[length] = 0;
	OverflowBuffer[0] = 0; // +0x16C
	// wcslen (0x7CA405) of the prompt: where the typing starts.
	int promptLength = 0;
	while (text[promptLength] != 0) {
		++promptLength;
	}
	EditInitialPos = static_cast<unsigned>(promptLength); // +0x2B4
	EditCurrentPos = static_cast<unsigned>(promptLength); // +0x2B0
	// operator new (0x7C8E17, 0x4C bytes) and the constructor 0x72A440.
	TextLabelClass * const label = new (std::nothrow) TextLabelClass(EditBuffer, EditPos.X, EditPos.Y, // +0x1C, +0x20
		colorSchemeIndex, style | 0x8000u);
	EditLabel = label;
	// FIX MessageListEditNoMemory: the executable stores the width through
	// the block without checking it (a null write when operator new
	// fails); this skips the store then.
	if (!Fixes::Enabled || label != nullptr) {
		label->PixWidth = width > 0 ? width : Width; // +0x38; +0x2C4
	}
	if (EditLabel != nullptr) {
		IsEdit = true;
		EditLabel->SetFocus(); // slot 20
	} else {
		IsEdit = false;
	}
	OwnerDraw::EnableIME(); // 0x778180
	if (AdjustEdit) {
		ComputeY(); // inlined: the lines below the typed one
		--MaxMessageCount;
	}
	return EditLabel;
}

// gamemd 0x5D4390 MessageListClass::RemoveEdit()
void MessageListClass::RemoveEdit()
{
	OwnerDraw::DisableIME(); // 0x7781A0
	if (!IsEdit) { // +0x19
		return;
	}
	IsEdit = false;
	// Quirk kept: EditLabel keeps the deleted label's address; nothing
	// reads it until AddEdit makes the next one (every reader checks
	// IsEdit first).
	if (EditLabel != nullptr) { // +0x24
		delete EditLabel; // slot 0 with 1
	}
	OwnerDraw::IMEStub(); // 0x778170
	if (AdjustEdit) { // +0x1A
		ComputeY(); // inlined: the lines move up (no typed line now)
		++MaxMessageCount; // +0x0C
	}
}

// gamemd 0x5D4510 MessageListClass::Input(int&, int)
int MessageListClass::Input(unsigned & key, int defaultInput)
{
	int result = 0;
	// Only the low word of the default character is compared and used.
	unsigned const defaultCharacter = static_cast<unsigned>(defaultInput) & 0xFFFFu;
	if (defaultCharacter == 0) {
		unsigned const value = key;
		if (value == 0) {
			return 0;
		}
		// A mouse button (1 left, 2 right; 0x800 its release): the right
		// one ends the typed line; the key stays.
		unsigned const button = value & ~0x800u;
		if (button == 1 || button == 2) {
			if ((value & 2) == 0 || !IsEdit) {
				return 0;
			}
			RemoveEdit(); // inlined
			return 2;
		}
	}
	if (!IsEdit) {
		return 0;
	}
	unsigned character;
	if (defaultCharacter == 0) {
		// The character the key types (0x54F530 on 0x87F770).
		unsigned char const typed = InputManagerClass::Instance->Key_Character(key);
		character = typed;
		unsigned const value = key;
		if ((value & 0x1000) != 0 && character >= '0' && character <= '9') {
			// A shifted digit: the shift bit comes off the key.
			key = value & ~0x1000u;
		} else if ((value & 0x1000) == 0 && (value & 0x8000) == 0 && character >= 0x20) {
			// A printable character without shift or alt.
		} else {
			unsigned const low = value & 0xFF;
			if (low != 0x0D && low != 0x08 && low != 0x1B && typed != 0x08) {
				key = 0;
				return 0;
			}
		}
	} else {
		character = defaultCharacter;
	}

	int const initial = static_cast<int>(EditInitialPos); // +0x2B4
	switch (character) {
	case 0x08: // backspace
		// Quirk kept: a key of exactly 8 takes nothing off (the character
		// comes from another key, Key_Character's 0x24, or the default).
		if (key != 8 && static_cast<int>(EditCurrentPos) > initial) { // +0x2B0
			--EditCurrentPos;
			EditBuffer[EditCurrentPos] = 0;
			result = 2;
		}
		key = 0;
		EditLabel->SetFocus(); // slot 20
		return result;

	case 0x0D: { // enter
		if (static_cast<int>(EditCurrentPos) < initial) {
			EditCurrentPos = static_cast<unsigned>(initial);
		}
		// To the end of the text, at most MaxCharacters - 1 past the prompt.
		while (EditBuffer[EditCurrentPos] != 0
			&& static_cast<int>(EditCurrentPos) - initial < MaxCharacters - 1) { // +0x10
			++EditCurrentPos;
		}
		if (static_cast<int>(EditCurrentPos) == initial) {
			RemoveEdit(); // inlined
			key = 0;
			return 2;
		}
		if (static_cast<int>(EditCurrentPos) - initial < MaxCharacters - 1) {
			EditBuffer[EditCurrentPos] = 0x20;
			++EditCurrentPos;
			EditBuffer[EditCurrentPos] = 0;
		}
		RemoveEdit(); // inlined
		key = 0;
		return 3;
	}

	case 0x1B: // escape
		RemoveEdit(); // inlined
		key = 0;
		return 2;

	default:
		break;
	}

	EditLabel->SetFocus(); // slot 20
	if (character <= 0x1F || character >= 0x10000) {
		key = 0;
		return 0;
	}
	while (EditBuffer[EditCurrentPos] != 0 && static_cast<int>(EditCurrentPos) - initial < MaxCharacters - 1) {
		++EditCurrentPos;
	}
	if (static_cast<int>(EditCurrentPos) - initial < MaxCharacters - 1) {
		EditBuffer[EditCurrentPos] = static_cast<WideChar>(character);
		++EditCurrentPos;
		EditBuffer[EditCurrentPos] = 0;
		result = 1;
		// The whole line, prompt included, against the list's width less
		// ten pixels (the font getter is handed the label's style in ECX
		// and does not read it).
		int const textWidth = Drawing::GetFont()->GetTextWidth(EditBuffer, 0); // 0x4A60D0, 0x433ED0
		if (textWidth < Width - 10) { // +0x2C4
			key = 0;
			return result;
		}
		// Too wide: the character comes off again.
		--EditCurrentPos;
		EditBuffer[EditCurrentPos] = 0;
	}
	if (EnableOverflow) { // +0x18
		// The front of the text (after the prompt) moves into the overflow
		// buffer, cut at the last word break among OverflowStart to
		// OverflowEnd characters; the character goes in behind the rest.
		int const cut = TrimMessage(OverflowBuffer, EditBuffer + EditInitialPos, OverflowStart, OverflowEnd, 1); // 0x5D4B20
		EditCurrentPos -= static_cast<unsigned>(cut);
		EditBuffer[EditCurrentPos] = static_cast<WideChar>(character);
		++EditCurrentPos;
		EditBuffer[EditCurrentPos] = 0;
		key = 0;
		return 4;
	}
	key = 0;
	return 0;
}
