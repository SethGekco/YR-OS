#include "library/alpha7.h"

#include "command/commandclass.h"
#include "file/rawfileclass.h"
#include "library/library.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"

#include <cstdio>
#include <cstring>
#include <new>

// Not game functions: library Alpha 7's modder tools, the MapSnapshot
// command (RockPatch_Docs_Use_MapSnap.htm) and -OUTMISSINGSTRS
// (RockPatch_Docs_ExtendedCommandLineSwitches.htm); alpha7.h.

namespace Library {
namespace Alpha7 {

namespace {

// misstrout.txt while -OUTMISSINGSTRS writes it.
std::FILE * MissingFile = nullptr;

// Whether `arg` is the switch in any letter case.
bool Is_Missing_Switch(char const * arg)
{
	char const name[] = "-OUTMISSINGSTRS";
	std::size_t index = 0;
	for (; name[index] != '\0'; ++index) {
		char c = arg[index];
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
		if (c != name[index]) {
			return false;
		}
	}
	return arg[index] == '\0';
}

bool File_Exists(char const * name)
{
	RawFileClass file(name);
	return file.Exists(false);
}

// "Map snapshot" in the keyboard options' "Interface" category (the help:
// "select "Interface" category, select "Map snapshot""), keyboardmd.ini
// MapSnapshot=.
class MapSnapshotCommand : public CommandClass
{
public:
	MapSnapshotCommand() {}
	virtual ~MapSnapshotCommand() {}

	virtual char const * GetName() const
	{
		return "MapSnapshot";
	}
	virtual WideChar const * GetUIName() const
	{
		return u"Map snapshot";
	}
	virtual WideChar const * GetUICategory() const
	{
		return StringTable::LoadString("TXT_INTERFACE", nullptr, "alpha7tools.cpp", 0);
	}
	virtual WideChar const * GetUIDescription() const
	{
		return u"Saves the map as SNAPxxxx.MAP.";
	}
	virtual void Execute(unsigned) const
	{
		Take_Snapshot();
	}
};

} // namespace

void Start_Tools(int argc, char const * const * argv)
{
	if (!Renamed() || MissingFile != nullptr) {
		return;
	}
	for (int index = 1; index < argc; ++index) {
		if (argv[index] != nullptr && Is_Missing_Switch(argv[index])) {
			MissingFile = std::fopen("misstrout.txt", "w");
			return;
		}
	}
}

void Note_Missing(char const * label)
{
	// "Each string can be repeated many times": every miss, one per line.
	if (MissingFile != nullptr && label != nullptr) {
		std::fputs(label, MissingFile);
		std::fputc('\n', MissingFile);
		std::fflush(MissingFile);
	}
}

void Add_Commands()
{
	if (!Renamed()) {
		return;
	}
	CommandClass * const command = new (std::nothrow) MapSnapshotCommand;
	if (command != nullptr) {
		CommandClass::Array.AddItem(command);
	}
}

bool Snapshot_Name(char * name, bool (*exists)(char const *))
{
	if (exists == nullptr) {
		exists = File_Exists;
	}
	// "SNAPxxxx.MAP (xxxx - number like 0001, 0002)": the first free.
	for (int number = 1; number <= 9999; ++number) {
		std::sprintf(name, "SNAP%04d.MAP", number);
		if (!exists(name)) {
			return true;
		}
	}
	return false;
}

void Take_Snapshot()
{
	char name[0x20];
	if (!Snapshot_Name(name, nullptr)) {
		return;
	}
	// A campaign's map as a mission's (its houses), a multiplayer game's as
	// a multiplayer map (its preview); "It's standart MAP file".
	bool const multiplayer = static_cast<int>(SessionClass::Instance.GameMode) != 0;
	ScenarioClass::Write_Scenario_INI(name, multiplayer);
}

void Reset_Tools()
{
	if (MissingFile != nullptr) {
		std::fclose(MissingFile);
		MissingFile = nullptr;
	}
}

} // namespace Alpha7
} // namespace Library
