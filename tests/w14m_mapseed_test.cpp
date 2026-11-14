// VERIFIES 0x595680 (MapSeedClass::MapSeedClass)
// VERIFIES 0x597760 (MapSeedClass::SaveMission)
// VERIFIES 0x597A30 (MapSeedClass::LoadMission)
// VERIFIES 0x597D50 (MapSeedClass::DeleteMission)
// VERIFIES 0x597D60 (MapSeedClass::GetFileEntry)
//
// Wave 14b, middle range: the random map dialog's settings and their
// files. Expected values by hand from the pseudocode and the disassembly.
// The file is written into the working directory and read back as text
// (the INI writer and reader are verified elsewhere), then loaded into a
// second dialog; it is deleted at the end.
#include "mapseed/mapseedclass.h"

#include "text/stringtable.h"

#include <cstdio>
#include <cstring>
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

bool SameText(WideChar const * text, char const * expected)
{
	std::size_t i = 0;
	for (; expected[i] != '\0'; ++i) {
		if (text[i] != static_cast<WideChar>(static_cast<unsigned char>(expected[i]))) {
			return false;
		}
	}
	return text[i] == 0;
}

std::string ReadAll(char const * name)
{
	std::string text;
	std::FILE * const file = std::fopen(name, "rb");
	if (file == nullptr) {
		return text;
	}
	char buffer[512];
	std::size_t got;
	while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0) {
		text.append(buffer, got);
	}
	std::fclose(file);
	return text;
}

char const FileName[] = "W14MSEED.SED";

void TestConstruct()
{
	MapSeedClass seed;
	Check("new: the defaults", seed.Theater == 0 && seed.MapType == 1 && seed.Resources == 1 && seed.Ruggedness == 0
		&& seed.Time == 1 && seed.WaterAmount == 0 && seed.NumPlayers == 2 && seed.Tiberium == 0
		&& seed.TiberiumLayout == 0 && seed.Vegetation == 0 && seed.UrbanPresence == 0 && seed.Width == 0
		&& seed.Height == 0 && seed.Accessibility == 0 && seed.RegionSize == 0 && seed.Seed == -1);
	Check("new: the dialog's part", std::strcmp(seed.Extension, "SED") == 0 && seed.SpaceRequirement == 0x800
		&& seed.Mode == 0 && seed.FileEntries.Count == 0);
	Check("new: the description is its own buffer, empty without a table",
		seed.Description == seed.DescriptionBuffer && seed.DescriptionBuffer[0] == 0);

	// With a table loaded (here without the label) the description text
	// is copied in: the table's "missing" text.
	StringTable::IsLoaded = true;
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;
	MapSeedClass described;
	Check("new: with a table, the description copied", SameText(described.DescriptionBuffer,
		"MISSING:'TXT_RANDOM_MAP_DESCRIPTION'"));
	StringTable::Unload();
}

void TestSaveLoad()
{
	MapSeedClass seed;
	Check("save: no name, false", !seed.SaveMission(nullptr, u"x"));
	seed.Theater = 2;
	seed.MapType = 3;
	seed.Resources = 4;
	seed.Ruggedness = 5;
	seed.Time = 6;
	seed.WaterAmount = 7;
	seed.NumPlayers = 8;
	seed.Tiberium = 9;
	seed.TiberiumLayout = 10;
	seed.Vegetation = 11;
	seed.UrbanPresence = 12;
	seed.Width = 100;
	seed.Height = 80;
	seed.Accessibility = 13;
	seed.RegionSize = 14;
	seed.Seed = 123456;
	Check("save: true", seed.SaveMission(FileName, u"Hi"));
	Check("save: the description kept", SameText(seed.DescriptionBuffer, "Hi"));

	std::string const text = ReadAll(FileName);
	Check("save: one section", text.find("[RandomMap]") == 0);
	// The keys in the order written.
	char const * const keys[] = {"Description=", "Width=100", "Height=80", "NumPlayers=8", "Seed=123456",
		"MapType=3", "Theater=2", "Time=6", "RegionSize=14", "Ruggedness=5", "Accessibility=13", "WaterAmount=7",
		"Tiberium=9", "TiberiumLayout=10", "Vegetation=11", "UrbanPresence=12", "Resources=4"};
	std::size_t at = 0;
	bool ordered = true;
	for (char const * key : keys) {
		std::size_t const found = text.find(std::string("\n") + key, at);
		if (found == std::string::npos) {
			std::printf("  missing %s\n", key);
			ordered = false;
			break;
		}
		at = found + 1;
	}
	Check("save: every key, in order", ordered);

	// Read back into a fresh dialog.
	MapSeedClass loaded;
	Check("load: no name, false", !loaded.LoadMission(nullptr));
	Check("load: true", loaded.LoadMission(FileName));
	Check("load: the settings", loaded.Theater == 2 && loaded.MapType == 3 && loaded.Resources == 4
		&& loaded.Ruggedness == 5 && loaded.Time == 6 && loaded.WaterAmount == 7 && loaded.NumPlayers == 8
		&& loaded.Tiberium == 9 && loaded.TiberiumLayout == 10 && loaded.Vegetation == 11 && loaded.UrbanPresence == 12
		&& loaded.Width == 100 && loaded.Height == 80 && loaded.Accessibility == 13 && loaded.RegionSize == 14
		&& loaded.Seed == 123456);
	Check("load: the description", SameText(loaded.DescriptionBuffer, "Hi"));

	// No description given: the buffer is left, no Description key.
	seed.DescriptionBuffer[0] = u'Z';
	seed.DescriptionBuffer[1] = 0;
	Check("save: no description", seed.SaveMission(FileName, nullptr) && seed.DescriptionBuffer[0] == u'Z');
	Check("save: no Description key", ReadAll(FileName).find("Description=") == std::string::npos);
	// A missing key keeps the setting; a missing description reads the
	// string table's text (none loaded: its fatal text).
	MapSeedClass partial;
	partial.Seed = 7;
	std::FILE * const file = std::fopen(FileName, "wb");
	if (file != nullptr) {
		std::fputs("[RandomMap]\nWidth=50\n", file);
		std::fclose(file);
	}
	Check("load: a short file", partial.LoadMission(FileName) && partial.Width == 50 && partial.Seed == 7
		&& partial.MapType == 1);
	// The table's answer for the label, cut to the buffer.
	WideChar const * const fallback = StringTable::LoadString("TXT_RANDOM_MAP_DESCRIPTION", nullptr, "", 0);
	bool same = fallback != nullptr && fallback[0] != 0;
	for (int i = 0; same && i < 0x7F; ++i) {
		same = partial.DescriptionBuffer[i] == fallback[i];
		if (fallback[i] == 0) {
			break;
		}
	}
	Check("load: the description's fallback", same);

	Check("delete: there", seed.DeleteMission(FileName));
	Check("delete: gone", std::fopen(FileName, "rb") == nullptr);
	Check("delete: not there", !seed.DeleteMission(FileName));
	Check("load: no file, false", !loaded.LoadMission(FileName));
}

