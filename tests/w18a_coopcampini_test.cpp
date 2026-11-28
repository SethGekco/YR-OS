// The cooperative campaigns of CoopCampMD.ini: the loader, the lookups and
// the destructor (wave 18a). Expected values by hand from the disassembly;
// the file is written by the test. Without a string table every
// CampaignName is the string table's fatal text.
// VERIFIES 0x49DB00
// VERIFIES 0x49E3B0
// VERIFIES 0x49E400
// VERIFIES 0x49E4F0
// VERIFIES 0x49E740
// VERIFIES 0x49B390
// VERIFIES 0x49CAF0
#include "coopcamp/coopcampaignclass.h"
#include "coopcamp/coopcampaignini.h"

#include "file/rawfileclass.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "text/stringtable.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <new>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

char const * const fileName = "CoopCampMD.ini";

void WriteFile(std::string const & text)
{
	RawFileClass file(fileName);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(text.data(), static_cast<int>(text.size()));
	file.Close();
}

void RemoveFile()
{
	RawFileClass file(fileName);
	file.DeleteFile();
}

std::string const campaigns = "[Campaigns]\n1=CAMPA\n2=CAMPB\n3=CAMPC\n4=MISSING\n\n"
	"[CAMPA]\nNumberOfCampaignMaps=2\nCampaignName=Name:A\nCampaignLoadScreen=ls1.shp\n"
	"CampaignLoadScreenPallet=ls1.pal\nCampaignAI=Hard\nMap1=coopa1.map,brief1,extra1\nMap2=coopa2.map,b2,x2\n"
	"CampaignPlayer1=Americans,British\nCampaignEnemy1=Russians\nCampaignPlayer2=Germans\n"
	"CampaignEnemy2=Cuba,Libya,Iraq\n\n"
	"[CAMPB]\nNumberOfCampaignMaps=1\nMap1=COOPB1.MAP,c,d\n\n"
	"[CAMPC]\nNumberOfCampaignMaps=1\nMap1=only.map\n";

bool Names(DynamicVectorClass<char *> const * list, std::initializer_list<char const *> names)
{
	if (list == nullptr || list->Count != static_cast<int>(names.size())) {
		return false;
	}
	int i = 0;
	for (char const * name : names) {
		if (std::strcmp(list->Items[i++], name) != 0) {
			return false;
		}
	}
	return true;
}

bool Map(CoopCampaignINIClass::Entry const & entry, int map, char const * a, char const * b, char const * c)
{
	return std::strcmp(entry.Maps[map][0], a) == 0 && std::strcmp(entry.Maps[map][1], b) == 0
		&& std::strcmp(entry.Maps[map][2], c) == 0;
}

// The fatal text as the 0x102-byte copy holds it.
bool IsFatalText(WideChar const * name)
{
	if (name == nullptr) {
		return false;
	}
	WideChar const * const fatal = StringTable::FatalText;
	int i = 0;
	for (; i < 0x80 && fatal[i] != 0; ++i) {
		if (name[i] != fatal[i]) {
			return false;
		}
	}
	return name[i] == 0;
}

