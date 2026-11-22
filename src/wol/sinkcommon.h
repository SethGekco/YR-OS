#pragma once

// Not game functions: what the chat sink's slots of wave 23w (WOL pass,
// fork A; src/wol/sink*.cpp) share, each inline in the executable's
// slots. eventsinks.cpp keeps copies of its own in its file.

#include "core/basicstructures.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/ui.h"
#include "wol/eventsinks.h"

#include <cstdarg>
#include <cstddef>

namespace WOL::Sink {

// The colour the chat output lines take (the word at 0x7EEF28).
inline constexpr int ChatColor = -1;

// A quick match (the session's unknown_0C 3, 1 or 2; tested in that
// order).
inline bool Quick_Match_Mode()
{
	int const mode = SessionClass::Instance.unknown_0C; // 0xA8B244
	return mode == 3 || mode == 1 || mode == 2;
}

// An awaited answer came: its bit of AwaitedAnswers cleared with the
// dialog of value 0xC4 up, that dialog closed when none is left; then the
// keyboard focus to control 0x540 of the top dialog.
inline void Answered(unsigned bit)
{
	if (void * const wait = UI::FindDialog(0xC4)) { // 0x775940
		AwaitedAnswers &= ~bit; // 0xB77DC8
		if (AwaitedAnswers == 0) {
			UI::CloseDialog(wait, 0); // 0x7757E0
		}
	}
	if (void * const field = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x540)) { // 0x775B10; 0x7E14A8
		Platform::Set_Focus(field); // 0x7E13CC
	}
}

// swprintf (0x7CA564) into `capacity` characters.
inline void Format(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

inline WideChar const * W(char16_t const * text)
{
	return reinterpret_cast<WideChar const *>(text);
}

} // namespace WOL::Sink
