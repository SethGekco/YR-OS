#include "mapseed/mapseedclass.h"

#include "astar/astarclass.h"
#include "file/ccfileclass.h"
#include "ini/cciniclass.h"
#include "mapseed/mapregionclass.h"
#include "mapseed/rmgcells.h"
#include "runtime/fixes.h"
#include "scenario/previewclass.h"
#include "text/stricmp.h"
#include "text/stringtable.h"

#include <cstring>

// The four are StringTable::LoadString with no extra-data pointer; the
// label is passed in ECX and the null in EDX in the executable, the file
// name "D:\ra2mdpost\MapGen.cpp" (0x82BA48) and the line on the stack.

// gamemd 0x597F80 MapSeedClass::GetUIString_Load()
WideChar const * MapSeedClass::GetUIString_Load()
{
	return StringTable::LoadString("GUI:LoadMapMenu", nullptr, "D:\\ra2mdpost\\MapGen.cpp", 0x15C4);
}

// gamemd 0x597FA0 MapSeedClass::GetUIString_Save()
WideChar const * MapSeedClass::GetUIString_Save()
{
	return StringTable::LoadString("GUI:SaveMapMenu", nullptr, "D:\\ra2mdpost\\MapGen.cpp", 0x15CA);
}

// gamemd 0x597FC0 MapSeedClass::GetUIString_Delete()
WideChar const * MapSeedClass::GetUIString_Delete()
{
	return StringTable::LoadString("GUI:DeleteMapMenu", nullptr, "D:\\ra2mdpost\\MapGen.cpp", 0x15D0);
}

// gamemd 0x597FE0 MapSeedClass::GetUIString_GameSaved()
WideChar const * MapSeedClass::GetUIString_GameSaved()
{
	return StringTable::LoadString("GUI:MapSaved", nullptr, "D:\\ra2mdpost\\MapGen.cpp", 0x15D6);
}

// gamemd 0x58B740 MapSeedClass::Instance initializer (?)
// gamemd 0x58B760 MapSeedClass::Instance exit routine (?)
MapSeedClass MapSeedClass::Instance(MapSeedClass::GeneratorTag::Generator); // 0xABDFD8; the destructor through atexit

// gamemd 0x595740 MapSeedClass::MapSeedClass(GeneratorTag) (?)
MapSeedClass::MapSeedClass(GeneratorTag)
	: MapSeedClass() // 0x595680
{
	LastSettings = nullptr; // +0x178
	Preview = nullptr;      // +0x17C
	unknown_180 = 0;        // +0x180
	unknown_184 = 0;        // +0x184
	// The eleven int lists and the two lamp lists: empty (VectorClass(0,
	// null), no count, a growth of 10), by their member constructors.
	RMGMinimumTiberium = 2500; // +0x2BC
	RMGMaximumTiberium = 5500; // +0x2C0
	MaxTrees = 500;            // +0x2FC
	unknown_bool_300 = true;   // +0x300
	unknown_304 = 0;           // +0x304
	Level = 4;                 // +0x30C
	unknown_bool_310 = false;  // +0x310
	IsGeneratorObject = true;  // not in the original (see the destructor)
}

// gamemd 0x595680 MapSeedClass::MapSeedClass()
MapSeedClass::MapSeedClass()
	: LoadOptionsClass() // 0x558740
{
	Theater = 0;
	MapType = 1;
	Resources = 1;
	Ruggedness = 0;
	Time = 1;
	WaterAmount = 0;
	NumPlayers = 2;
	Tiberium = 0;
	TiberiumLayout = 0;
	Vegetation = 0;
	UrbanPresence = 0;
	Width = 0;
	Height = 0;
	Accessibility = 0;
	RegionSize = 0;
	Seed = -1;
	Extension = "SED"; // 0x82BA60
	DescriptionBuffer[0] = 0;
	Description = DescriptionBuffer;
	if (StringTable::GetIsLoaded()) { // 0x734FD0
		LoadDescription(); // the same LoadString and wcscpy, inlined
	}
}

