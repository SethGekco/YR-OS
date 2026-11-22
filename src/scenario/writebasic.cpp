// The scenario's [Basic], [Header], [VariableNames], [Ranking] and
// [Lighting] as the map writer saves them (wave 23a).
#include "scenario/scenarioclass.h"

#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/initypelist.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"
#include "tactical/tacticalclass.h"
#include "types/technotypeclass.h"

#include <cstdio>
#include <cstring>

namespace {

// A cell's centre (slot 18, asked twice: the Y of the first answer, the X
// of the second) as a pixel position, in 60 x 30 columns and rows (each
// division toward zero).
void Column_Row(CellClass const * cell, int * column, int * row)
{
	CoordStruct first;
	int const y = cell->GetCoords(&first)->Y;
	CoordStruct second;
	int const x = cell->GetCoords(&second)->X;
	int px = 0;
	int py = 0;
	TacticalClass::Instance->LeptonsToPixels(x, y, &px, &py); // 0x887324; 0x6D62E0
	*column = px / 60;
	*row = py / 30;
}

} // namespace

// gamemd 0x68AD70 ScenarioClass::Write_Basic(CCINIClass &, bool) (?)
bool ScenarioClass::Write_Basic(CCINIClass & ini, bool multiplayer)
{
	// [Basic] is emptied, then its CivEvac entry asked to go too (nothing
	// is left of it by then).
	ini.Clear("Basic", nullptr); // through the pointer at 0x7F0E4C (0x82BF9C); 0x5257C0
	ini.Clear("Basic", "CivEvac"); // 0x83DFD8
	// Quirk: the briefing and UI name labels are those of the global
	// scenario (0xA8B230), not of `this`.
	if (Instance->BriefingCSF[0] != '\0') { // +0x1C50
		ini.WriteString("Basic", "Briefing", Instance->BriefingCSF); // 0x839718; 0x528660
	}
	if (Instance->UIName[0] != '\0') { // +0x13BA
		ini.WriteString("Basic", "UIName", Instance->UIName); // 0x81784C
	}

	// The usable cells' extent in 60 x 30 pixel columns and rows (the
	// leftmost and topmost start at 10,000, the others at 0).
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	int left = 10000;
	int top = 10000;
	int right = 0;
	int bottom = 0;
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		if (!map.IsWithinUsableArea(cell->MapCoords, false)) { // +0x24; 0x578460
			continue;
		}
		int column = 0;
		int row = 0;
		Column_Row(cell, &column, &row);
		if (column < left) {
			left = column;
		}
		if (column > right) {
			right = column;
		}
		if (row < top) {
			top = row;
		}
		if (row > bottom) {
			bottom = row;
		}
	}
	ini.WriteInteger("Header", "StartX", left, 0); // 0x83DE68, 0x83DE70; 0x5275C0
	ini.WriteInteger("Header", "StartY", top, 0); // 0x83DE60
	ini.WriteInteger("Header", "Width", right - left, 0); // 0x82BBE4
	ini.WriteInteger("Header", "Height", bottom - top, 0); // 0x81A7A8

	// The first eight waypoints that are set (the global scenario's: the
	// waypoint check inlined, index 0 .. 701 and not the unset cell).
	int starts = 0;
	for (int i = 0; i < 8; ++i) {
		CellStruct const & waypoint = Instance->Waypoints[i]; // +0x632
		if (i < WaypointCount && i >= 0
			&& (waypoint.X != UndefinedWaypointCell.X || waypoint.Y != UndefinedWaypointCell.Y)) { // 0xB05458
			++starts;
		}
	}
	ini.WriteInteger("Header", "NumberStartingPoints", starts, 0); // 0x83DE48
	ini.WriteInteger("Header", "NumCoopHumanStartSpots", NumCoopHumanStartSpots, 0); // 0x83DE30; +0x11E4
	// Waypoint1 .. Waypoint8: the column and row of the waypoint's cell for
	// the first `starts`, 0, 0 for the rest. Quirk: the first `starts`
	// waypoints, not the ones that were counted (an unset waypoint before
	// a set one is written, the last set one is not).
	for (int i = 0; i < 8; ++i) {
		char key[12];
		std::snprintf(key, sizeof(key), "Waypoint%d", i + 1); // 0x83DE24; 0x7C8EF4
		int values[2] = {0, 0};
		if (i < starts) {
			CellClass const * const cell = map.GetCellAt(Instance->Waypoints[i]); // 0x5657A0
			Column_Row(cell, &values[0], &values[1]);
		}
		ini.Write2Integers("Header", key, values); // 0x5297E0
	}

	ScenarioFlags::Write(SpecialFlags, ini); // 0x6B8B30 on +0x00
	ini.WriteString("Basic", "NextScenario", NextScenario); // 0x83E19C; +0x04
	ini.WriteString("Basic", "AltNextScenario", AltNextScenario); // 0x83E18C; +0x108
	ini.WriteUnicodeString("Basic", "Name", Name); // 0x817854; +0x1360; 0x528E00
	ini.WriteInteger("Basic", "NewINIFormat", 4, 0); // 0x83E128
	ini.WriteInteger("Basic", "CarryOverCap", CarryOverCap / 100, 0); // 0x83E108; +0x1C80, toward zero
	ini.WriteBool("Basic", "EndOfGame", EndOfGame); // 0x83E138; +0x34AC; 0x529560
	ini.WriteBool("Basic", "SkipScore", SkipScore); // 0x83E0FC; +0x34AE
	ini.WriteBool("Basic", "OneTimeOnly", OneTimeOnly); // 0x83E0F0; +0x34AF
	ini.WriteBool("Basic", "SkipMapSelect", SkipMapSelect); // 0x83E0E0; +0x34B0
	ini.WriteBool("Basic", "Official", true); // 0x83DC5C
	ini.WriteBool("Basic", "IgnoreGlobalAITriggers", IgnoreGlobalAITriggers); // 0x83E0A4; +0x34B4
	ini.WriteBool("Basic", "TruckCrate", TruckCrate); // 0x83E0D4; +0x34B1
	ini.WriteBool("Basic", "TrainCrate", TrainCrate); // 0x83E0C8; +0x34A5
	ini.WriteInteger("Basic", "Percent", Percent, 0); // 0x83E09C; +0x1C84
	ini.WriteTypeList("Basic", "AllowableUnits", AllowableUnits); // 0x83E078; +0x34D4; 0x4766F0
	ini.WriteIntegerList("Basic", "AllowableUnitMaximums", AllowableUnitMaximums); // 0x83E060; +0x34F0; 0x475F30
	ini.WriteTheme("Basic", "Theme", ThemeIndex); // 0x824194; +0x1C70; 0x475950
	if (!multiplayer) {
		// The executable copies the player's name into a 32-byte buffer
		// first; the player house is not checked.
		ini.WriteString("Basic", "Player", HouseClass::CurrentPlayer->PlainName); // 0x82BFA4; 0xA83D4C, +0x15FF4
		ini.WriteMovie("Basic", "Intro", static_cast<unsigned>(IntroMovie)); // 0x8241C0; +0x1434; 0x475820
		ini.WriteMovie("Basic", "Brief", static_cast<unsigned>(BriefMovie)); // 0x83D8A8; +0x1438
		ini.WriteMovie("Basic", "Win", static_cast<unsigned>(WinMovie)); // 0x83E188; +0x143C
		ini.WriteMovie("Basic", "Lose", static_cast<unsigned>(LoseMovie)); // 0x83E180; +0x1440
		ini.WriteMovie("Basic", "Action", static_cast<unsigned>(ActionMovie)); // 0x817270; +0x1444
		ini.WriteMovie("Basic", "PostScore", static_cast<unsigned>(PostScoreMovie)); // 0x83E174; +0x1448
		ini.WriteMovie("Basic", "PreMapSelect", static_cast<unsigned>(PreMapSelectMovie)); // 0x83E164; +0x144C
		ini.WriteDouble("Basic", "CarryOverMoney", CarryOverMoney); // 0x83E118; +0x1C78; 0x5285B0
		ini.WriteBool("Basic", "TimerInherit", TimerInherit); // 0x83E144; +0x34AD
		ini.WriteBool("Basic", "FillSilos", FillSilos); // 0x83E0BC; +0x34B2
		ini.WriteInteger("Basic", "StartingDropships", StartingDropships, 0); // 0x83E088; +0x34D0
		ini.WriteInteger("Basic", "HomeCell", HomeCell, 0); // 0x83DFEC; +0x20C
		ini.WriteInteger("Basic", "AltHomeCell", AltHomeCell, 0); // 0x83DFE0; +0x210
	}
	// Quirk: MultiplayerOnly as an integer (0 or 1), not yes / no.
	ini.WriteInteger("Basic", "MultiplayerOnly", MultiplayerOnly ? 1 : 0, 0); // 0x83E154; +0x34BC
	ini.WriteBool("Basic", "TiberiumGrowthEnabled", TiberiumGrowthEnabled); // 0x83E048; +0x34A6
	ini.WriteBool("Basic", "VeinGrowthEnabled", VeinGrowthEnabled); // 0x83E034; +0x34A7
	ini.WriteBool("Basic", "IceGrowthEnabled", IceGrowthEnabled); // 0x83E020; +0x34A8
	ini.WriteBool("Basic", "TiberiumDeathToVisceroid", TiberiumDeathToVisceroid); // 0x83E004; +0x34B3
	ini.WriteBool("Basic", "FreeRadar", FreeRadar); // 0x83DFF8; +0x34A4
	ini.WriteInteger("Basic", "InitTime", InitTime, 0); // 0x83DC68; +0x359C

	// The local variables that have a name: "<index>" = "<name>,<0 or 1>"
	// (wsprintfA). The readers keep each name terminated within its 40
	// bytes; the executable's %s would read on into the value byte (and
	// past it) for one that is not, which here stops at 40 bytes.
	ini.Clear("VariableNames", nullptr); // through the pointer at 0x7F0E48 (0x83D824)
	for (int i = 0; i < LocalVariableCount; ++i) {
		ScenarioVariable const & variable = LocalVariables[i]; // +0x248A, 0x29 bytes each
		if (variable.Name[0] == '\0') {
			continue;
		}
		char key[16];
		std::snprintf(key, sizeof(key), "%d", i); // 0x817F6C; 0x7E14B0
		char value[128];
		std::snprintf(value, sizeof(value), "%.*s,%d", static_cast<int>(strnlen(variable.Name, sizeof(variable.Name))),
			variable.Name, variable.Value ? 1 : 0); // 0x83DE1C
		ini.WriteString("VariableNames", key, value);
	}

	ini.WriteTime("Ranking", "ParTimeEasy", ParTimeEasy); // 0x83DFC4, 0x83DFCC; +0x35A4; 0x52A940
	ini.WriteTime("Ranking", "ParTimeMedium", ParTimeMedium); // 0x83DFB4; +0x35A8
	ini.WriteTime("Ranking", "ParTimeHard", ParTimeDifficult); // 0x83DFA8; +0x35AC
	ini.WriteString("Ranking", "UnderParTitle", UnderParTitle); // 0x83DF84; +0x35B0
	ini.WriteString("Ranking", "UnderParMessage", UnderParMessage); // 0x83DF5C; +0x35CF
	ini.WriteString("Ranking", "OverParTitle", OverParTitle); // 0x83DF38; +0x35EE
	ini.WriteString("Ranking", "OverParMessage", OverParMessage); // 0x83DF10; +0x360D

	// The lighting kept in hundredths (the levels and rates in
	// thousandths): fild, fmul 0.01 (0x7E3808) or 0.001 (0x7E3818),
	// chopped.
	ini.Clear("Lighting", nullptr); // 0x82BF88
	auto const light = [&](char const * key, int value, bool thousandths) {
		ini.WriteDouble("Lighting", key, FPU::Chop_Multiply(static_cast<double>(value), thousandths ? 0.001 : 0.01));
	};
	light("Ambient", AmbientOriginal, false); // 0x82BF94; +0x3528
	light("Red", NormalLighting.Tint.Red, false); // 0x820538; +0x3534
	light("Green", NormalLighting.Tint.Green, false); // 0x82053C; +0x3538
	light("Blue", NormalLighting.Tint.Blue, false); // 0x8207DC; +0x353C
	light("Ground", NormalLighting.Ground, true); // 0x81DB84; +0x3540
	light("Level", NormalLighting.Level, true); // 0x81B0D4; +0x3544
	light("IonAmbient", IonAmbient, false); // 0x82BF5C; +0x3548
	light("IonRed", IonLighting.Tint.Red, false); // 0x82BF54; +0x354C
	light("IonGreen", IonLighting.Tint.Green, false); // 0x82BF48; +0x3550
	light("IonBlue", IonLighting.Tint.Blue, false); // 0x82BF40; +0x3554
	light("IonGround", IonLighting.Ground, true); // 0x82BF34; +0x3558
	light("IonLevel", IonLighting.Level, true); // 0x82BF28; +0x355C
	light("DominatorAmbient", DominatorAmbient, false); // 0x83DEE4; +0x357C
	light("DominatorRed", DominatorLighting.Tint.Red, false); // 0x83DED4; +0x3580
	light("DominatorGreen", DominatorLighting.Tint.Green, false); // 0x83DEC4; +0x3584
	light("DominatorBlue", DominatorLighting.Tint.Blue, false); // 0x83DEB4; +0x3588
	light("DominatorGround", DominatorLighting.Ground, true); // 0x83DEA4; +0x358C
	light("DominatorLevel", DominatorLighting.Level, true); // 0x83DE94; +0x3590
	light("DominatorAmbientChangeRate", DominatorAmbientChangeRate, true); // 0x83DE78; +0x3594
	return true;
}