// The dialog's entry for a found file: the description from the file, the
// name and the time from the find data.
void Write(char const * name, char const * text)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file != nullptr) {
		std::fputs(text, file);
		std::fclose(file);
	}
}

void TestFileEntry()
{
	MapSeedClass seed;
	FindFileData found;
	std::strcpy(found.FileName, FileName);
	std::strcpy(found.AlternateFileName, "ALT.SED");
	found.LastWriteTime[0] = 0x11111111u;
	found.LastWriteTime[1] = 0x22222222u;
	// The description as SaveMission writes it (code units in hex).
	Check("entry: a saved map", seed.SaveMission(FileName, u"Island run"));

	FileEntryClass entry;
	for (WideChar & c : entry.Name) {
		c = u'#';
	}
	entry.TechLevel = 9;
	entry.HouseIndex = 9;
	Check("entry: no find data, false", !seed.GetFileEntry(entry, nullptr) && entry.TechLevel == 9);
	Check("entry: true", seed.GetFileEntry(entry, &found));
	bool zeros = true;
	for (int i = 10; i < 0x80; ++i) {
		zeros = zeros && entry.Name[i] == 0;
	}
	Check("entry: the description, the rest of the name zeros", SameText(entry.Name, "Island run") && zeros);
	Check("entry: valid", entry.IsValid && !entry.IsWrongVersion);
	Check("entry: tech level and house 0", entry.TechLevel == 0 && entry.HouseIndex == 0);
	Check("entry: the file name", std::strcmp(entry.Filename, FileName) == 0);
	Check("entry: the time written", entry.LastWriteTime[0] == 0x11111111u && entry.LastWriteTime[1] == 0x22222222u);

	// Without a description: no name, not valid, the wrong version.
	Write(FileName, "[RandomMap]\nWidth=5\n");
	FileEntryClass bare;
	bare.Name[0] = u'#';
	Check("entry: no description, still true", seed.GetFileEntry(bare, &found));
	Check("entry: no description, empty and not valid", bare.Name[0] == 0 && !bare.IsValid && bare.IsWrongVersion
		&& std::strcmp(bare.Filename, FileName) == 0 && bare.HouseIndex == 0);

	// The generator's own files are passed over, whatever they hold (a
	// loadable one here); the name's case does not matter.
	Write("lastmap.sed", "[RandomMap]\nDescription=4C,61\n");
	FileEntryClass own;
	own.TechLevel = 9;
	std::strcpy(found.FileName, "lastmap.sed");
	Check("entry: lastmap.sed, false", !seed.GetFileEntry(own, &found) && own.TechLevel == 9 && own.Name[0] == 0);
	Write("RANDMAP.SED", "[RandomMap]\nDescription=52,61\n");
	std::strcpy(found.FileName, "RANDMAP.SED");
	Check("entry: RandMap.Sed, false", !seed.GetFileEntry(own, &found) && own.TechLevel == 9);
	std::remove("lastmap.sed");
	std::remove("RANDMAP.SED");

	// A file that cannot be read: false, the entry left.
	std::strcpy(found.FileName, "W14MNONE.SED");
	Check("entry: no file, false", !seed.GetFileEntry(own, &found) && own.TechLevel == 9);
	std::remove(FileName);
}

} // namespace

int main()
{
	TestConstruct();
	TestSaveLoad();
	TestFileEntry();
	std::remove(FileName);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