// The executable has two destructors for its two kinds of object. The
// plain object's (the vtable's deleting destructor, 0x5AC270) has no work
// of its own: LoadOptionsClass's destructor (0x558790) follows. The
// generator's object (Instance, built by 0x595740) is destroyed at exit by
// 0x5958E0 (its exit routine 0x58B760 jumps there): MapRegionClass::DeleteAll
// in line (the grid's region words back to -1, every region deleted from
// the last, NextIndex 0), the grid freed, the settings copy deleted through
// its vtable (slot 0 with 1), the preview deleted (0x6406F0, then
// 0x7C8B3D), then the members' destructors from the last list (the lamp
// lists through 0x50EA00, the vegetation lists through 0x477D20, the
// light lists in line) and LoadOptionsClass's. C++ runs the members' and
// the base's destructors for both kinds; the explicit work runs for the
// generator's object only.
// gamemd 0x5AC270 MapSeedClass::~MapSeedClass() (deleting)
// gamemd 0x5958E0 MapSeedClass::~MapSeedClass() of the generator object (?)
MapSeedClass::~MapSeedClass()
{
	if (!IsGeneratorObject) {
		return;
	}
	if (RMG::Cells != nullptr) { // 0xABED10
		int const count = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
		for (int i = 0; i < count; ++i) {
			RMG::Cells[i].MapRegionIndex = -1; // +0x38
			RMG::Cells[i].unknown_3C = -1;     // +0x3C
		}
	}
	// The count is read before the regions go (0xABDFA0); each region's
	// destructor (0x58C070) takes it out of the list.
	for (int i = MapRegionClass::Array.Count - 1; i >= 0; --i) {
		MapRegionClass * const region = MapRegionClass::Array.Items[i]; // 0xABDF94
		if (region != nullptr) {
			delete region; // 0x58C070, 0x7C8B3D
		}
	}
	MapRegionClass::NextIndex = 0; // 0xABED14
	if (RMG::Cells != nullptr) {
		RMG::DeleteGrid(RMG::Cells); // 0x7C8B3D
		RMG::Cells = nullptr;
	}
	if (LastSettings != nullptr) { // +0x178
		delete LastSettings; // slot 0 with 1
		LastSettings = nullptr;
	}
	if (Preview != nullptr) { // +0x17C
		delete Preview; // 0x6406F0, 0x7C8B3D
		Preview = nullptr;
	}
}

namespace {

char const Section[] = "RandomMap"; // 0x82BB24

} // namespace

// gamemd 0x597A10 MapSeedClass::Load(char const *) (?)
bool MapSeedClass::Load(char const * name)
{
	if (name != nullptr) {
		return LoadMission(name); // slot 1 (+0x04), through the vtable
	}
	return LoadDialog(); // 0x5587F0
}

// gamemd 0x597730 MapSeedClass::Save(char const *) (?)
bool MapSeedClass::Save(char const * name)
{
	if (name != nullptr) {
		return SaveMission(name, DescriptionBuffer); // slot 2 (+0x08), through the vtable; +0x78
	}
	return SaveDialog(DescriptionBuffer); // 0x558810
}

// gamemd 0x597A30 MapSeedClass::LoadMission(char const *)
bool MapSeedClass::LoadMission(char const * name)
{
	if (name == nullptr) {
		return false;
	}
	// "Loading random map: %s\n" goes to the debug log (0x4068E0), a no-op.
	CCFileClass file(name); // 0x4739F0
	CCINIClass ini;
	if (!ini.Load(file, false)) { // 0x525A10
		return false;
	}
	WideChar const * const fallback = StringTable::LoadString("TXT_RANDOM_MAP_DESCRIPTION", nullptr,
		"D:\\ra2mdpost\\MapGen.cpp", 0x1539); // 0x734E60
	ini.ReadUnicodeString(Section, "Description", fallback, DescriptionBuffer, 0x80); // 0x528F00
	Width = ini.ReadInteger(Section, "Width", Width); // 0x5276D0
	Height = ini.ReadInteger(Section, "Height", Height);
	NumPlayers = ini.ReadInteger(Section, "NumPlayers", NumPlayers);
	Seed = ini.ReadInteger(Section, "Seed", Seed);
	MapType = ini.ReadInteger(Section, "MapType", MapType);
	Theater = ini.ReadInteger(Section, "Theater", Theater);
	Time = ini.ReadInteger(Section, "Time", Time);
	RegionSize = ini.ReadInteger(Section, "RegionSize", RegionSize);
	Ruggedness = ini.ReadInteger(Section, "Ruggedness", Ruggedness);
	Accessibility = ini.ReadInteger(Section, "Accessibility", Accessibility);
	WaterAmount = ini.ReadInteger(Section, "WaterAmount", WaterAmount);
	Tiberium = ini.ReadInteger(Section, "Tiberium", Tiberium);
	TiberiumLayout = ini.ReadInteger(Section, "TiberiumLayout", TiberiumLayout);
	Vegetation = ini.ReadInteger(Section, "Vegetation", Vegetation);
	UrbanPresence = ini.ReadInteger(Section, "UrbanPresence", UrbanPresence);
	Resources = ini.ReadInteger(Section, "Resources", Resources);
	return true;
}

