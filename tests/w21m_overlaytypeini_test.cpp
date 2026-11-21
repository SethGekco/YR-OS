// Wave 21b (middle range): OverlayTypeClass's INI reader (slot 25,
// overlaytype/overlaytypeclass). Expected values by hand from the
// disassembly. The INIs are filled with WriteString (the rules INI is a
// local CCINIClass, the art INI CCINIClass::INI_Art); ObjectTypeClass's
// reader (0x5F92D0) runs for real first, so its own keys are left out
// (their defaults stand) but for the art INI's Theater. The picture file is
// a loose one written in this test's own directory w21m_overlaytypeini.d;
// MixFileClass::Retrieve answers the same block for the same name, the
// base reader's load and this one's alike.
// VERIFIES 0x5FE770
#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "ini/cciniclass.h"
#include "mix/mixfileclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"

#include <cstdio>
#include <cstring>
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

void WriteFile(char const * name)
{
	if (std::FILE * const file = std::fopen(name, "wb")) {
		unsigned char const bytes[8] = {0, 0, 1, 0, 1, 0, 1, 0};
		std::fwrite(bytes, 1, sizeof(bytes), file);
		std::fclose(file);
	}
}

void TestRead()
{
	CCINIClass ini;
	CCINIClass & art = CCINIClass::INI_Art;
	char const * const keys[][2] = {
		{"Land", "Rock"}, {"Strength", "77"}, {"Wall", "yes"}, {"Crate", "yes"}, {"CrateTrigger", "yes"},
		{"Explodes", "yes"}, {"Overrides", "yes"}, {"CellAnim", "W21MANIM"}, {"RadarColor", "10,20,30"},
		{"NoUseTileLandType", "no"}, {"IsVeinholeMonster", "yes"}, {"IsVeins", "yes"}, {"ChainReaction", "yes"},
		{"DrawFlat", "yes"}, {"IsARock", "yes"}, {"IsRubble", "yes"},
		{"DamageLevels", "9"}, // not read here: an art key
	};
	for (auto const & key : keys) {
		ini.WriteString("W21MOVL", key[0], key[1]);
	}
	art.WriteString("W21MOVL", "DamageLevels", "4");
	WriteFile("W21MOVL.SHP");

	auto * const type = new OverlayTypeClass("W21MOVL");
	type->Tiberium = false;
	Check("read: true", type->LoadFromINI(&ini));
	Check("read: land and strength", type->Land == LandType::Rock && type->Strength == 77);
	Check("read: the flags", type->Wall && !type->Tiberium && type->Crate && type->CrateTrigger && type->Explodes
		&& type->Overrides && !type->NoUseTileLandType && type->IsVeinholeMonster && type->IsVeins
		&& type->ChainReaction && type->DrawFlat && type->IsARock && type->IsRubble);
	int const animIndex = AnimTypeClass::FindIndex("W21MANIM");
	AnimTypeClass * const anim = animIndex >= 0 ? AnimTypeClass::Array.Items[animIndex] : nullptr;
	Check("read: the cell animation", anim != nullptr && type->CellAnim == anim);
	Check("read: DamageLevels from the art INI", type->DamageLevels == 4);
	Check("read: the radar colour", type->RadarColor.R == 10 && type->RadarColor.G == 20 && type->RadarColor.B == 30);
	Check("read: the picture", type->Image != nullptr
		&& type->Image == static_cast<SHPStruct *>(MixFileClass::Retrieve("W21MOVL.SHP", true)));

	// A tiberium: Armor 6; Land 5 only when it was clear; the other values
	// keep what they were (the defaults are the fields).
	ini.WriteString("W21MTIB", "Tiberium", "yes");
	auto * const tiberium = new OverlayTypeClass("W21MTIB");
	tiberium->Strength = 12;
	tiberium->CellAnim = anim;
	tiberium->RadarColor = ColorStruct{1, 2, 3};
	tiberium->DamageLevels = 8;
	tiberium->Armor = 2;
	Check("tiberium: true", tiberium->LoadFromINI(&ini));
	Check("tiberium: armor and land", tiberium->Armor == 6 && tiberium->Land == LandType::Tiberium);
	Check("tiberium: defaults kept", tiberium->Strength == 12 && tiberium->CellAnim == anim
		&& tiberium->RadarColor.R == 1 && tiberium->RadarColor.G == 2 && tiberium->RadarColor.B == 3
		&& tiberium->DamageLevels == 8 && tiberium->NoUseTileLandType);
	// Land already set: kept.
	ini.WriteString("W21MTIB", "Land", "Water");
	tiberium->Armor = 0;
	Check("tiberium on water", tiberium->LoadFromINI(&ini) && tiberium->Armor == 6 && tiberium->Land == LandType::Water);

	// An empty CellAnim keeps the old one.
	ini.WriteString("W21MTIB", "CellAnim", "");
	Check("empty cell animation", tiberium->LoadFromINI(&ini) && tiberium->CellAnim == anim);

	// No section: false, nothing read.
	auto * const missing = new OverlayTypeClass("W21MNONE");
	missing->Strength = 5;
	Check("no section: false", !missing->LoadFromINI(&ini) && missing->Strength == 5 && missing->Land == LandType::Clear);

	delete missing;
	delete tiberium;
	delete type;
	delete anim;
	std::remove("W21MOVL.SHP");
}

} // namespace

int main()
{
	// The type destructors announce the death: rules that outlive every
	// type, never deleted.
	RulesClass::Instance = new RulesClass;
	mkdir("w21m_overlaytypeini.d", 0755);
	if (chdir("w21m_overlaytypeini.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	TestRead();
	if (chdir("..") != 0) {
		std::printf("FAIL chdir back\n");
		return 1;
	}
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
