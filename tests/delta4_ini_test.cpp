// Library Delta 4 (Phobos 0.4): INI include files ([$Include], -Include)
// and section inheritance ($Inherits=, -Inheritance); delta4ini.cpp.
#include "file/ccfileclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/library.h"

#include <cstdio>
#include <filesystem>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void Write(char const * name, std::string const & text)
{
	std::FILE * const out = std::fopen(name, "wb");
	std::fwrite(text.data(), 1, text.size(), out);
	std::fclose(out);
}

int Read(CCINIClass & ini, char const * section, char const * key)
{
	return ini.ReadInteger(section, key, -1);
}

void Load(CCINIClass & ini, char const * name)
{
	CCFileClass file(name);
	ini.ReadCCFile(&file, false, false);
}

void TestSwitches()
{
	Library::Delta4::Set_Ini_Switches(false, false);
	char const * const argv[] = {"gamemd.exe", "-SPEEDCONTROL", "-include", "-Inheritance"};
	Library::Delta4::Read_Switches(4, argv);
	Library::Clear();
	Check("switches: off outside the series", !Library::Delta4::Includes_On());
	Library::Select(Library::Id::Delta4);
	Check("switches: -include (any case)", Library::Delta4::Includes_On());
	Library::Clear();
	Library::Delta4::Set_Ini_Switches(false, false);
}

void TestIncludes()
{
	// main lists a, b and a missing file; a lists c; c lists main again
	// (a cycle) and its own values.
	Write("d4main.ini", "; main\n[$Include]\n0=d4a.ini\n1=d4b.ini\n2=d4none.ini\n[E1]\nStrength=200\nCost=5\n");
	Write("d4a.ini", "; a\n[$Include]\n3=d4c.ini\n[E1]\nStrength=300\nCost=10\n");
	Write("d4c.ini", "; c\n[E1]\nCost=20\nSpeed=4\n[$Include]\n4=d4a.ini\n");
	Write("d4b.ini", "; b\n[E1]\nCost=30\n[E2]\nStrength=50\n");
	{
		Library::Delta4::Set_Ini_Switches(true, false);
		Library::Clear();
		CCINIClass ini;
		Load(ini, "d4main.ini");
		Check("gamemd: no includes", Read(ini, "E1", "Strength") == 200 && Read(ini, "E2", "Strength") == -1);
	}
	{
		Library::Delta4::Set_Ini_Switches(false, false);
		Library::Select(Library::Id::Delta4);
		CCINIClass ini;
		Load(ini, "d4main.ini");
		Check("delta4 without -Include: no includes", Read(ini, "E1", "Strength") == 200
			&& Read(ini, "E2", "Strength") == -1 && ini.GetKeyCount("$Include") == 3);
		Library::Clear();
	}
	Library::Delta4::Set_Ini_Switches(true, false);
	Library::Select(Library::Id::Delta4);
	{
		CCINIClass ini;
		Load(ini, "d4main.ini");
		// main, then a, then a's c (depth first), then b.
		Check("a later file wins", Read(ini, "E1", "Strength") == 300);
		Check("depth first", Read(ini, "E1", "Cost") == 30 && Read(ini, "E1", "Speed") == 4);
		Check("new sections", Read(ini, "E2", "Strength") == 50);
		Check("the list section is used up", ini.GetKeyCount("$Include") == 0);
	}
	{
		// Gamma 1's [#include] (Ares, selected with Delta 4) is not read
		// with -Include on.
		Library::Select(Library::Id::Gamma1);
		Write("d4g1.ini", "; g1\n[#include]\n1=d4b.ini\n[E1]\nCost=1\n");
		CCINIClass ini;
		Load(ini, "d4g1.ini");
		Library::Gamma1::Read_Includes(&ini);
		Check("-Include: no [#include]", Read(ini, "E1", "Cost") == 1 && Read(ini, "E2", "Strength") == -1);
		Library::Delta4::Set_Ini_Switches(false, false);
		CCINIClass plain;
		Load(plain, "d4g1.ini");
		Library::Gamma1::Read_Includes(&plain);
		Check("without -Include: Gamma 1's [#include]", Read(plain, "E1", "Cost") == 30
			&& Read(plain, "E2", "Strength") == 50);
	}
	Library::Clear();
	Library::Delta4::Set_Ini_Switches(false, false);
}