// gamemd 0x597760 MapSeedClass::SaveMission(char const *, wchar_t const *)
bool MapSeedClass::SaveMission(char const * name, WideChar const * description)
{
	if (name == nullptr) {
		return false;
	}
	// "Saving random map: %s - %ls\n" goes to the debug log (0x4068E0), a
	// no-op.
	CCFileClass file(name); // 0x4739F0
	CCINIClass ini;
	if (description != nullptr) {
		int i = 0;
		if constexpr (Fixes::Enabled) {
			// FIX MapSeedDescriptionBound: the executable copies with
			// wcscpy (0x7CA489), past the 0x80 units of the buffer (into
			// the generator's fields after it) for a longer text; this
			// stops the copy at 0x7F.
			for (; i < 0x7F && description[i] != 0; ++i) {
				DescriptionBuffer[i] = description[i];
			}
		} else {
			for (; description[i] != 0; ++i) { // wcscpy (0x7CA489), unbounded
				DescriptionBuffer[i] = description[i];
			}
		}
		DescriptionBuffer[i] = 0;
	}
	// The text written is `description` itself (nothing for null).
	ini.WriteUnicodeString(Section, "Description", description); // 0x528E00
	ini.WriteInteger(Section, "Width", Width, false); // 0x5275C0
	ini.WriteInteger(Section, "Height", Height, false);
	ini.WriteInteger(Section, "NumPlayers", NumPlayers, false);
	ini.WriteInteger(Section, "Seed", Seed, false);
	ini.WriteInteger(Section, "MapType", MapType, false);
	ini.WriteInteger(Section, "Theater", Theater, false);
	ini.WriteInteger(Section, "Time", Time, false);
	ini.WriteInteger(Section, "RegionSize", RegionSize, false);
	ini.WriteInteger(Section, "Ruggedness", Ruggedness, false);
	ini.WriteInteger(Section, "Accessibility", Accessibility, false);
	ini.WriteInteger(Section, "WaterAmount", WaterAmount, false);
	ini.WriteInteger(Section, "Tiberium", Tiberium, false);
	ini.WriteInteger(Section, "TiberiumLayout", TiberiumLayout, false);
	ini.WriteInteger(Section, "Vegetation", Vegetation, false);
	ini.WriteInteger(Section, "UrbanPresence", UrbanPresence, false);
	ini.WriteInteger(Section, "Resources", Resources, false);
	ini.Save(file); // 0x526420
	return true;
}

// gamemd 0x597D50 MapSeedClass::DeleteMission(char const *)
bool MapSeedClass::DeleteMission(char const * name)
{
	return LoadOptionsClass::DeleteMission(name); // 0x559EB0
}

// gamemd 0x597D60 MapSeedClass::GetFileEntry(FileEntryClass &, WIN32_FIND_DATAA const &)
bool MapSeedClass::GetFileEntry(FileEntryClass & entry, void const * findData)
{
	// (The original also checks `entry`, a reference here, for null.)
	if (findData == nullptr) {
		return false;
	}
	FindFileData const & found = *static_cast<FindFileData const *>(findData);
	// The generator's own two files are not listed.
	if (Game_stricmp(found.FileName, "RandMap.Sed") == 0 || Game_stricmp(found.FileName, "lastmap.sed") == 0) { // +0x2C; 0x82BC30, 0x82BC24
		return false;
	}
	CCFileClass file(found.FileName); // 0x4739F0
	CCINIClass ini;
	if (!ini.Load(file, false)) { // 0x525A10
		return false;
	}
	WideChar description[0x80];
	if (ini.ReadUnicodeString("RandomMap", "Description", u"", description, 0x80) > 0) { // 0x82BB24, 0x81B1A4, 0x887734; 0x528F00
		// wcsncpy (0x7CA422): up to 128 characters, the rest zeros.
		int i = 0;
		for (; i < 0x80 && description[i] != 0; ++i) {
			entry.Name[i] = description[i]; // +0x000
		}
		for (; i < 0x80; ++i) {
			entry.Name[i] = 0;
		}
		entry.IsWrongVersion = false; // +0x1B5
		entry.IsValid = true;         // +0x1B4
	} else {
		entry.Name[0] = 0;
		entry.IsWrongVersion = true;
		entry.IsValid = false;
	}
	entry.TechLevel = 0;  // +0x120
	entry.HouseIndex = 0; // +0x124
	// strncpy (0x7C91D0) of the long name, the short one when it is empty.
	std::strncpy(entry.Filename, found.FileName, 0x20); // +0x100
	if (entry.Filename[0] == '\0') {
		std::strncpy(entry.Filename, found.AlternateFileName, 0x20); // +0x130
	}
	entry.LastWriteTime[1] = found.LastWriteTime[1]; // +0x1B0; +0x18
	entry.LastWriteTime[0] = found.LastWriteTime[0]; // +0x1AC; +0x14
	return true;
}