void TestLoad()
{
	WriteFile(campaigns);
	auto * const table = new CoopCampaignINIClass;
	table->Load();
	Check("load: loaded, four campaigns", table->Loaded && table->Count == 4 && table->Entries != nullptr);
	if (table->Count == 4) {
		CoopCampaignINIClass::Entry const & a = table->Entries[0];
		Check("load: A's index, name, AI, screens", a.Index == 0 && IsFatalText(a.Name)
			&& std::strcmp(a.AI, "Hard") == 0 && a.LoadScreen == "ls1.shp" && a.LoadScreenPalette == "ls1.pal");
		Check("load: A's maps", a.MapCount == 2 && Map(a, 0, "coopa1.map", "brief1", "extra1")
			&& Map(a, 1, "coopa2.map", "b2", "x2"));
		Check("load: A's players", a.Players.Count == 2 && Names(a.Players.Items[0], {"Americans", "British"})
			&& Names(a.Players.Items[1], {"Germans"}));
		Check("load: A's enemies", a.Enemies.Count == 2 && Names(a.Enemies.Items[0], {"Russians"})
			&& Names(a.Enemies.Items[1], {"Cuba", "Libya", "Iraq"}));

		CoopCampaignINIClass::Entry const & b = table->Entries[1];
		Check("load: B without a name, AI Easy, empty screens", b.Index == 1 && b.Name == nullptr
			&& std::strcmp(b.AI, "Easy") == 0 && b.LoadScreen == "" && b.LoadScreenPalette == "");
		Check("load: B's map, empty lists", b.MapCount == 1 && Map(b, 0, "COOPB1.MAP", "c", "d")
			&& b.Players.Count == 1 && Names(b.Players.Items[0], {}) && b.Enemies.Count == 1
			&& Names(b.Enemies.Items[0], {}));

		CoopCampaignINIClass::Entry const & c = table->Entries[2];
		Check("load: C's one name, the others empty", c.MapCount == 1 && Map(c, 0, "only.map", "", ""));

		CoopCampaignINIClass::Entry const & missing = table->Entries[3];
		Check("load: a missing section: no maps (a block all the same), Easy", missing.Index == 3
			&& missing.MapCount == 0 && missing.Maps != nullptr && missing.Players.Count == 0
			&& std::strcmp(missing.AI, "Easy") == 0 && missing.Name == nullptr);
	}
	Check("load: the file's sections are this INI's", table->GetSection("CAMPA") != nullptr);

	// The lookups.
	CoopCampaignINIClass::Entry * found = nullptr;
	Check("get: 1", table->GetEntry(1, &found) && found == &table->Entries[1]);
	found = reinterpret_cast<CoopCampaignINIClass::Entry *>(0x10);
	Check("get: -1 nulls", !table->GetEntry(-1, &found) && found == nullptr);
	found = reinterpret_cast<CoopCampaignINIClass::Entry *>(0x10);
	Check("get: Count nulls", !table->GetEntry(4, &found) && found == nullptr);
	Check("find: a first name, case ignored", table->FindEntry("COOPA1.MAP", &found) && found == &table->Entries[0]);
	Check("find: a prefix", table->FindEntry("coopb1.map.extra", &found) && found == &table->Entries[1]);
	Check("find: a second name", table->FindEntry("B2", &found) && found == &table->Entries[0]);
	Check("find: an empty name matches anything (C)", table->FindEntry("nothing", &found)
		&& found == &table->Entries[2]);
	int count = 0;
	Check("count", table->GetCount(&count) && count == 4);

	if constexpr (Fixes::Enabled) {
		// FIX CoopIniNamesNullName: B, C and the missing section have no Name.
		DynamicVectorClass<WideChar *> names;
		Check("names: true", table->GetNames(names));
		Check("names: the capacity, the count untouched", names.Capacity == 4 && names.Count == 0);
		Check("names: copies, an empty one for none", IsFatalText(names.Items[0]) && names.Items[1][0] == 0
			&& names.Items[3][0] == 0);
		for (int i = 0; i < names.Capacity; ++i) {
			::operator delete(names.Items[i]);
		}
	}
	// Every campaign with a Name (the executable's wcscpy reads through a
	// null one): each copied.
	WideChar const named[] = {'N', 'a', 'm', 'e', 'd', 0};
	for (int i : {1, 2, 3}) {
		if (table->Count == 4 && table->Entries[i].Name == nullptr) {
			table->Entries[i].Name = static_cast<WideChar *>(::operator new(0x102));
			std::memcpy(table->Entries[i].Name, named, sizeof(named));
		}
	}
	{
		DynamicVectorClass<WideChar *> names;
		Check("names (all named): true", table->GetNames(names));
		Check("names (all named): the capacity, the count untouched", names.Capacity == 4 && names.Count == 0);
		Check("names (all named): copies", IsFatalText(names.Items[0])
			&& std::memcmp(names.Items[1], named, sizeof(named)) == 0
			&& std::memcmp(names.Items[2], named, sizeof(named)) == 0
			&& std::memcmp(names.Items[3], named, sizeof(named)) == 0);
		for (int i = 0; i < names.Capacity; ++i) {
			::operator delete(names.Items[i]);
		}
	}

	// The destructor: the list gone, not loaded, the count left.
	alignas(CoopCampaignINIClass) static unsigned char storage[sizeof(CoopCampaignINIClass)];
	auto * const placed = new (storage) CoopCampaignINIClass;
	placed->Load();
	placed->~CoopCampaignINIClass();
	Check("destructor: cleared", placed->Entries == nullptr && !placed->Loaded && placed->Count == 4);
	delete table;
}

