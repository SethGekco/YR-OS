#include "ui/ownerdraw.h"

#include "bitfont/bitfont.h"
#include "graphics/surface.h"
#include "runtime/fixes.h"

// The edit controls' line of text (wave 23a, dialog pass): DrawEditText,
// which the edit painters call (0x614760, 0x615019; not converted) and a
// text box of the game's own (0x72A638).

int OwnerDraw::CaretHidden = 0; // 0xAC48C8

namespace {

// The stack buffer's units (0x800, the last kept 0).
constexpr int Capacity = 0x800;

int Length_Of(WideChar const * text)
{
	int length = 0;
	while (text[length] != 0) { // wcslen, 0x7CA405
		++length;
	}
	return length;
}

// wcsncpy (0x7CA422): at most `count` units of `from` into `to`, the rest of
// the `count` filled with zeros; the count unsigned (32 bits), so a
// negative one is huge (see FIX EditTextCopyNegative).
void Copy_Padded(WideChar * to, WideChar const * from, int count)
{
	if constexpr (Fixes::Enabled) {
		if (count <= 0) {
			return;
		}
	}
	unsigned const units = static_cast<unsigned>(count);
	unsigned i = 0;
	for (; i < units && from[i] != 0; ++i) {
		to[i] = from[i];
	}
	for (; i < units; ++i) {
		to[i] = 0;
	}
}

} // namespace

// gamemd 0x623880 OwnerDraw::DrawEditText(Surface *, RectangleStruct *, wchar_t const *, int, BitFont *, unsigned int, int *, bool, bool, bool, int) (?)
void OwnerDraw::DrawEditText(Surface * surface, RectangleStruct * rect, WideChar const * text, int caret, BitFont * font,
	unsigned color, int * scroll, bool focused, bool password, bool background, int animPos)
{
	if (text == nullptr) {
		text = u""; // 0x887734
	}
	if (caret < 0 || caret > Length_Of(text)) {
		caret = 0;
	}
	int composition = 0; // its length
	int composing = 0;
	if (focused) {
		UpdateIMECompositionString();             // 0x777EA0
		composition = IMECompositionStringLength; // 0xB73564
		composing = IMEComposing;                 // 0xB7356C
	}
	// The text with the composition put in at the caret.
	WideChar shown[Capacity];
	shown[0] = 0;
	Copy_Padded(shown, text, Capacity);
	if (composition != 0) {
		// FIX EditTextCopyNegative: the executable hands wcsncpy a count
		// that is negative for a text longer than the buffer or a caret
		// past it (a huge unsigned count) and writes past its stack
		// buffer; this copies nothing for a count of 0 or less.
		Copy_Padded(shown + caret, IMECompositionString, Capacity - caret); // 0xB73318
		Copy_Padded(shown + caret + composition, text + caret, Capacity - composition - caret);
	}
	shown[Capacity - 1] = 0;
	int const length = Length_Of(shown);
	if (password && length > 0) {
		for (int i = 0; i < length; ++i) {
			shown[i] = u'*'; // rep stos of 0x2A002A
		}
	}
	int const place = composing == 0 && composition == 0 ? caret : caret + IMECompositionCursorPos; // 0xB73568

	// The first character shown.
	if (place < *scroll + 5) {
		*scroll = place >= 5 ? place - 5 : 0;
	}
	while (*scroll < length) {
		int const first = *scroll;
		if (font->FitTextLength(shown + first, rect->Width - 5, 0, 0) >= place - first) { // 0x433F50; +0x08
			break;
		}
		*scroll = first + 1;
	}

	// The parts from there: before the caret, the composition, after it.
	int const first = *scroll;
	int offset = caret - first;
	int const before = offset < 0 ? 0 : offset;
	int part = composition;
	if (offset < 0) {
		offset += composition;
		part = offset < 0 ? 0 : offset;
	}
	int after = length - composition - caret;
	if (offset < 0) {
		after += offset;
	}
	if (after < 0) {
		after = 0;
	}

	WideChar const * cursor = shown + first;
	if (background) {
		int const width = font->GetTextWidth(cursor, 0); // 0x433ED0
		RectangleStruct const box{rect->X - 1, rect->Y - 1, width + 5, rect->Height + 2};
		surface->FillRect(box, 0); // slot 5
	}
	auto print = [&](unsigned ink, int count) {
		int const width = PrintTextFixedLength(ink, font, rect, cursor, count, 0, 0, surface, animPos); // 0x6211D0
		rect->X += width;      // +0x00
		rect->Width -= width;  // +0x08
		if (rect->Width < 0) {
			rect->Width = 0;
		}
		cursor += count;
	};
	int caretX = -1;
	if (before != 0) {
		print(color, before);
	}
	if (part != 0) {
		// The composition split at its cursor when that falls in what is
		// shown of it (the caret between the halves); else all of it and
		// no caret.
		int const into = place - (first + before);
		int lead = part;
		int rest = -1;
		if (into >= 0 && into <= part) {
			rest = part - into;
			lead = into;
		}
		if (lead > 0) {
			print(ImeCompositionTextColor, lead); // 0xAC4618
		}
		if (rest >= 0) {
			caretX = rect->X;
			if (rest != 0) {
				print(ImeCompositionTextColor, rest);
			}
		}
	} else {
		caretX = rect->X;
	}
	if (after != 0) {
		print(color, after);
	}
	if (focused && caretX > 0 && CaretHidden == 0) {
		for (int x = caretX; x <= caretX + 1; ++x) {
			Point2D const top{x, rect->Y};                       // +0x04
			Point2D const bottom{x, rect->Y + rect->Height - 2}; // +0x0C
			DrawBlendedLine(surface, &top, &bottom, CaretColor, 0xFF); // 0x620050, 0xAC184C
		}
	}
	CaretHidden = 0;
}
