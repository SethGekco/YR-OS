// RulesClass::Init (0x6686C0; wave 27, batch 20): the rules made afresh.
// Expected values by hand from the disassembly: every object of the
// colour scheme, team type, task force, script type, overlay, smudge,
// terrain, infantry, unit, aircraft, bullet, building, superweapon, anim,
// weapon, warhead, voxel anim, particle, particle system, house and
// country lists deleted (the first entry each time until the count is 0);
// [Maximums] Players read (kept without the section); the file read
// (Read_File); the sixteen ColorAdd entries zeroed; LANGRULE.INI, when it
// exists, loaded with its digest checked: an answer above 1 (no digest, or
// a wrong one) returns at once, skipping [ColorAdd] and the game mode's
// INI; otherwise the language file is read as rules, then [ColorAdd]
// again from the rules, then the game mode's INI outside a campaign. The
// readers are converted and pinned by their own tests; the effects below
// show each step and its order.
// VERIFIES 0x6686C0
#include "ini/cciniclass.h"
#include "file/ccfileclass.h"
#include "housetype/housetypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "smudge/smudgetypeclass.h"
#include "team/scripttypeclass.h"
#include "w12a_typerules.h"

#include <cstdio>
#include <sys/stat.h>
#include <unistd.h>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Is(ColorStruct const & color, int r, int g, int b)
{
	return color.R == r && color.G == g && color.B == b;
}

char const * const Language = "LANGRULE.INI";

void WriteLanguage(bool digest)
{
	CCINIClass language;
	language.WriteString("Easy", "FirePower", "3.0");
	CCFileClass file(Language);
	language.WriteCCFile(&file, digest);
}

void Prepare(RulesClass & rules, CCINIClass & ini)
{
	ini.WriteString("Maximums", "Players", "6");
	ini.WriteString("ColorAdd", "First", "10,20,30");
	rules.Players = 4;
	rules.ColorAdd[0] = ColorStruct{};
	rules.ColorAdd[2] = ColorStruct{7, 7, 7};
	rules.Difficulties[0].FirepowerBias = 1.0;
}

void TestLists()
{
	RulesClass & rules = *RulesClass::Instance;
	new SmudgeTypeClass("W27B20_S1");
	new SmudgeTypeClass("W27B20_S2");
	new ScriptTypeClass("W27B20_SC");
	new HouseTypeClass("W27B20_HT");
	Check("lists: made", SmudgeTypeClass::FindIndex("W27B20_S2") >= 0 && ScriptTypeClass::Array.Count > 0
		&& HouseTypeClass::FindIndexOfName("W27B20_HT") >= 0);
	CCINIClass ini;
	Prepare(rules, ini);
	rules.Init(&ini);
	Check("lists: smudge types deleted", SmudgeTypeClass::Array.Count == 0);
	Check("lists: script types deleted", ScriptTypeClass::Array.Count == 0);
	Check("lists: countries deleted", HouseTypeClass::FindIndexOfName("W27B20_HT") < 0);

	// No language file: [Maximums], the file, the zeroed table and
	// [ColorAdd] again.
	Check("plain: Players", rules.Players == 6);
	Check("plain: ColorAdd read after the zeroing", Is(rules.ColorAdd[0], 10, 20, 30) && Is(rules.ColorAdd[1], 0, 0, 0)
		&& Is(rules.ColorAdd[2], 0, 0, 0));

	// Without [Maximums] the count is kept.
	CCINIClass bare;
	rules.Players = 4;
	rules.Init(&bare);
	Check("plain: Players kept without [Maximums]", rules.Players == 4);
}

void TestLanguage()
{
	RulesClass & rules = *RulesClass::Instance;

	// A language file without a digest: loaded with the digest asked for,
	// it answers 2, and Init returns at once: no [ColorAdd] (the table
	// stays zero), the language not read.
	WriteLanguage(false);
	{
		CCINIClass ini;
		Prepare(rules, ini);
		rules.Init(&ini);
		Check("no digest: Players read before", rules.Players == 6);
		Check("no digest: the table zeroed, not read again", Is(rules.ColorAdd[0], 0, 0, 0)
			&& Is(rules.ColorAdd[2], 0, 0, 0));
		Check("no digest: the language not read", rules.Difficulties[0].FirepowerBias == 1.0);
	}

	// With its digest: read as rules, then [ColorAdd] again.
	WriteLanguage(true);
	{
		CCINIClass ini;
		Prepare(rules, ini);
		rules.Init(&ini);
		Check("digest: the language read", rules.Difficulties[0].FirepowerBias == 3.0);
		Check("digest: [ColorAdd] read after it", Is(rules.ColorAdd[0], 10, 20, 30) && Is(rules.ColorAdd[2], 0, 0, 0));
	}

	// Outside a campaign without a game mode: no game mode INI (nothing
	// to read, no fault).
	{
		int const savedMode = SessionClass::Instance.GameMode;
		auto * const savedGameMode = SessionClass::Instance.MPGameMode;
		SessionClass::Instance.GameMode = static_cast<int>(GameMode::Skirmish);
		SessionClass::Instance.MPGameMode = nullptr;
		CCINIClass ini;
		Prepare(rules, ini);
		rules.Init(&ini);
		Check("skirmish without a mode: as before", Is(rules.ColorAdd[0], 10, 20, 30));
		SessionClass::Instance.GameMode = savedMode;
		SessionClass::Instance.MPGameMode = savedGameMode;
	}
	std::remove(Language);
}

void TestNullEntry()
{
	// A null first entry spins forever in the executable; under Fixes the
	// list's loop ends there and its count is set to 0.
	if constexpr (Fixes::Enabled) {
		RulesClass & rules = *RulesClass::Instance;
		SmudgeTypeClass::Array.AddItem(nullptr);
		CCINIClass ini;
		rules.Init(&ini);
		Check("fix: the null entry ends the loop", SmudgeTypeClass::Array.Count == 0);
	}
}

} // namespace

int main()
{
	mkdir("w27b20_rulesinit.d", 0755);
	if (chdir("w27b20_rulesinit.d") != 0) {
		std::printf("FAIL cannot enter w27b20_rulesinit.d\n");
		return 1;
	}
	std::remove(Language);
	RulesToTheEnd();
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Campaign);
	TestLists();
	TestLanguage();
	TestNullEntry();
	if (chdir("..") != 0) {
		std::printf("FAIL cannot leave w27b20_rulesinit.d\n");
		return 1;
	}
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
