// MessageListClass: adding a line.

#include "messagelist/messagelistclass.h"

#include "audio/vocclass.h"
#include "bitfont/bitfont.h"
#include "drawing/drawing.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "ui/textlabelclass.h"

#include <cstdint>
#include <new>

namespace {

// wcslen (0x7CA405).
int WideLength(WideChar const * text)
{
	int length = 0;
	while (text[length] != 0) {
		++length;
	}
	return length;
}

} // namespace

// gamemd 0x5D3BA0 MessageListClass::AddMessage(const wchar_t*, int, const wchar_t*, int, TextPrintType, int, bool)
TextLabelClass * MessageListClass::AddMessage(WideChar const * name, int id, WideChar const * message,
	int colorSchemeIndex, unsigned style, int timeout, bool silent)
{
	// The font getter is handed the style in ECX and does not read it.
	BitFont const * const font = Drawing::GetFont();
	if (message == nullptr || font == nullptr) {
		return nullptr;
	}

	// "name:" in front of the text. The line is built with wcscpy, wcscat
	// and wcsncat in this 162-character buffer whatever the lengths (a name
	// of 50 characters or more with a long text runs past it).
	bool bounded = false;
	if constexpr (Fixes::Enabled) {
		// FIX MessageLineBound: the executable builds "name:" and the text
		// in its 162-character line buffer with wcscpy, wcscat and wcsncat
		// whatever the lengths, and ends it at the text's fitted length
		// (a long name runs past the buffer); this cuts whatever would run
		// past its end.
		bounded = true;
	}
	WideChar line[BufferLength];
	line[0] = 0;
	int prefix = 0;
	if (name != nullptr) {
		while (name[prefix] != 0 && (!bounded || prefix < BufferLength - 2)) {
			line[prefix] = name[prefix];
			++prefix;
		}
		line[prefix++] = u':'; // the string at 0x8306A4
		line[prefix] = 0;
	}
	int const prefixWidth = font->GetTextWidth(line, 0);
	int const messageLength = WideLength(message);
	int const room = Width - prefixWidth - 8; // +0x2C4
	if (room <= 0) {
		return nullptr;
	}
	// As much of the text as fits the line, whole words, at most 111
	// characters.
	int const fit = font->FitTextLength(message, room, 0x6F, 1);
	if (fit < 0) {
		return nullptr;
	}
	// wcsncat: up to `fit` characters, stopping at the text's end.
	{
		int copied = 0;
		while (copied < fit && message[copied] != 0 && (!bounded || prefix + copied < BufferLength - 1)) {
			line[prefix + copied] = message[copied];
			++copied;
		}
		line[prefix + copied] = 0;
	}
	if (!bounded || fit + prefix < BufferLength) {
		line[fit + prefix] = 0;
	}

	// A full list loses its first line (NumMessages in line).
	if (MaxMessageCount > 0) { // +0x0C
		int lines = 0;
		for (LinkClass * label = MessageList; label != nullptr; label = label->GetNext()) {
			++lines;
		}
		if (IsEdit && AdjustEdit) { // +0x19, +0x1A
			++lines;
		}
		if (lines + 1 > MaxMessageCount) {
			TextLabelClass * const first = MessageList;
			if (first == nullptr) {
				return nullptr;
			}
			MessageList = static_cast<TextLabelClass *>(first->Remove()); // slot 9
			for (int i = 0; i < MaxMessages; ++i) {
				if (first->Text == MessageBuffers[i]) { // +0x30
					BufferAvail[i] = 1;
				}
			}
			delete first;
		}
	}

	// The executable goes on with a null label when the allocation fails
	// and writes through it: a fault.
	TextLabelClass * const label
		= new (std::nothrow) TextLabelClass(line, MessagePos.X, MessagePos.Y, colorSchemeIndex, style | 0x8000);
	if constexpr (Fixes::Enabled) {
		// FIX MessageAddLabelNoMemory: the executable writes the new
		// line's fields through the null answer of a failed label
		// allocation (a fault); this drops the line.
		if (label == nullptr) {
			return nullptr;
		}
	}

	// Whether the line types itself out: never when `silent`; in a LAN
	// (3) or Internet (4) game only with that game kind's flag.
	int const mode = SessionClass::Instance.GameMode; // 0xA8B238
	if (mode == 4) {
		label->Animate = !silent && SessionClass::Instance.AnimateInternetMessages; // +0x41; session +0x1FC1
	} else if (mode == 3) {
		label->Animate = !silent && SessionClass::Instance.AnimateLanMessages; // session +0x1FC0
	} else {
		label->Animate = !silent;
	}

	// The deadline on the tick stopwatch (0: stays), the caller's id, the
	// width.
	if (timeout == -1) {
		label->UserData1 = nullptr; // +0x24
	} else {
		label->UserData1 = reinterpret_cast<void *>(static_cast<std::intptr_t>(TickStopwatch::Instance.Value() + timeout));
	}
	label->UserData2 = reinterpret_cast<void *>(static_cast<std::intptr_t>(id)); // +0x28
	label->PixWidth = Width; // +0x38

	// The first free text buffer; without one the line is dropped.
	int slot = 0;
	while (slot < MaxMessages && BufferAvail[slot] == 0) { // +0x1480
		++slot;
	}
	if (slot == MaxMessages) {
		delete label;
		return nullptr;
	}
	BufferAvail[slot] = 0;
	WideChar * const buffer = MessageBuffers[slot]; // +0x2C8
	// Quirk kept: 162 bytes are cleared, half of the 162 characters.
	for (int i = 0; i < BufferLength / 2; ++i) {
		buffer[i] = 0;
	}
	{
		int i = 0;
		for (; line[i] != 0; ++i) {
			buffer[i] = line[i];
		}
		buffer[i] = 0;
	}
	label->Text = buffer; // +0x30

	if (!silent) {
		VocClass::PlayGlobal(RulesClass::Instance->IncomingMessage, 0x2000, 1.0f, nullptr); // +0x6AC; panning 0x2000, full volume
	}

	if (MessageList != nullptr) {
		label->AddTail(*MessageList); // slot 4
	} else {
		MessageList = label;
	}
	ComputeY(); // in line in the executable

	// What did not fit goes on a line of its own (silently), after any
	// control characters at the break. Hazard kept: when not even one
	// character fits beside the name, the same text is added again and
	// again; that ends only when the buffers run out (a list without a
	// line limit), otherwise never.
	if (fit < messageLength) {
		WideChar const * rest = message + fit;
		while (*rest != 0 && *rest < 0x20) {
			++rest;
		}
		if (*rest != 0) {
			AddMessage(name, id, rest, colorSchemeIndex, style, timeout, true);
		}
	}
	return label;
}

