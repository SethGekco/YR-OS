#include "ui/textlabelclass.h"

// gamemd 0x72A440 TextLabelClass::TextLabelClass(wchar_t*, int, int, int, TextPrintType)
TextLabelClass::TextLabelClass(WideChar * text, int x, int y, int colorSchemeIndex, unsigned style)
	: GadgetClass(x, y, 1, 1, 0, false)
	, Style(style)
	, Text(text)
	, ColorSchemeIndex(colorSchemeIndex)
{
	// The original stores the vtable pointer and zeroes the other fields,
	// which the member initializers do.
}
