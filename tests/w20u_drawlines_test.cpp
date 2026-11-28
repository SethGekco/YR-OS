// Two small upper-range leaves (wave 20b).
//
// TechnoClass::Draw_Quarter_Lines (0x6F5EF0): two lines through the
// tactical view's DrawLineAZ (a view whose slot 24 records its calls),
// from each end a quarter of the way toward the other, (3 * end + other)
// / 4 per axis toward zero, each line from its higher end, depth not
// written. From (100, -7, 40) to (0, 9, 10): the quarter points are
// (300 / 4, (-21 + 9) / 4, 130 / 4) = (75, -3, 32) and ((100 + 0) / 4,
// (-7 + 27) / 4, (40 + 30) / 4) = (25, 5, 17); the first line starts at
// `from` (40 above 32), the second at its quarter point (17 above 10).
// Equal heights draw from the quarter point.
//
// WeaponTypeClass::IsWallDestroyer (0x772AC0): false without a warhead,
// the warhead's Wall otherwise.
//
// TechnoTypeClass::SetTurretWeapon (0x717890): TurretWeapon[weapon] =
// turret; weapon -1 stores into the dword before the array, whose low byte
// is IsChargeTurret (turret 2: true; 0x100: false); weapons past the array
// are left alone (deliberate guard).
//
// TerrainTypeClass::FindIndex (0x71DD80): the index in Array of the type
// named (case-insensitive), -1 for an unknown or null name.
//
// Art_INI_CRC (0x679EC0) and AI_INI_CRC (0x679ED0): the CRC of the art and
// the AI INI, the same as CCINIClass::GetCRC on each (the model); two
// different contents give different CRCs.
// Expected values by hand from the disassembly.
// VERIFIES 0x6F5EF0
// VERIFIES 0x772AC0
// VERIFIES 0x717890
// VERIFIES 0x71DD80
// VERIFIES 0x679EC0
// VERIFIES 0x679ED0
// VERIFIES 0x679D90
// VERIFIES 0x679EE0
#include "w13a_lastingrules.h"

#include "runtime/fixes.h"
#include "ini/cciniclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "rules/inicrc.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "terraintype/terraintypeclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct Line
{
	CoordStruct From;
	CoordStruct To;
	unsigned Color;
	bool WriteDepth;
};

struct LineView : TacticalClass
{
	std::vector<Line> Lines;
	bool DrawLineAZ(CoordStruct const * from, CoordStruct const * to, unsigned color, bool writeDepth) override
	{
		Lines.push_back(Line{*from, *to, color, writeDepth});
		return true;
	}
};

bool Same(CoordStruct const & a, int x, int y, int z)
{
	return a.X == x && a.Y == y && a.Z == z;
}

void TestQuarterLines()
{
	TacticalClass * const saved = TacticalClass::Instance;
	LineView view;
	TacticalClass::Instance = &view;

	CoordStruct const from{100, -7, 40};
	CoordStruct const to{0, 9, 10};
	TechnoClass::Draw_Quarter_Lines(from, to, 0x1234);
	Check("two lines", view.Lines.size() == 2);
	if (view.Lines.size() == 2) {
		Line const & first = view.Lines[0];
		Line const & second = view.Lines[1];
		Check("first: from the end down to its quarter point", Same(first.From, 100, -7, 40) && Same(first.To, 75, -3, 32));
		Check("second: from the quarter point down to the end", Same(second.From, 25, 5, 17) && Same(second.To, 0, 9, 10));
		Check("colour given, depth not written", first.Color == 0x1234 && second.Color == 0x1234 && !first.WriteDepth
			&& !second.WriteDepth);
	}

	// Level ends: each line starts at its quarter point.
	view.Lines.clear();
	CoordStruct const a{8, 8, 5};
	CoordStruct const b{-8, 0, 5};
	TechnoClass::Draw_Quarter_Lines(a, b, 7);
	Check("level: two lines", view.Lines.size() == 2);
	if (view.Lines.size() == 2) {
		// (24 - 8) / 4 = 4, (24 + 0) / 4 = 6; (-24 + 8) / 4 = -4, (0 + 8) / 4 = 2.
		Check("level: the first from its quarter point", Same(view.Lines[0].From, 4, 6, 5) && Same(view.Lines[0].To, 8, 8, 5));
		Check("level: the second from its quarter point", Same(view.Lines[1].From, -4, 2, 5)
			&& Same(view.Lines[1].To, -8, 0, 5));
	}

	TacticalClass::Instance = saved;
}

void TestWallDestroyer()
{
	WeaponTypeClass weapon;
	WarheadTypeClass warhead;
	Check("no warhead: false", !weapon.IsWallDestroyer());
	weapon.Warhead = &warhead;
	warhead.Wall = false;
	Check("warhead without Wall: false", !weapon.IsWallDestroyer());
	warhead.Wall = true;
	Check("warhead with Wall: true", weapon.IsWallDestroyer());
	weapon.Warhead = nullptr;
}

