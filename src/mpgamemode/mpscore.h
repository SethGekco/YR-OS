#pragma once

#include "core/basicstructures.h"

#include <cstdint>

// The multiplayer score screen's helpers (the executable's source file was
// MPScore.cpp; YRpp has no declaration, every name here is chosen by
// behavior). The screen's dialog procedure (0x5C9B10) is not converted.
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

	// (?) The score dialog's procedure (0x5C9B10, a __stdcall DLGPROC the
	// ledger does not list): not converted, pending without a marker.
	// Named by behavior.
	static std::intptr_t Dialog_Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

	// (?) Words read by nothing converted; the static initializer
	// (0x5C9700) zeroes them. Named by behavior.
	static int unknown_ABF958[8]; // 0xABF958
	static int unknown_ABF9F4;    // 0xABF9F4
	static int unknown_ABF9F8;    // 0xABF9F8
};
