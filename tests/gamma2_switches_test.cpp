// Library Gamma 2 (Ares 0.2): the command line (-LOG for -DEBUG,
// -AI-CONTROL, -STRICT; 0.1's -CD), ares.ini's DirectX.Force default and
// the RMG's [URBAN] lists.

#include "w10a_world.h"

#include "command/commandclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "pending/seams_media.h"
#include "platform/ddrawmode.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace W10a;

namespace {

int Commands_Added()
{
	int const before = CommandClass::Array.Count;
	Library::Gamma1::Add_Commands();
	int const added = CommandClass::Array.Count - before;
	while (CommandClass::Array.Count > before) {
		CommandClass * const made = CommandClass::Array.Items[CommandClass::Array.Count - 1];
		CommandClass::Array.RemoveItem(CommandClass::Array.Count - 1);
		delete made;
	}
	return added;
}

void Start(char const * a, char const * b = nullptr)
{
	char const * argv[3] = {"gamemd.exe", a, b};
	Library::Gamma1::Start_Up(b != nullptr ? 3 : 2, argv);
}

void Close()
{
	if (Library::Gamma1::Logging()) {
		std::string const name = Library::Gamma1::Log_Name();
		Library::Gamma1::Close_Log();
		std::remove(name.c_str());
	}
}

void TestSwitches()
{
	std::remove("ares.ini");
	bool const oldNoCD = Seam::Media_NoCD;

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Start("-debug");
	Check("gamma1: -DEBUG logs", Library::Gamma1::Logging());
	Close();
	Start("-LOG");
	Check("gamma1: -LOG does not", !Library::Gamma1::Logging());
	Check("gamma1: four commands, AI control always", Commands_Added() == 4);
	Start("-STRICT");
	Check("gamma1: no -STRICT", !Library::Gamma1::Strict_Switch());
	Check("gamma1: DirectX.Force not given, gamemd's", Platform::DirectDrawDriver == 0);
	Seam::Media_NoCD = false;
	Start("-CD");
	Check("gamma1: -CD, no disc", Seam::Media_NoCD);
	Seam::Media_NoCD = false;

	Library::Select(Library::Id::Gamma2);
	Start("-DEBUG");
	Check("gamma2: -DEBUG does not log", !Library::Gamma1::Logging());
	Start("-log");
	Check("gamma2: -LOG logs", Library::Gamma1::Logging());
	Close();
	Check("gamma2: DirectX.Force not given, hardware", Platform::DirectDrawDriver == 1);
	Start("-NOLOGO");
	Check("gamma2 without -AI-CONTROL: the base plan, no AI control", Commands_Added() == 4);
	Start("-AI-CONTROL", "-STRICT");
	Check("gamma2 with -AI-CONTROL: five", Commands_Added() == 5);
	Check("gamma2: -STRICT", Library::Gamma1::Strict_Switch());
	Library::Clear();
	Check("cleared: no -STRICT", !Library::Gamma1::Strict_Switch());

	// ares.ini's emulation over the default.
	std::FILE * const ini = std::fopen("ares.ini", "wb");
	std::fputs("[Graphics.Advanced]\nDirectX.Force=emulation\n", ini);
	std::fclose(ini);
	Library::Select(Library::Id::Gamma2);
	Start("-NOLOGO");
	Check("gamma2: the key's emulation", Platform::DirectDrawDriver == 2);
	Library::Clear();
	std::remove("ares.ini");
	Seam::Media_NoCD = oldNoCD;
}

bool Is(char const * const * list, int index, char const * name)
{
	return list != nullptr && std::strcmp(list[index], name) == 0;
}

void TestUrban()
{
	std::remove("RGDMD.INI");
	CCINIClass rmg;
	rmg.WriteString("URBAN", "Structures", "G2BLDA, G2BLDB");
	rmg.WriteString("URBAN", "Vehicles", "G2CAR");
	int count = 0;
	int infantry = 0;

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Read_Urban(&rmg);
	char const * const * list = Library::Gamma1::Town_Buildings(count);
	Check("gamma1: the hard-coded thirteen", count == 13 && Is(list, 0, "CABUNK01"));

	Library::Select(Library::Id::Gamma2);
	Library::Gamma1::Read_Urban(&rmg);
	list = Library::Gamma1::Town_Buildings(count);
	Check("gamma2: the rules' structures", count == 2 && Is(list, 0, "G2BLDA") && Is(list, 1, "G2BLDB"));
	list = Library::Gamma1::Town_People(count, infantry);
	Check("gamma2: the default infantry, the given vehicle", count == 7 && infantry == 6 && Is(list, 0, "CIV1")
		&& Is(list, 6, "G2CAR"));

	std::FILE * const file = std::fopen("RGDMD.INI", "wb");
	std::fputs("[URBAN]\nInfantry=G2MAN\nStructures=\n", file);
	std::fclose(file);
	Library::Gamma1::Read_Urban(&rmg);
	list = Library::Gamma1::Town_People(count, infantry);
	Check("RGDMD.INI over it: its infantry", count == 2 && infantry == 1 && Is(list, 0, "G2MAN")
		&& Is(list, 1, "G2CAR"));
	list = Library::Gamma1::Town_Buildings(count);
	Check("an empty list keeps the one before", count == 2 && Is(list, 0, "G2BLDA"));
	std::remove("RGDMD.INI");

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	list = Library::Gamma1::Town_Buildings(count);
	Check("cleared: the hard-coded ones", count == 13);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestSwitches();
	TestUrban();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
