#pragma once

#include "core/basicstructures.h"

// One theme (a [Themes] entry of thememd.ini), 0x290 bytes. Names from YRpp's
// ThemeClass.h (ThemeControl).
struct ThemeControl
{
	char ID[0x100];        // +0x000 the INI section name
	char Sound[0x100];     // +0x100 the file name
	WideChar UIName[0x40]; // +0x200
	int Scenario;          // +0x280 first campaign mission it plays in
	float Length;          // +0x284 seconds
	bool Normal;           // +0x288
	bool Repeat;           // +0x289
	bool Exists;           // +0x28A
	int Side;              // +0x28C
};
static_assert(sizeof(ThemeControl) == 0x290);

// The music player's list of themes (global instance at 0xA83D10). Only the
// two words of the embedded DynamicVectorClass<ThemeControl*> Themes (at
// +0x14) that the converted methods read are declared; names from YRpp's
// ThemeClass.h. Converted from gamemd 0x720940 / 0x7209B0 / 0x720E50 /
// 0x721210 / 0x721270 / 0x721140 / 0x7211E0.
class ThemeClass
{
public:
	// Whether theme `index` may play now: it exists, is a Normal theme, is
	// not bound to another side than the player's, and (in the campaign)
	// has been introduced by the current scenario. The indices -2 and -3
	// always may; any other out-of-range index may not.
	bool IsAvailable(int index) const;

	// The Normal flag of theme `index`; false out of range and for -2, -3.
	bool IsNormal(int index) const;

	// The ID of theme `index`, "No theme" when the index is out of range
	// (compared unsigned, so a negative index is out of range).
	char const * GetName(unsigned index) const;

	// The ID of theme `index`, "none" when it is out of range.
	char const * GetID(int index) const;

	// The display name, or null when out of range.
	WideChar const * GetUIName(unsigned index) const;

	// The length in whole seconds (truncated), 0 when out of range.
	int GetLength(unsigned index) const;

	// The index of the theme whose ID matches `id` case-insensitively, or -1;
	// a null or empty id finds nothing.
	int FindIndex(char const * id) const;

	ThemeControl ** Themes_Items;  // +0x18 DynamicVectorClass::Items
	int Themes_Count;              // +0x24 DynamicVectorClass::Count
};
