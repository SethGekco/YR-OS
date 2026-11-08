#pragma once

#include "core/basicstructures.h"

// The CSF string table (ra2md.csf): labels sorted by name, each pointing at
// its value in a parallel array of 16-bit strings, with an optional "extra
// value" (the speech event) per value. Names and layouts from YRpp's
// StringTable.h; the methods are converted from gamemd 0x734E60 / 0x734D30 /
// 0x734FD0. The loader (0x7346A0 / 0x734990) is not converted yet: it needs
// the CCFileClass reader. Everything is a static of the executable.

// One label, 0x28 bytes.
struct CSFLabel
{
	char Name[0x20];      // +0x00 at most 31 characters
	int NumValues;        // +0x20 values per label; the game never uses more than one
	int FirstValueIndex;  // +0x24 index into StringTable::Values
};
static_assert(sizeof(CSFLabel) == 0x28);

// A string made up for a label the table does not have, 0x208 bytes in the
// executable (32-bit pointer). They are chained so that Unload can free them.
struct CSFString
{
	CSFString * PreviousEntry;  // +0x00
	WideChar Text[0x102];       // +0x04 "MISSING:'<label>'"
};

// One row of the CSF language table at 0x845678: the language id a CSF
// header carries, its name, and (?) two short codes (two letters and one,
// named by behavior; what they qualify is not converted). The row with id
// 10 ("Unknown") ends the table. Names from YRpp's StringTable.h
// (CSFLanguages).
struct CSFLanguage
{
	int ID;              // +0x00
	char const * Name;   // +0x04
	char const * Code;   // +0x08 e.g. "us", null on the end row
	char const * Letter; // +0x0C e.g. "e", null on the end row
};

class StringTable
{
public:
	// The language table (eleven rows, the last the "Unknown" sentinel).
	static CSFLanguage const Languages[11];

	// The row whose ID is `language`, null when none before the sentinel
	// (so id 10 itself finds nothing).
	static CSFLanguage const * GetLanguage(int language);

	// That row's name, "unknown" when there is none.
	static char const * GetLanguageName(int language);

	// The value of `label`, looked up with a case-insensitive binary search.
	// `extraData`, when given, receives the label's extra value (null when the
	// label has none or is missing). A missing label yields a new
	// "MISSING:'label'" string, kept until Unload; a table that is not loaded
	// yields the fatal-error text. `file` and `line` only feed the (compiled
	// out) debug print.
	static WideChar const * LoadString(char const * label, char ** extraData,
		char const * file, int line);

	// Frees labels, values, extra values and the missing-label strings, and
	// clears IsLoaded. The counts are left as they were.
	static void Unload();

	// (?) Whether a table is loaded (0x734FD0 returns IsLoaded; named by
	// behavior, YRpp names only the variable).
	static bool GetIsLoaded();

	static int MaxLabelLen;                 // 0xB1CF58
	static int LabelCount;                  // 0xB1CF6C
	static int ValueCount;                  // 0xB1CF70
	static CSFLabel * Labels;               // 0xB1CF74 sorted by Name (_stricmp order)
	static WideChar ** Values;              // 0xB1CF78 ValueCount strings, each new[]
	static char ** ExtraValues;             // 0xB1CF7C ValueCount strings or nulls, each new[]
	static bool IsLoaded;                   // 0xB1CF80
	static CSFString * LastLoadedString;    // 0xB1CF88 chain of missing-label strings

	// (?) A second chain Unload frees, through the first word of every block.
	// Nothing in the pseudocode writes it; it stays null. Named by behavior.
	static void ** UnusedChain;             // 0xB1CF8C

	// The texts the executable carries for the two failure cases.
	static WideChar const FatalText[];      // 0x84583C
	static WideChar const MissingFormat[];  // 0x845820 "MISSING:'%hs'"
};