void TestInheritance()
{
	Write("d4inherit.ini", "; inherit\n"
		"[P0]\nD=0\nF=7\n"
		"[P1]\n$Inherits=P0\nA=1\nB=1\n"
		"[P2]\nB=2\nC=2\nD=22\n"
		"[CHILD]\n$Inherits=P1, P2\nA=9\n"
		"[LOOP1]\n$Inherits=LOOP2\n"
		"[LOOP2]\n$Inherits=LOOP1\nL=5\n");
	{
		Library::Delta4::Set_Ini_Switches(false, true);
		Library::Clear();
		CCINIClass ini;
		Load(ini, "d4inherit.ini");
		Check("gamemd: nothing inherited", Read(ini, "CHILD", "B") == -1);
	}
	{
		Library::Delta4::Set_Ini_Switches(false, false);
		Library::Select(Library::Id::Delta4);
		CCINIClass ini;
		Load(ini, "d4inherit.ini");
		Check("delta4 without -Inheritance: nothing inherited", Read(ini, "CHILD", "B") == -1);
		Library::Clear();
	}
	Library::Delta4::Set_Ini_Switches(false, true);
	Library::Select(Library::Id::Delta4);
	{
		CCINIClass ini;
		Load(ini, "d4inherit.ini");
		Check("its own value", Read(ini, "CHILD", "A") == 9);
		Check("the first parent's", Read(ini, "CHILD", "B") == 1);
		Check("the second parent's", Read(ini, "CHILD", "C") == 2);
		Check("depth first: the first parent's parent before the second parent", Read(ini, "CHILD", "D") == 0);
		Check("a grandparent's", Read(ini, "CHILD", "F") == 7);
		Check("none: the default", Read(ini, "CHILD", "E") == -1);
		Check("present for Exists", ini.Exists("CHILD", "C") && !ini.Exists("CHILD", "E"));
		char text[16] = {};
		Check("strings too", ini.ReadString("CHILD", "B", "", text, sizeof text) == 1 && text[0] == '1');
		Check("a parent unchanged", Read(ini, "P2", "A") == -1 && Read(ini, "P1", "D") == 0);
		Check("a cycle ends", Read(ini, "LOOP1", "L") == 5 && Read(ini, "LOOP1", "M") == -1);
		// Writing to the child does not touch the parent.
		ini.WriteString("CHILD", "B", "11");
		Check("a written value is the child's own", Read(ini, "CHILD", "B") == 11 && Read(ini, "P1", "B") == 1);
		// A parent removed: the next one answers.
		ini.Clear("P1", nullptr);
		Check("a removed parent passed over", Read(ini, "CHILD", "D") == 22);
		ini.Clear("CHILD", nullptr);
		Check("a removed child", Read(ini, "CHILD", "C") == -1);
	}
	{
		// Merging a second file: its sections with $Inherits= count too.
		Write("d4more.ini", "; more\n[KID]\n$Inherits=P2\n");
		CCINIClass ini;
		Load(ini, "d4inherit.ini");
		Load(ini, "d4more.ini");
		Check("a merged file's child", Read(ini, "KID", "C") == 2);
	}
	Library::Clear();
	Library::Delta4::Set_Ini_Switches(false, false);
}

} // namespace

int main()
{
	std::filesystem::path const before = std::filesystem::current_path();
	std::filesystem::path const dir = std::filesystem::temp_directory_path() / "openyr_delta4_ini_test";
	std::filesystem::remove_all(dir);
	std::filesystem::create_directories(dir);
	std::filesystem::current_path(dir);
	TestSwitches();
	TestIncludes();
	TestInheritance();
	std::filesystem::current_path(before);
	std::filesystem::remove_all(dir);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
