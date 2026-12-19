#pragma once

#include "platform/systemcall.h"
#include "core/basicstructures.h"

#include <cstdint>

struct CampaignScoreType;

// The multiplayer score screen's helpers (the executable's source file was
// MPScore.cpp; YRpp has no declaration, every name here is chosen by
// behavior).
class MPScore
{
public:
	// (?) The time `seconds` as hours, minutes and seconds into `buffer`
	// with the string table's TXT_TIME_FORMAT_HOURS (swprintf with the
	// three numbers); 99 hours or more show 99:59:59 (359,999 seconds).
	// Nothing for a null buffer. A __fastcall (buffer in ECX, seconds in
	// EDX). The swprintf is unbounded as in the executable (FIX
	// MPScoreTimeTextBound: at most 127 characters). Named by behavior.
	static void Format_Time(WideChar * buffer, int seconds);

	// (?) The session's score table (SessionClass Scores, ScoreCount,
	// ScoreSurvivor) filled from the houses: every house that takes part
	// (its country not MultiplayPassive) and is not the observer
	// (HouseClass::Observer), in HouseClass::Array order: its UIName,
	// colour scheme, 1 for a house not defeated (the last such becomes
	// ScoreSurvivor), Lost (TotalKilledUnits + TotalKilledBuildings),
	// Kills (KilledUnitsOfHouses and KilledBuildingsOfHouses summed),
	// Built (the four FactoryProduced counters' totals) and Score
	// (PointTotal when above 0; a house not defeated gets half of it
	// plus a draw of the scenario's generator between half of it and
	// all of it on top). Logged. Past the table's eight lines the
	// executable writes on (FIX MPScoreTableBound: no more than eight).
	// Named by behavior.
	static void Fill_Score_Table();

	// (?) The score screen (0x5C9720): the end score art of the player's
	// side loaded (OwnerDraw::LoadEndScoreArt with ScenarioClass
	// PlayerSideIndex), the dialog frame drawn on DSurface::Hidden around
	// the whole display (0, 0, RenderWidth, RenderHeight; 0x72EAD0) and
	// shown (DisplayClass::UpdatePrimarySurface with the mouse, all of
	// the surface), dialog 0x108 run to its end (UI::RunModalDialog with
	// Dialog_Procedure, no movie), the frame drawn and shown again, the
	// art unloaded (UnloadEndScoreArt). Static: the object the caller
	// hands over in ECX is not read. Named by behavior.
	static void Presentation();

	// (?) The score dialog's procedure (0x5C9B10, a __stdcall DLGPROC).
	// WM_PAINT: the area from the title (0x6D2) to the last line's score
	// control darkened (OwnerDraw::BlendRect of colour 0 and alpha 0x9F on
	// DSurface::Alternate, the rectangle grown by 4 and 8); with no lines
	// the id read is the word before the controls' table, no control.
	// WM_COMMAND of 0x6D1: the answer 1. 0x497 (the start): the SCORE
	// theme played, the game's number (TXT_GAME with WOLGameID on the
	// internet, else the session's +0x2344) under the title (0x694:
	// GUI:SkirmishScore or GUI:MultiplayerScore), the game's length
	// (0x3EA, Format_Time of the scenario's elapsed ticks over 60), the
	// table filled (Fill_Score_Table) and sorted by score (Sort_Lines in
	// line), the two top bars and each line's bar given their pictures
	// (LoadScreen::Bar_Picture 0, 1 and line + 2, when both are there),
	// and each line's name and four numbers (Kills, Lost, Built, Score,
	// "%d") shown in its colour scheme's colour. 0 for every message the
	// standard handling does not answer. Named by behavior.
	static std::intptr_t OPENYR_CALLBACK Dialog_Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);
	// (?) `value` shown with "%d" in the control `id` of `dialog`. No
	// caller reaches it. A __fastcall. Named by behavior.
	static void Show_Number(void * dialog, int id, int value);
	// (?) Lines pointed at the session's ScoreCount scores and sorted
	// (the C library's qsort with Compare_Lines) when there are two or
	// more. No caller reaches it; the dialog's start has the same code in
	// line. Named by behavior.
	static void Sort_Lines();
	// (?) qsort's comparator over two line pointers: 0 for equal scores,
	// -1 when the first is higher, else 1 (the higher score first).
	// Named by behavior.
	static int Compare_Lines(void const * left, void const * right);
	// The line pointers in score order (0xABF958 in the executable; see
	// the Modelling note in mpscore.cpp).
	static CampaignScoreType * Lines[8];

	// (?) Words read by nothing converted; the static initializer
	// (0x5C9700) zeroes them. Named by behavior.
	static int unknown_ABF958[8]; // 0xABF958
	static int unknown_ABF9F4;    // 0xABF9F4
	static int unknown_ABF9F8;    // 0xABF9F8
};
