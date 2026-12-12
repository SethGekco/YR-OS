// VERIFIES 0x474B50 (CCINIClass::Read3Bytes), VERIFIES 0x474C70 (ReadColor),
// VERIFIES 0x474C20 (Write3Bytes), VERIFIES 0x474D50 (WriteColor),
// VERIFIES 0x475870 (ReadTheater), VERIFIES 0x4748A0 (ReadPip),
// VERIFIES 0x474940 (ReadPipScale), VERIFIES 0x474DA0 (ReadFoundation),
// VERIFIES 0x474E40 (ReadMovementZone), VERIFIES 0x477590 (ReadVHPScan) and
// VERIFIES 0x474EE0 (ReadSWAction). Expected values are the executable's
// name tables (read from re/gamemd-spawn.exe) and the pseudocode's
// fallbacks.
#include "ini/cciniclass.h"

#include "library/alpha2.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "theater/theater.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	CCINIClass ini;
	ini.WriteString("S", "Color", "10,20,30");
	ini.WriteString("S", "Short", "7,8");
	ini.WriteString("S", "Big", "300,-1,256");
	ini.WriteString("S", "Theater", "snow");
	ini.WriteString("S", "BadTheater", "nowhere");
	ini.WriteString("S", "Pip", "PersonRed");
	ini.WriteString("S", "BadPip", "mauve");
	ini.WriteString("S", "Scale", "passengers");
	ini.WriteString("S", "BadScale", "size");
	ini.WriteString("S", "Foundation", "3x3Refinery");
	ini.WriteString("S", "BadFoundation", "7x7");
	ini.WriteString("S", "Zone", "AmphibiousCrusher");
	ini.WriteString("S", "BadZone", "Swim");
	ini.WriteString("S", "VHP", "strong,extra");
	ini.WriteString("S", "VHPNone", "None");
	ini.WriteString("S", "BadVHP", "Weak");
	ini.WriteString("S", "CommaVHP", ",");
	ini.WriteString("S", "Action", "psychicreveal");
	ini.WriteString("S", "BadAction", "Dance");

	// Three bytes
	{
		unsigned char const defaults[3] = {1, 2, 3};
		unsigned char result[3];
		ini.Read3Bytes(result, "S", "Color", defaults);
		Check("three bytes read", result[0] == 10 && result[1] == 20 && result[2] == 30);
		ini.Read3Bytes(result, "S", "Missing", defaults);
		Check("three bytes default", result[0] == 1 && result[1] == 2 && result[2] == 3);
		ini.Read3Bytes(result, "S", "Big", defaults);
		Check("three bytes keep the low byte", result[0] == 44 && result[1] == 255 && result[2] == 0);
		ini.Read3Bytes(result, "S", "Short", defaults);
		Check("two numbers: the third is 0 here (undefined in the original)", result[0] == 7 && result[1] == 8 && result[2] == 0);
		ColorStruct color;
		ColorStruct const defaultColor{4, 5, 6};
		ini.ReadColor(&color, "S", "Color", defaultColor);
		Check("color read", color.R == 10 && color.G == 20 && color.B == 30);
		ini.ReadColor(&color, "S", "Missing", defaultColor);
		Check("color default", color.R == 4 && color.G == 5 && color.B == 6);
		ini.ReadColor(&color, "S", "Short", defaultColor);
		Check("color with two numbers: third is zero", color.R == 7 && color.G == 8 && color.B == 0);
		unsigned char const bytes[3] = {200, 0, 7};
		ini.Write3Bytes("W", "Bytes", bytes);
		char text[32];
		ini.ReadString("W", "Bytes", "", text, sizeof(text));
		Check("three bytes written", std::strcmp(text, "200,0,7") == 0);
		ini.WriteColor("W", "Color", ColorStruct{1, 2, 255});
		ini.ReadString("W", "Color", "", text, sizeof(text));
		Check("color written", std::strcmp(text, "1,2,255") == 0);
	}
	// Theater
	Check("theater by name", ini.ReadTheater("S", "Theater", 9) == Theater::FindIndex("SNOW") && Theater::FindIndex("SNOW") == 1);
	Check("theater missing: default", ini.ReadTheater("S", "Missing", 9) == 9);
	Check("theater unknown: FindIndex's -1", ini.ReadTheater("S", "BadTheater", 9) == -1);
	// Pips
	Check("pip by name, case-insensitive", ini.ReadPip("S", "Pip", 0) == 10);
	Check("pip missing: the default indexes the table (entry 4 is blue, 5)", ini.ReadPip("S", "Missing", 4) == 5);
	Check("pip unknown: 1", ini.ReadPip("S", "BadPip", 0) == 1);
	// Pip scale
	Check("pip scale by name", ini.ReadPipScale("S", "Scale", 9) == 3);
	Check("pip scale missing: default", ini.ReadPipScale("S", "Missing", 9) == 9);
	Check("pip scale unknown: 0", ini.ReadPipScale("S", "BadScale", 9) == 0);
	// Foundation
	Check("foundation by name", ini.ReadFoundation("S", "Foundation", 0) == 9);
	Check("foundation missing: the default entry's value", ini.ReadFoundation("S", "Missing", 21) == 21);
	Check("foundation unknown: 0", ini.ReadFoundation("S", "BadFoundation", 3) == 0);
	// Movement zone
	Check("movement zone by name", ini.ReadMovementZone("S", "Zone", 0) == 4);
	Check("movement zone missing: default", ini.ReadMovementZone("S", "Missing", 12) == 12);
	Check("movement zone unknown: -1", ini.ReadMovementZone("S", "BadZone", 0) == -1);
	// VHPScan
	Check("vhp scan: first token", ini.ReadVHPScan("S", "VHP", 0) == 2);
	Check("vhp scan: none", ini.ReadVHPScan("S", "VHPNone", 1) == 0);
	Check("vhp scan missing: default", ini.ReadVHPScan("S", "Missing", 1) == 1);
	Check("vhp scan unknown: default", ini.ReadVHPScan("S", "BadVHP", 2) == 2);
	if constexpr (Fixes::Enabled) {
		// No token: the executable hands strtok's null to _stricmp (a fault).
		Check("vhp scan, commas only: default (fixed)", ini.ReadVHPScan("S", "CommaVHP", 2) == 2);
	}
	// Super weapon action
	Check("sw action by name", ini.ReadSWAction("S", "Action", 0) == 72);
	Check("sw action missing: default", ini.ReadSWAction("S", "Missing", 37) == 37);
	Check("sw action unknown: 0", ini.ReadSWAction("S", "BadAction", 5) == 0);

	// Library Alpha 2 (RockPatch 1.05): [MousePointers] names custom
	// actions after the 73; only the first is one in this series (all of
	// them in Alpha 3).
	{
		CCINIClass pointers;
		pointers.WriteString("MousePointers", "NewPara", "259,10,4,516,-1");
		pointers.WriteString("MousePointers", "Second", "300,1,0,-1,-1");
		pointers.WriteString("C", "Action", "newpara");
		pointers.WriteString("C", "Second", "Second");
		pointers.WriteString("C", "Old", "PsychicReveal");
		pointers.WriteString("C", "Bad", "NoSuchAction");
		Library::Select(Library::Id::Alpha2);
		Library::Alpha2::Read_General(&pointers);
		Check("alpha2 action: a custom name, any case", pointers.ReadSWAction("C", "Action", 0) == 73);
		Check("alpha2 action: the second is none yet", pointers.ReadSWAction("C", "Second", 0) == 0);
		Check("alpha2 action: the executable's names", pointers.ReadSWAction("C", "Old", 0) == 72);
		Check("alpha2 action: unknown 0", pointers.ReadSWAction("C", "Bad", 5) == 0);
		Check("alpha2 action: a custom default", pointers.ReadSWAction("C", "Missing", 73) == 73);
		Check("alpha2 action: the name and cursor", std::strcmp(Library::Alpha2::Custom_Action_Name(73), "NewPara") == 0
			&& Library::Alpha2::Custom_Cursor(73) == 86 && Library::Alpha2::Custom_Cursor(74) == -1
			&& Library::Alpha2::Custom_Cursor(72) == -1);
		Library::Select(Library::Id::Alpha1);
		Check("alpha1 action: no custom names", pointers.ReadSWAction("C", "Action", 0) == 0
			&& Library::Alpha2::Custom_Cursor(73) == -1);
		// Library Alpha 3 (RockPatch 1.06): every entry is an action.
		Library::Select(Library::Id::Alpha3);
		Check("alpha3 action: the first and the second", pointers.ReadSWAction("C", "Action", 0) == 73
			&& pointers.ReadSWAction("C", "Second", 0) == 74);
		Check("alpha3 action: the second's name and cursor", std::strcmp(Library::Alpha2::Custom_Action_Name(74), "Second") == 0
			&& Library::Alpha2::Custom_Cursor(74) == 87 && Library::Alpha2::Custom_Cursor(75) == -1);
		Library::Clear();
		Check("cleared: no custom names", pointers.ReadSWAction("C", "Action", 0) == 0);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