void TestLazyAndMissing()
{
	// The first reader loads; a file without an empty name finds nothing
	// for a name no map starts.
	WriteFile("[Campaigns]\n1=CAMPB\n\n[CAMPB]\nNumberOfCampaignMaps=1\nMap1=COOPB1.MAP,c,d\n");
	{
		CoopCampaignINIClass table;
		CoopCampaignINIClass::Entry * found = reinterpret_cast<CoopCampaignINIClass::Entry *>(0x10);
		Check("lazy: nothing found, the result untouched", !table.FindEntry("nothing", &found)
			&& found == reinterpret_cast<CoopCampaignINIClass::Entry *>(0x10));
		Check("lazy: loaded by the lookup", table.Loaded && table.Count == 1);
	}
	// No [Campaigns] keys: loaded, no list.
	WriteFile("[Campaigns]\n\n[Other]\nA=1\n");
	{
		CoopCampaignINIClass table;
		int count = -1;
		Check("empty: loaded, none", table.GetCount(&count) && count == 0 && table.Entries == nullptr);
	}
	// No file: not loaded; GetNames refuses.
	RemoveFile();
	{
		CoopCampaignINIClass table;
		int count = -1;
		Check("missing: not loaded", !table.GetCount(&count) && count == 0 && table.Entries == nullptr);
		DynamicVectorClass<WideChar *> names;
		Check("missing: no names", !table.GetNames(names) && names.Capacity == 0);
	}
	Check("the global is built and empty", !CoopCampaignINIClass::Instance.Loaded
		&& CoopCampaignINIClass::Instance.Entries == nullptr);
}

// SetCampaign on the global: each map one of its three names, as the
// scenario's generator picks them (the same seed asked again for the
// expected picks).
void TestSetCampaign()
{
	WriteFile(campaigns);
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	scenario.Random = Randomizer(77u);
	Randomizer expected(77u);
	int const first = expected.RandomRanged(0, 2);
	int const second = expected.RandomRanged(0, 2);
	char const * const names[2][3] = {{"coopa1.map", "brief1", "extra1"}, {"coopa2.map", "b2", "x2"}};

	CoopCampaignClass coop;
	coop.Scores[3] = 9;
	coop.Unknown68 = 5;
	Check("set: 4 is past the campaigns", !coop.SetCampaign(4) && !coop.IsSet);
	Check("set: the global loaded by it", CoopCampaignINIClass::Instance.Loaded
		&& CoopCampaignINIClass::Instance.Count == 4);
	Check("set: -1 refused", !coop.SetCampaign(-1));
	Check("set: 0", coop.SetCampaign(0));
	Check("set: set, map 0, the scores cleared", coop.IsSet && coop.MapIndex == 0 && coop.CampaignIndex == 0
		&& coop.Scores[3] == 0 && coop.Unknown68 == 0);
	Check("set: two maps, each one of its names", coop.MapCount == 2 && coop.Maps != nullptr
		&& std::strcmp(coop.Maps[0], names[0][first]) == 0 && std::strcmp(coop.Maps[1], names[1][second]) == 0);
	char * const kept = coop.Maps[0];
	coop.MapIndex = 1;
	Check("set: 0 again", coop.SetCampaign(0));
	Check("set: again: the maps kept, map -1", coop.Maps[0] == kept && coop.MapIndex == -1 && coop.MapCount == 2);
	Check("set: 1", coop.SetCampaign(1) && coop.MapCount == 1 && coop.MapIndex == 0 && coop.CampaignIndex == 1);
	ScenarioClass::Instance = nullptr;
}

} // namespace

int main()
{
	TestLoad();
	TestLazyAndMissing();
	TestSetCampaign();
	RemoveFile();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w18a_coopcampini: all passed\n");
	return 0;
}