void TestTurretWeapon()
{
	UnitTypeClass unit;
	unit.SetTurretWeapon(3, 5);
	Check("turret: weapon 5 on turret 3", unit.TurretWeapon[5] == 3 && unit.TurretWeapon[4] == 0);
	unit.IsChargeTurret = false;
	unit.SetTurretWeapon(2, -1);
	Check("turret: weapon -1 sets IsChargeTurret from the low byte", unit.IsChargeTurret && unit.TurretWeapon[0] == 0);
	unit.SetTurretWeapon(0x100, -1);
	Check("turret: a zero low byte clears it", !unit.IsChargeTurret);
	if constexpr (Fixes::Enabled) {
		// FIX TurretWeaponBound (the executable writes past the array).
		unit.SetTurretWeapon(7, TechnoTypeClass::MaxWeapons);
		Check("turret: past the array, nothing (FIX)", unit.TurretWeapon[TechnoTypeClass::MaxWeapons - 1] == 0);
	}
}

void TestTerrainFindIndex()
{
	int const before = TerrainTypeClass::Array.Count;
	TerrainTypeClass * const first = new TerrainTypeClass("W20UTREEA");
	TerrainTypeClass * const second = new TerrainTypeClass("W20UTREEB");
	Check("terrain: the second by name, any case", TerrainTypeClass::FindIndex("w20utreeb") == before + 1);
	Check("terrain: the first", TerrainTypeClass::FindIndex("W20UTREEA") == before);
	Check("terrain: unknown -1", TerrainTypeClass::FindIndex("W20UNOTREE") == -1);
	Check("terrain: null -1", TerrainTypeClass::FindIndex(nullptr) == -1);
	delete second;
	delete first;
}

void TestIniCrcs()
{
	CCINIClass & art = CCINIClass::INI_Art;
	CCINIClass & ai = CCINIClass::INI_AI;
	art.WriteString("W20U", "Art", "yes");
	ai.WriteString("W20U", "AI", "no");
	Check("art: its INI's CRC", Art_INI_CRC() == art.GetCRC());
	Check("ai: its INI's CRC", AI_INI_CRC() == ai.GetCRC());
	Check("art and ai differ", Art_INI_CRC() != AI_INI_CRC());
	art.Clear(nullptr, nullptr);
	ai.Clear(nullptr, nullptr);
	art.Digested = false;
	ai.Digested = false;
}

// The rules' CRC: the rules INI's, mode 1's INI (two modes listed, 1 and
// 3: ModeCount 2, so modes 1 and 2 are asked for; 2 is missing and 3 never
// asked), and the co-operative campaign INI's, read once: no
// CoopCampMD.ini here, so the kept value (77) stays and is added, marked
// read; a kept value (5) is then added without reading again. The art INI read again: emptied, and with no
// ARTMD.INI here it stays empty. Expected values from the INIs' own CRCs.
void TestRulesCrc()
{
	CCINIClass rules;
	rules.WriteString("General", "W20U", "1");
	CCINIClass * const savedRules = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	auto * const one = new MPBattleClass();
	one->MPModeIndex = 1;
	one->INI = new CCINIClass();
	one->INI->WriteString("Mode", "One", "yes");
	auto * const three = new MPBattleClass();
	three->MPModeIndex = 3;
	three->INI = new CCINIClass();
	three->INI->WriteString("Mode", "Three", "yes");
	DynamicVectorClass<MPGameModeClass *> & modes = *MPGameModeClass::ModeList();
	int const savedCount = modes.Count;
	modes.Clear();
	modes.AddItem(one);
	modes.AddItem(three);
	CoopCampaignCRC = 77;
	CoopCampaignCRCRead = false;
	unsigned const expected = rules.GetCRC() + one->INI->GetCRC();
	Check("rules CRC: rules, mode 1, the kept campaign CRC", Rules_INI_CRC() == expected + 77);
	Check("rules CRC: the campaign marked read, kept", CoopCampaignCRCRead && CoopCampaignCRC == 77);
	CoopCampaignCRC = 5;
	Check("rules CRC: a kept campaign CRC added", Rules_INI_CRC() == expected + 5 && CoopCampaignCRC == 5);
	modes.Clear();
	modes.Count = savedCount;
	CCINIClass::INI_Rules = savedRules;
	CoopCampaignCRC = 0;
	CoopCampaignCRCRead = false;

	CCINIClass & art = CCINIClass::INI_Art;
	art.WriteString("W20U", "Old", "yes");
	Read_Art_INI();
	Check("art INI read again: emptied, no file", art.GetKeyCount("W20U") == 0);
	art.Digested = false;
}

} // namespace

int main()
{
	W13a::UseLastingRules(); // type destructors tell the rules
	TestQuarterLines();
	TestWallDestroyer();
	TestTurretWeapon();
	TestTerrainFindIndex();
	TestIniCrcs();
	TestRulesCrc();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
