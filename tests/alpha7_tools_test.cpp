// Library Alpha 7's modder tools: the MapSnapshot command
// (RockPatch_Docs_Use_MapSnap.htm) and -OUTMISSINGSTRS
// (RockPatch_Docs_ExtendedCommandLineSwitches.htm).

#include "w10a_world.h"

#include "command/commandclass.h"
#include "library/alpha7.h"
#include "library/library.h"
#include "text/stringtable.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>

using namespace W10a;

namespace {

std::set<std::string> taken;

bool Taken(char const * name)
{
	return taken.count(name) != 0;
}

void TestSnapshotName()
{
	char name[0x20];
	taken.clear();
	Check("none taken: SNAP0001.MAP", Library::Alpha7::Snapshot_Name(name, Taken)
		&& std::strcmp(name, "SNAP0001.MAP") == 0);
	taken.insert("SNAP0001.MAP");
	taken.insert("SNAP0002.MAP");
	Check("two taken: SNAP0003.MAP", Library::Alpha7::Snapshot_Name(name, Taken)
		&& std::strcmp(name, "SNAP0003.MAP") == 0);
	taken.clear();
}

void TestCommand()
{
	int const count = CommandClass::Array.Count;
	Library::Clear();
	Library::Select(Library::Id::Alpha6);
	Library::Alpha7::Add_Commands();
	Check("alpha6: no command added", CommandClass::Array.Count == count);
	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Library::Alpha7::Add_Commands();
	Check("alpha7: MapSnapshot added last", CommandClass::Array.Count == count + 1
		&& std::strcmp(CommandClass::Array.Items[count]->GetName(), "MapSnapshot") == 0
		&& CommandClass::Array.Items[count]->GetUIName() != nullptr
		&& CommandClass::Array.Items[count]->GetUICategory() != nullptr);
	if (CommandClass::Array.Count == count + 1) {
		delete CommandClass::Array.Items[count];
		CommandClass::Array.RemoveItem(count);
	}
	Library::Clear();
}

std::string Contents(std::filesystem::path const & path)
{
	std::ifstream file(path);
	return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

void TestMissingStrings()
{
	std::filesystem::path const before = std::filesystem::current_path();
	std::filesystem::path const dir = std::filesystem::temp_directory_path() / "openyr_alpha7_tools_test";
	std::filesystem::remove_all(dir);
	std::filesystem::create_directories(dir);
	std::filesystem::current_path(dir);
	StringTable::IsLoaded = true;
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;

	char const * const args[] = {"gamemd.exe", "-SPEEDCONTROL", "-OutMissingStrs"};
	Library::Clear();
	Library::Select(Library::Id::Alpha6);
	Library::Start_Up(3, args);
	StringTable::LoadString("A7:Missing", nullptr, "test", 0);
	Check("alpha6: no misstrout.txt", !std::filesystem::exists(dir / "misstrout.txt"));
	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Library::Start_Up(3, args);
	StringTable::LoadString("A7:Missing", nullptr, "test", 0);
	StringTable::LoadString("A7:Missing", nullptr, "test", 0);
	StringTable::LoadString("A7:Other", nullptr, "test", 0);
	Check("alpha7: each miss a line", Contents(dir / "misstrout.txt") == "A7:Missing\nA7:Missing\nA7:Other\n");
	Library::Clear();
	StringTable::LoadString("A7:After", nullptr, "test", 0);
	Check("cleared: closed", Contents(dir / "misstrout.txt") == "A7:Missing\nA7:Missing\nA7:Other\n");
	char const * const plain[] = {"gamemd.exe", "-OUTMISSINGSTRSX"};
	std::filesystem::remove(dir / "misstrout.txt");
	Library::Select(Library::Id::Alpha7);
	Library::Start_Up(2, plain);
	Check("another switch: none", !std::filesystem::exists(dir / "misstrout.txt"));
	Library::Clear();
	std::filesystem::current_path(before);
	std::filesystem::remove_all(dir);
}

} // namespace

int main()
{
	static World world;
	TestSnapshotName();
	TestCommand();
	TestMissingStrings();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
