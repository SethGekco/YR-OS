#pragma once

#include "core/basicstructures.h"

// The CSF string table (ra2md.csf): labels sorted by name, each pointing at
// its value in a parallel array of 16-bit strings, with an optional "extra
// value" (the speech event) per value. Names and layouts from YRpp's
// StringTable.h; the methods are converted from gamemd 0x734E60 / 0x734D30 /
// 0x734FD0 and the loader 0x7346A0 / 0x734990. Everything is a static of
// the executable.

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

	// (?) The command line's -jabber (0x52F620 passes 1): a new value
	// unloads the table (Unload), is kept in Jabber and loads it again
	// from FileName (LoadFile, the answer dropped); the same value does
	// nothing. A __fastcall (the value in ECX). Named after its switch.
	static void Set_Jabber(int value);

	// (?) The command line's -str (1) and -nostr (0): the same as
	// Set_Jabber with ShowStrings. Named after its switch.
	static void Set_Show_Strings(int value);

	// (?) The values Set_Jabber and Set_Show_Strings keep. No caller.
	// Named after them.
	static int Get_Jabber();
	static int Get_Show_Strings();

	// (?) Whether every character of `text` is below 0x100 (true for an
	// empty text; a __fastcall static, `text` in ECX). No caller. Named by
	// behavior.
	static bool IsNarrowText(WideChar const * text);

	// (?) Whether the loaded table's language is an English one: the
	// letter of Languages[Language] (indexed by the number, unchecked; see
	// FIX StringTableLanguageRow) is "e" (_stricmp), or the row has none
	// (Unknown). No caller. Named by behavior.
	static bool IsEnglish();

	// Loads the table once (true at once when IsLoaded). Nothing for a null
	// or empty name. Otherwise IsLoaded is set (quirk kept: it stays set
	// when the load then fails), MaxLabelLen cleared, FileName kept and
	// FilePath made from it: the name up to its last '.', then ".csf". The
	// file's 0x18-byte header must start with " FSC" (0x43534620): it gives
	// LabelCount, ValueCount and, for version 2 and up, the Language (0
	// below that). With both counts non-zero the three tables are made
	// (zeroed), ReadFile fills them from FilePath, the labels are sorted by
	// name (the runtime's qsort with _stricmp), the session's wait texts
	// and the map seed's description are loaded, and the answer is true.
	// False when the file is missing, cannot be opened, has no proper
	// header or a count of 0 (and when a table cannot be allocated).
	static bool LoadFile(char const * fileName);

	// Fills Labels, Values and ExtraValues from `fileName` (sized by
	// LoadFile): after the 0x18-byte header, labels until the file ends,
	// each " LBL" (0x4C424C20), its value count, its name's length and the
	// name (MaxLabelLen keeps the longest length; the name is strcpy'd
	// into the label's 0x20 bytes unbounded, running on into its counts
	// and the next label: see FIX StringTableLabelNameBound), then each
	// value:
	// " RTS" (0x53545220) or "WRTS" (0x53545257), a length in characters and
	// that many 16-bit characters, each stored inverted (~). The text is
	// tidied: spaces at the start of a line, runs of spaces and a space
	// before a line feed, a tab or the end go. A "WRTS" value carries an
	// extra value after it: a length and that many bytes, kept (when not
	// empty) in ExtraValues. Each label's values follow the previous ones.
	// False when the file is missing or cannot be opened, the header is
	// short, or a tag is wrong (what was read stays); true otherwise, even
	// for a file with no labels.
	static bool ReadFile(char const * fileName);

	static int Language;                    // 0x845728 the table's language id, 10 (Unknown) until a table is read
	static char const * FileName;           // 0xB1CF68 the name LoadFile was given (the caller's string)
	static char FilePath[0x104];            // 0xB13EB0 that name with ".csf" for its extension (the original's buffer is larger and unchecked)

	static int MaxLabelLen;                 // 0xB1CF58
	static int LabelCount;                  // 0xB1CF6C
	static int ValueCount;                  // 0xB1CF70
	static CSFLabel * Labels;               // 0xB1CF74 sorted by Name (_stricmp order)
	static WideChar ** Values;              // 0xB1CF78 ValueCount strings, each new[]
	static char ** ExtraValues;             // 0xB1CF7C ValueCount strings or nulls, each new[]
	static bool IsLoaded;                   // 0xB1CF80
	static int Jabber;                      // 0xB1CF84 (?) Set_Jabber's value (its getter 0x734FB0 reads it)
	static int ShowStrings;                 // 0xB1CF60 (?) Set_Show_Strings's value (its getter 0x734FC0)
	static CSFString * LastLoadedString;    // 0xB1CF88 chain of missing-label strings

	// (?) A second chain Unload frees, through the first word of every block.
	// Nothing in the pseudocode writes it; it stays null. Named by behavior.
	static void ** UnusedChain;             // 0xB1CF8C

	// The texts the executable carries for the two failure cases.
	static WideChar const FatalText[];      // 0x84583C
	static WideChar const MissingFormat[];  // 0x845820 "MISSING:'%hs'"
};
