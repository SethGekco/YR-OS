// Library Delta 4 (Phobos 0.4): combat light customizations
// (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// [AudioVisual] CombatLightDetailLevel= (0); [Warhead]
// CombatLightDetailLevel= (the [AudioVisual] one), CombatLightChance= (1.0;
// a share or a percentage), CLIsBlack= (no).
// - Light_Skipped (MapClass::FlashbangWarheadAt, after gamemd's own
//   checks, so only a light gamemd would make): none below the warhead's
//   detail level (the options' DetailLevel), nor when the chance fails (a
//   draw of the non-critical generator, Randomizer::Global: the light is
//   only seen, so the game's own generator is left alone).
// - Light_Flags (the spotlight's flags there): CLIsBlack=yes makes it the
//   black flash of a hit on an Iron Curtained object (flag 1), whatever
//   the CLDisable keys say.
// - 0.4's bug, kept before Delta 6 (0.5's migration notes): gamemd makes a
//   coloured light (a CLDisable flag set) whatever the detail level and
//   frame rate; 0.4's detail level skipped it as well. Delta 6 leaves a
//   coloured light alone unless CombatLightDetailLevel.CheckColored= (the
//   warhead's, else [AudioVisual]'s, no) says yes.

#include "library/delta4.h"

#include "game/gameoptionsclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "runtime/randomizer.h"
#include "types/warheadtypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta4 {

namespace {

struct LightKeys
{
	int Level = -1;      // CombatLightDetailLevel= (-1: the rules')
	double Chance = 1.0; // CombatLightChance=
	bool Black = false;  // CLIsBlack=
	int CheckColored = -1; // CombatLightDetailLevel.CheckColored= (Delta 6; -1: the rules')
};

std::unordered_map<WarheadTypeClass const *, LightKeys> lights;
int lightLevel = 0; // [AudioVisual] CombatLightDetailLevel=
bool checkColored = false; // [AudioVisual] CombatLightDetailLevel.CheckColored= (Delta 6)

double Read_Chance(INIClass * ini, char const * section, char const * key, double current)
{
	char value[0x40];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return current;
	}
	char * end = nullptr;
	double const read = Delta_Number(value, &end);
	while (end != nullptr && (*end == ' ' || *end == '\t')) {
		++end;
	}
	return end != nullptr && *end == '%' ? read / 100.0 : read;
}

LightKeys const * Keys_Of(WarheadTypeClass const * warhead)
{
	if (lights.empty() || warhead == nullptr) {
		return nullptr;
	}
	auto const found = lights.find(warhead);
	return found != lights.end() ? &found->second : nullptr;
}

} // namespace

void Read_Light_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	lightLevel = ini->ReadInteger("AudioVisual", "CombatLightDetailLevel", lightLevel);
	if (Delta6::In_Series()) {
		checkColored = ini->ReadBool("AudioVisual", "CombatLightDetailLevel.CheckColored", checkColored);
	}
}

void Read_Light_Keys(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	if (!ini->Exists(section, "CombatLightDetailLevel") && !ini->Exists(section, "CombatLightChance")
		&& !ini->Exists(section, "CLIsBlack") && !Delta6::Given(ini, section, "CombatLightDetailLevel.CheckColored")) {
		return;
	}
	LightKeys & keys = lights[warhead];
	if (Delta6::Given(ini, section, "CombatLightDetailLevel.CheckColored")) {
		keys.CheckColored = ini->ReadBool(section, "CombatLightDetailLevel.CheckColored", keys.CheckColored == 1) ? 1 : 0;
	}
	keys.Level = ini->ReadInteger(section, "CombatLightDetailLevel", keys.Level);
	keys.Chance = Read_Chance(ini, section, "CombatLightChance", keys.Chance);
	keys.Black = ini->ReadBool(section, "CLIsBlack", keys.Black);
}

bool Light_Skipped(WarheadTypeClass const * warhead, unsigned flags)
{
	if (!In_Series()) {
		return false;
	}
	LightKeys const * const keys = Keys_Of(warhead);
	int const level = keys != nullptr && keys->Level >= 0 ? keys->Level : lightLevel;
	bool checked = true;
	if (Delta6::In_Series() && (flags & 0xFu) != 0) {
		checked = keys != nullptr && keys->CheckColored >= 0 ? keys->CheckColored == 1 : checkColored;
	}
	if (checked && GameOptionsClass::Instance.DetailLevel < level) {
		return true;
	}
	if (keys == nullptr || keys->Chance >= 1.0) {
		return false;
	}
	if (keys->Chance <= 0.0) {
		return true;
	}
	// A draw in [0, 99999] against the chance.
	int const draw = Randomizer::Global.RandomRanged(0, 99999);
	return static_cast<double>(draw) >= keys->Chance * 100000.0;
}

unsigned Light_Flags(WarheadTypeClass const * warhead, unsigned flags)
{
	if (!In_Series()) {
		return flags;
	}
	LightKeys const * const keys = Keys_Of(warhead);
	return keys != nullptr && keys->Black ? 1u : flags;
}

void Reset_Lights()
{
	lights.clear();
	lightLevel = 0;
	checkColored = false;
}

} // namespace Delta4
} // namespace Library
