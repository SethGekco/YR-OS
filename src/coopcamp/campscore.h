#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

#include <cstdint>

struct CampaignScoreType;

// The co-operative campaign's score screens (CampScor.cpp, the file name
// their string table lookups give; RTTI names CampaignScoreClass, vtable
// 0x7E4AAC, and CampaignEndScoreClass, vtable 0x7E4AB8). The cooperative
// game mode (MPCooperativeClass) makes one of each. Two slots each: the
// deleting destructor and the screen itself, which takes a list of score
// lines by value (the six words of a DynamicVectorClass; the caller
// 0x5C44E0 fills it with CampaignScoreType blocks, the compare reads their
// +0x60), three more values and a text. YRpp has neither class.
class CampaignScoreClass
{
public:
	// The table, an empty word at +0x04; unknown_89E050 cleared and
	// unknown_81B1E8 set to -1.
	CampaignScoreClass();

	// Slot 0 (+0x00): the deleting destructor (0x471500): this class's
	// vtable put back, the object freed when asked; nothing of its own.
	virtual ~CampaignScoreClass();

	// (?) Slot 1 (+0x04): the mission's score and the next mission's
	// setup, the dialog 0xBC6. See campscore.cpp. Named by behavior.
	virtual void Show(DynamicVectorClass<CampaignScoreType *> list, int unknown7, bool unknown8, int unknown9,
		WideChar const * text);

	// (?) The time `seconds` as TXT_TIME_FORMAT_HOURS formats it (hours,
	// minutes, seconds; swprintf 0x7CA564) into `buffer`; a time of 100
	// hours or more shows 99:59:59 (359999 seconds). Nothing for a null
	// buffer. The original's buffer is unbounded: 64 characters with the
	// terminator here. A __fastcall (ECX the buffer, EDX the seconds).
	// Named by behavior.
	static void Format_Time(WideChar * buffer, int seconds);

	// (?) The procedure of Show's dialog (0x46DFD0, about 5.6 KB; not in
	// the ledger, not converted): the score table drawn, the accept button
	// (unknown_89E05C toggled, the answer word set to 1) and the dialog's
	// other controls. Named by behavior.
	static std::intptr_t Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

	// (?) Slot 1's seventh and ninth arguments, kept for the dialog's
	// helpers. Named after their addresses.
	static int unknown_89E050; // 0x89E050
	static int unknown_81B1E8; // 0x81B1E8

	// (?) What slot 1 keeps for its dialog: the score lines (the list's
	// blocks, then the session's score table sorted by score; 8 slots up
	// to 0x89DFA0, which other code of the file uses), the list's count,
	// the text (wcscpy, unbounded there: 32 characters up to 0x89E0A0
	// here), the eighth argument
	// (unknown_89E05D), the players that went on (unknown_89E058: counted
	// by their 0x23 packets and the host's start), whether this player has
	// accepted (unknown_89E05C, the dialog procedure's) and the outcome
	// (unknown_89E04C: true when the next mission is to start, false when
	// the screen ended without one). Named by behavior, the unknowns
	// after their addresses.
	static CampaignScoreType * Lines[8];  // 0x89DF80
	static int ListCount;                 // 0x89E054
	static WideChar Text[32];             // 0x89E060
	static int unknown_89E058;            // 0x89E058
	static bool unknown_89E05C;           // 0x89E05C
	static bool unknown_89E05D;           // 0x89E05D
	static bool unknown_89E04C;           // 0x89E04C

	int unknown_4 = 0; // +0x04
};

class CampaignEndScoreClass
{
public:
	// The vtable; unknown_89E008 set to -1, ListCount and unknown_89DFD4
	// cleared.
	CampaignEndScoreClass();

	// Slot 0 (+0x00): the deleting destructor (0x471520), nothing of its
	// own.
	virtual ~CampaignEndScoreClass();

	// (?) Slot 1 (+0x04): the campaign's closing score, the dialog 0xBC7.
	// See campscore.cpp. Named by behavior.
	virtual void Show(DynamicVectorClass<CampaignScoreType *> list, int unknown7, int unknown8, int unknown9,
		WideChar const * text);

	// (?) As CampaignScoreClass::Format_Time (the same body, its own
	// string table line). Named by behavior.
	static void Format_Time(WideChar * buffer, int seconds);

	// (?) The procedure of Show's dialog (0x470D30, about 1.7 KB; not in
	// the ledger, not converted). Named by behavior.
	static std::intptr_t Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

	// (?) What slot 1 keeps. Named after their addresses (the count, the
	// lines and the text by behavior): the list's blocks sorted by score
	// (8 slots up to 0x89E000 here; the original copies them all), the
	// text (wcscpy, unbounded there: 34 characters up to 0x89E0E8 here).
	static int unknown_89E008;            // 0x89E008  slot 1's eighth argument
	static int ListCount;                 // 0x89E020  slot 1's list count
	static int unknown_89DFD4;            // 0x89DFD4  slot 1's seventh argument
	static int unknown_89DFC0;            // 0x89DFC0  slot 1's ninth argument
	static CampaignScoreType * Lines[8];  // 0x89DFE0
	static WideChar Text[34];             // 0x89E0A4
};
