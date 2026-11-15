// VERIFIES 0x600560 (InitCommonDialogStuff)
//
// The dialog style's 21 colours and measures (wave 19a, foundation pass):
// each global set to its value whatever it held before, nothing else
// touched. Expected values by hand from the disassembly (21 stores, a
// few through a register holding the value; the five Ghidra shows as
// pointers are the dwords 0x808080, 0x626262, 0x929292, 0x807A68 and
// 0x8F8F8F).
#include "ui/ownerdraw.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct Entry
{
	char const * Name;
	unsigned * Value;
	unsigned Expected;
};

} // namespace

int main()
{
	using namespace OwnerDraw;
	Entry const entries[] = {
		{"ControlInsetPx", reinterpret_cast<unsigned *>(&ControlInsetPx), 1},
		{"ListSelectionFillColor", &ListSelectionFillColor, 0xFF},
		{"DefaultBorderColor", &DefaultBorderColor, 0xFF},
		{"ScrollButtonBevelAlpha", reinterpret_cast<unsigned *>(&ScrollButtonBevelAlpha), 0x7F},
		{"PrimaryTextColor", &PrimaryTextColor, 0xFFFF},
		{"AltComboTextColor", &AltComboTextColor, 0xEEEEEE},
		{"ImeCompositionTextColor", &ImeCompositionTextColor, 0x9F9F},
		{"CaretColor", &CaretColor, 0xFFFFFF},
		{"UnusedMidGrayColor", &UnusedMidGrayColor, 0x808080},
		{"AltSelectionFillColor", &AltSelectionFillColor, 0x626262},
		{"AltBorderColor", &AltBorderColor, 0x929292},
		{"BevelLightColor", &BevelLightColor, 0xC5BEA7},
		{"BevelShadowColor", &BevelShadowColor, 0x807A68},
		{"DisabledTextColor", &DisabledTextColor, 0x9F},
		{"AltDisabledTextColor", &AltDisabledTextColor, 0x8F8F8F},
		{"DisabledBorderColor", &DisabledBorderColor, 0x9F},
		{"AltDisabledBorderColor", &AltDisabledBorderColor, 0x646464},
		{"DisabledOverlayAlpha", reinterpret_cast<unsigned *>(&DisabledOverlayAlpha), 0x60},
		{"SelectedTabTextColor", &SelectedTabTextColor, 0xAAAA},
		{"TooltipBackgroundColor", &TooltipBackgroundColor, 0x221B0B},
		{"UnusedDarkAccentColor", &UnusedDarkAccentColor, 0x443716},
	};
	Check("21 entries", sizeof(entries) / sizeof(entries[0]) == 21);

	// Neighbours of the style that it leaves alone.
	ExtraClassesRegistered = 0x1234;
	BlendAlpha = 77;
	BlendInverse = 178;
	Unsorted::PCXInitialized = 0;

	unsigned const fills[] = {0u, 0xDEADBEEFu};
	for (unsigned fill : fills) {
		for (Entry const & entry : entries) {
			*entry.Value = fill;
		}
		InitCommonDialogStuff();
		for (Entry const & entry : entries) {
			char what[96];
			std::snprintf(what, sizeof(what), "%s from 0x%X", entry.Name, fill);
			Check(what, *entry.Value == entry.Expected);
		}
	}
	// Twice in a row: the same values.
	InitCommonDialogStuff();
	Check("again: inset", ControlInsetPx == 1);
	Check("again: tooltip", TooltipBackgroundColor == 0x221B0B);

	Check("the class flag untouched", ExtraClassesRegistered == 0x1234);
	Check("the blend weights untouched", BlendAlpha == 77 && BlendInverse == 178);
	Check("the PCX pictures not loaded", Unsorted::PCXInitialized == 0);

	if (failures == 0) {
		std::printf("w19a_dialogstyle: all checks passed\n");
	}
	return failures == 0 ? 0 : 1;
}