namespace {

// wcscpy (0x7CA489) and wcscat (0x7CA45F).
void WideCopy(WideChar * dest, WideChar const * source)
{
	int i = 0;
	for (; source[i] != 0; ++i) {
		dest[i] = source[i];
	}
	dest[i] = 0;
}

// wcscat into a buffer of `room` characters (the terminator included).
// The executable has no bound; text that would run past the buffer is cut
// here.
void WideAppend(WideChar * dest, WideChar const * source, int room)
{
	int length = WideLength(dest);
	for (int i = 0; source[i] != 0 && length < room - 1; ++i) {
		dest[length++] = source[i];
	}
	if (length < room) {
		dest[length] = 0;
	}
}

} // namespace

// gamemd 0x5D3FC0 MessageListClass::ConcatMessage(const wchar_t*, int, const wchar_t*, int)
int MessageListClass::ConcatMessage(WideChar const * name, int id, WideChar const * message, int timeout)
{
	if (name == nullptr || message == nullptr || !EnableOverflow) { // +0x18
		return 0;
	}
	for (TextLabelClass * label = MessageList; label != nullptr; label = static_cast<TextLabelClass *>(label->GetNext())) { // slot 1
		if (reinterpret_cast<std::intptr_t>(label->UserData2) != id) { // +0x28
			continue;
		}
		// The line must start with the name (compared byte for byte over
		// its length; an empty name always matches).
		int const nameLength = WideLength(name);
		bool same = true;
		for (int i = 0; i < nameLength; ++i) {
			if (label->Text[i] != name[i]) { // +0x30
				same = false;
				break;
			}
		}
		if (!same) {
			continue;
		}
		// The text behind "name" and one more character (the ':').
		WideChar * const text = label->Text + nameLength + 1;
		// The room left in the line's buffer (a list line's text is one of
		// the 162-character buffers).
		int const room = BufferLength - nameLength - 1;
		unsigned const most = static_cast<unsigned>(MaxCharacters); // +0x10
		if (static_cast<unsigned>(WideLength(text) + WideLength(message)) < most) {
			// Fits the characters: words come off the front of the old text
			// while the whole line is too wide.
			WideChar * const joined = static_cast<WideChar *>(::operator new(most * 2 + 2)); // 0x7C8E17
			BitFont const * const font = Drawing::GetFont(); // 0x4A60D0 (handed the style, unread)
			int const textWidth = font->GetTextWidth(text, 0); // 0x433ED0
			int const prefix = font->GetTextWidth(label->Text, 0) - textWidth;
			WideCopy(joined, text);
			WideAppend(joined, message, static_cast<int>(most) + 1);
			while (font->GetTextWidth(joined, 0) + prefix >= Width) { // +0x2C4
				int const length = WideLength(text);
				TrimMessage(nullptr, text, 10, length < 10 ? 10 : length, 0); // 0x5D4B20
				WideCopy(joined, text);
				WideAppend(joined, message, static_cast<int>(most) + 1);
			}
			::operator delete(joined); // 0x7C8B3D
			WideAppend(text, message, room);
		} else {
			// Too many characters: as many come off the front (to a blank
			// at or after that many) as the new text needs.
			int const over = WideLength(text) - static_cast<int>(most) + WideLength(message);
			int const length = WideLength(text);
			TrimMessage(nullptr, text, over, length < over ? over : length, 0);
			WideAppend(text, message, room);
		}
		if (timeout == -1) {
			label->UserData1 = nullptr; // +0x24
		} else {
			label->UserData1 = reinterpret_cast<void *>(static_cast<std::intptr_t>(TickStopwatch::Instance.Value() + timeout)); // 0x887338
		}
		return 1;
	}
	return 0;
}