namespace {

// One setting brought into [low, high], tested against the top first as
// the original does.
void Clamp(int & value, int low, int high)
{
	if (value > high) {
		value = high;
	} else if (value < low) {
		value = low;
	}
}

} // namespace

// gamemd 0x58BCD0 MapSeedClass::Is_Gem_Type(int) (?)
bool MapSeedClass::Is_Gem_Type(int type)
{
	return type == 1 || type == 3 || type == 4;
}

// gamemd 0x58BCF0 MapSeedClass::Is_Land_Type(int) (?)
bool MapSeedClass::Is_Land_Type(int type)
{
	bool const water = type == 3 || type == 4;
	return !water; // sete over the test, as compiled
}

// gamemd 0x58BD20 MapSeedClass::Is_Water_Type(int) (?)
bool MapSeedClass::Is_Water_Type(int type)
{
	return type == 3 || type == 4;
}

// gamemd 0x58BD40 MapSeedClass::Is_Water_Type2(int) (?)
bool MapSeedClass::Is_Water_Type2(int type)
{
	return type == 4 || type == 3;
}

// gamemd 0x58BD60 MapSeedClass::Is_Water_Type3(int) (?)
bool MapSeedClass::Is_Water_Type3(int type)
{
	return type == 3 || type == 4;
}

// gamemd 0x58BD80 MapSeedClass::Map_Type_Allows(int, int) (?)
bool MapSeedClass::Map_Type_Allows(int type, int value)
{
	switch (type) { // unsigned against 4, the table at 0x58BDA4
	case 0:
		return value == 3;
	case 1:
	case 3:
	case 4:
		return value != 3;
	case 2:
		return true;
	default:
		return false;
	}
}

// gamemd 0x5975E0 MapSeedClass::Clamp_Settings() (?)
void MapSeedClass::Clamp_Settings()
{
	Clamp(Resources, 0, 3);        // +0x40
	Clamp(MapType, 0, 4);          // +0x3C
	Clamp(Time, 0, 3);             // +0x48
	Clamp(Ruggedness, 0, 100);     // +0x44
	Clamp(WaterAmount, 0, 100);    // +0x4C
	Clamp(NumPlayers, 2, 8);       // +0x50
	Clamp(Tiberium, 1, 100);       // +0x54
	Clamp(TiberiumLayout, 0, 100); // +0x58
	Clamp(Vegetation, 0, 100);     // +0x5C
	Clamp(UrbanPresence, 0, 100);  // +0x60
	Clamp(Width, 0, 3);            // +0x64
	Clamp(Height, 0, 3);           // +0x68
	Clamp(Accessibility, 0, 100);  // +0x6C
	Clamp(RegionSize, 0, 100);     // +0x70
	Clamp(Seed, 0, 0xFFFF);        // +0x74
}

// gamemd 0x595710 MapSeedClass::LoadDescription() (?)
void MapSeedClass::LoadDescription()
{
	WideChar const * const text = StringTable::LoadString("TXT_RANDOM_MAP_DESCRIPTION", nullptr,
		"D:\\ra2mdpost\\MapGen.cpp", 0xF5E);
	// wcscpy, which writes past the 128 characters of the buffer for a
	// longer text (into the fields after it).
	int i = 0;
	if constexpr (Fixes::Enabled) {
		// FIX RandomMapDescriptionBound: the executable wcscpy's the
		// string table's TXT_RANDOM_MAP_DESCRIPTION into the 128
		// characters of DescriptionBuffer unbounded (a longer text runs on
		// into the fields after it); this stops the copy at 127.
		for (; i < 0x7F && text[i] != 0; ++i) {
			DescriptionBuffer[i] = text[i];
		}
	} else {
		for (; text[i] != 0; ++i) {
			DescriptionBuffer[i] = text[i];
		}
	}
	DescriptionBuffer[i] = 0;
}
