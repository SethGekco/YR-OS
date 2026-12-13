// Library Beta 3 (NPatch AE): -MOD<path> (ExtendedCommandLineSwitches
// .htm), a file found in the mod's folder before the game's, and
// DisableLoadScreenText from the primary rules file only (Misc.htm).

#include "file/ccfileclass.h"
#include "ini/cciniclass.h"
#include "library/alpha4.h"
#include "library/beta3.h"
#include "library/library.h"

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

bool Same(char const * text, char const * expected)
{
	return text != nullptr && std::strcmp(text, expected) == 0;
}

void Write(char const * path, char const * text)
{
	if (FILE * const file = std::fopen(path, "w")) {
		std::fputs(text, file);
		std::fclose(file);
	}
}

void TestSwitch()
{
	char const * const args[] = {"gamemd.exe", "-SPEEDCONTROL", "-modC:\\MyMod", "-MOD"};
	Library::Clear();
	Library::Select(Library::Id::Beta2);
	Library::Start_Up(4, args);
	Check("beta2: no mod folder", Same(Library::Beta3::Mod_Folder(), "") && Library::Beta3::Mod_File("rulesmd.ini") == nullptr);
	Library::Clear();
	Library::Select(Library::Id::Beta3);
	Library::Start_Up(4, args);
	Check("beta3: the folder after -MOD, any case, a '\\' added", Same(Library::Beta3::Mod_Folder(), "C:\\MyMod\\"));
	Check("a name of the game's own: in the folder", Same(Library::Beta3::Mod_File("rulesmd.ini"), "C:\\MyMod\\rulesmd.ini")
		&& Same(Library::Beta3::Mod_File("taunts\\tau1001.wav"), "C:\\MyMod\\taunts\\tau1001.wav"));
	Check("a name with a drive or a root: as it is", Library::Beta3::Mod_File("D:\\x.ini") == nullptr
		&& Library::Beta3::Mod_File("\\x.ini") == nullptr && Library::Beta3::Mod_File("") == nullptr);
	Library::Beta3::Set_Mod_Folder("mods/one");
	Check("a folder with '/': '/' added", Same(Library::Beta3::Mod_Folder(), "mods/one/"));
	Library::Beta3::Set_Mod_Folder("D:");
	Check("a drive: as given", Same(Library::Beta3::Mod_Folder(), "D:"));
	Library::Clear();
	Check("cleared: none", Same(Library::Beta3::Mod_Folder(), ""));
}

void TestFiles()
{
	char const * const folder = "beta3_mod_folder";
	char const * const name = "beta3_mod_probe.txt";
	char modPath[64];
	std::snprintf(modPath, sizeof(modPath), "%s/%s", folder, name);
	::mkdir(folder, 0755);
	Write(modPath, "mod");
	std::remove(name);

	Library::Clear();
	Library::Select(Library::Id::Beta3);
	{
		CCFileClass file(name);
		Check("no folder: not found", !file.Exists(false));
	}
	// Given with its '/' (the test host opens paths as given).
	Library::Beta3::Set_Mod_Folder("beta3_mod_folder/");
	{
		CCFileClass file(name);
		Check("in the mod's folder: found there", file.Exists(false) && Same(file.GetFileName(), modPath));
	}
	Write(name, "game");
	{
		CCFileClass file(name);
		Check("in both: the mod's first", Same(file.GetFileName(), modPath));
	}
	std::remove(modPath);
	{
		CCFileClass file(name);
		Check("only the game's: the game's", file.Exists(false) && Same(file.GetFileName(), name));
	}
	Library::Clear();
	std::remove(name);
	::rmdir(folder);
}

void TestPrimaryRules()
{
	CCINIClass * const before = CCINIClass::INI_Rules;
	CCINIClass rules;
	CCINIClass map;
	map.WriteString("General", "DisableLoadScreenText", "yes");
	CCINIClass::INI_Rules = &rules;

	Library::Clear();
	Library::Select(Library::Id::Beta2);
	Library::Read_General(&map);
	Check("beta2: a map's key read", Library::Alpha4::Load_Screen_Text_Disabled());
	Library::Clear();
	Library::Select(Library::Id::Beta3);
	Check("beta3: the rules file is the primary one", Library::Beta3::Primary_Rules(&rules)
		&& !Library::Beta3::Primary_Rules(&map));
	Library::Read_General(&map);
	Check("beta3: a map's key not read", !Library::Alpha4::Load_Screen_Text_Disabled());
	rules.WriteString("General", "DisableLoadScreenText", "yes");
	Library::Read_General(&rules);
	Check("beta3: the rules file's read", Library::Alpha4::Load_Screen_Text_Disabled());
	Library::Clear();
	CCINIClass::INI_Rules = before;
}

} // namespace

int main()
{
	TestSwitch();
	TestFiles();
	TestPrimaryRules();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
