// MessageListClass: adding a line.

#include "messagelist/messagelistclass.h"

#include "audio/vocclass.h"
#include "bitfont/bitfont.h"
#include "drawing/drawing.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"
#include "ui/textlabelclass.h"

#include <cstdint>

bool MessageListClass::AnimateLanMessages = false;      // 0xA8D1F8
bool MessageListClass::AnimateInternetMessages = false; // 0xA8D1F9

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

// MERGE: RulesClass::IncomingMessage (+0x6AC, YRpp's name) is not declared
// in the upper range's header yet; the sound takes effect by itself once
// it is. Until then it is left out.
template<class Rules>
void PlayIncomingMessage(Rules const * rules)
{
	if constexpr (requires { rules->IncomingMessage; }) {
		VocClass::PlayGlobal(rules->IncomingMessage, 0x2000, 1.0f, nullptr);
	}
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

	// "name:" in front of the text. The original builds the line with
	// wcscpy, wcscat and wcsncat in this 162-character buffer whatever
	// the lengths; here whatever would run past its end is cut.
	WideChar line[BufferLength];
	line[0] = 0;
	int prefix = 0;
	if (name != nullptr) {
		while (name[prefix] != 0 && prefix < BufferLength - 2) {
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
		while (copied < fit && message[copied] != 0 && prefix + copied < BufferLength - 1) {
			line[prefix + copied] = message[copied];
			++copied;
		}
		line[prefix + copied] = 0;
	}
	if (fit + prefix < BufferLength) {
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
	// (and writes through it); `new` throws here.
	TextLabelClass * const label = new TextLabelClass(line, MessagePos.X, MessagePos.Y, colorSchemeIndex, style | 0x8000);

	// Whether the line types itself out: never when `silent`; in a LAN
	// (3) or Internet (4) game only with that game kind's flag.
	int const mode = SessionClass::Instance.GameMode; // 0xA8B238
	if (mode == 4) {
		label->Animate = !silent && AnimateInternetMessages; // +0x41
	} else if (mode == 3) {
		label->Animate = !silent && AnimateLanMessages;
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
		PlayIncomingMessage(RulesClass::Instance); // +0x6AC; panning 0x2000, full volume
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
