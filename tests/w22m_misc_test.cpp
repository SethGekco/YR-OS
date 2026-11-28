// Wave 22b (middle range): small functions of the middle range.
//  - LoadOptionsClass::HasLoadableFile (0x559C20): the find-file shim
//    serves a scripted directory; slot 4 (GetFileEntry) is a probe that
//    answers per file and sets IsWrongVersion as the real one does (one
//    local entry is filled again for each file). FindClose is called once,
//    also when nothing matched (with INVALID_HANDLE_VALUE).
//  - MapSeedClass::Save (0x597730): with a name, slot 2 through the
//    vtable with the description buffer; without, the save dialog (no
//    template found: Process answers false after mode 2 was set).
//  - HouseTypeClass::ConstructNoInit (0x511650): AbstractTypeClass's
//    (the UI name from its label), the veteran lists kept.
//  - HSV_Is_Equal (0x5175D0): the executable loops forever; only FIX
//    HSVEqualHang (the three bytes compared) is run.
// Expected values by hand from the disassembly.
// VERIFIES 0x559C20
// VERIFIES 0x597730
// VERIFIES 0x511650
// VERIFIES 0x5175D0
#include "color/hsvequal.h"
#include "housetype/housetypeclass.h"
#include "mapseed/mapseedclass.h"
#include "platform/findfile.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "ui/loadoptionsclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// ---- HasLoadableFile.

struct File
{
	char const * Name;
	unsigned Attributes;
	int Answer; // 0 rejected by slot 4, 1 accepted, 2 accepted of another version
};

std::vector<File> Directory;
std::size_t Next = 0;
std::vector<std::string> Patterns;
std::vector<std::string> Asked;
int Closes = 0;
void * ClosedWith = nullptr;
int Handle = 0;

void Fill(Platform::FindData * data, File const & file)
{
	*data = Platform::FindData();
	data->Attributes = file.Attributes;
	std::strcpy(data->FileName, file.Name);
	data->LastWriteTime[0] = 0x1234;
}

void * FindFirst(char const * pattern, Platform::FindData * data)
{
	Patterns.push_back(pattern);
	Next = 0;
	if (Directory.empty()) {
		return Platform::Find_Invalid();
	}
	Fill(data, Directory[Next++]);
	return &Handle;
}

int FindNext(void * handle, Platform::FindData * data)
{
	if (handle != &Handle || Next >= Directory.size()) {
		return 0;
	}
	Fill(data, Directory[Next++]);
	return 1;
}

int FindClose(void * handle)
{
	++Closes;
	ClosedWith = handle;
	return 1;
}

class Probe : public LoadOptionsClass
{
public:
	bool GetFileEntry(FileEntryClass & entry, void const * findData) override
	{
		FindFileData const & found = *static_cast<FindFileData const *>(findData);
		Asked.push_back(found.FileName);
		Fresh = Fresh && entry.TechLevel == 0 && entry.HouseIndex == -1 && entry.CampaignIndex == -1
			&& entry.LastWriteTime[0] == 0 && entry.LastWriteTime[1] == 0 && entry.IsValid && entry.GameMode == 0;
		WriteTime = found.LastWriteTime[0];
		for (File const & file : Directory) {
			if (std::strcmp(file.Name, found.FileName) == 0) {
				// As the real slot: the version flag set for a file it reads.
				if (file.Answer != 0) {
					entry.IsWrongVersion = file.Answer == 2;
				}
				return file.Answer != 0;
			}
		}
		return false;
	}
	bool Fresh = true;
	unsigned WriteTime = 0;
};

bool Run(Probe & probe, std::vector<File> const & files)
{
	Directory = files;
	Patterns.clear();
	Asked.clear();
	Closes = 0;
	ClosedWith = nullptr;
	return probe.HasLoadableFile();
}

void TestHasLoadable()
{
	Platform::FindFirstHandler = &FindFirst;
	Platform::FindNextHandler = &FindNext;
	Platform::FindCloseHandler = &FindClose;
	Probe probe;
	probe.Extension = "SAV";

	Check("nothing: false", !Run(probe, {}));
	Check("nothing: the pattern", Patterns == std::vector<std::string>{"*.SAV"});
	Check("nothing: FindClose with INVALID_HANDLE_VALUE", Closes == 1 && ClosedWith == Platform::Find_Invalid());
	Check("nothing: slot 4 not asked", Asked.empty());

	// Hidden (2), system (4), a directory (0x10), temporary (0x100) and
	// SAVEGAME.NET in any case are passed over; read-only (1) and archive
	// (0x20) are not; a rejected file and one of another version go on.
	bool const found = Run(probe, {{"HIDDEN.SAV", 0x02, 1}, {"SYSTEM.SAV", 0x04, 1}, {"DIR.SAV", 0x10, 1},
		{"TEMP.SAV", 0x100, 1}, {"savegame.net", 0x20, 1}, {"BAD.SAV", 0x01, 0}, {"OLD.SAV", 0x20, 2},
		{"GOOD.SAV", 0x21, 1}, {"LATER.SAV", 0x20, 1}});
	Check("found: true", found);
	Check("found: slot 4 asked for the three", Asked == std::vector<std::string>{"BAD.SAV", "OLD.SAV", "GOOD.SAV"});
	Check("found: the find data handed on", probe.WriteTime == 0x1234);
	Check("found: FindClose with the search", Closes == 1 && ClosedWith == &Handle);

	// Only files of another version: false, every one asked.
	probe.Fresh = true;
	Check("other versions: false", !Run(probe, {{"OLD.SAV", 0, 2}, {"OLDER.SAV", 0, 2}}));
	Check("other versions: both asked", Asked == std::vector<std::string>{"OLD.SAV", "OLDER.SAV"});
	Check("first entry fresh", probe.Fresh);

	probe.Extension = "SED";
	Check("only rejected: false", !Run(probe, {{"A.SED", 0, 0}, {"B.SED", 0, 0}}));
	Check("only rejected: the pattern, one close", Patterns == std::vector<std::string>{"*.SED"} && Closes == 1);
	probe.Extension = "LONGER";
	Run(probe, {});
	Check("three characters at least: the whole extension", Patterns == std::vector<std::string>{"*.LONGER"});

	Platform::FindFirstHandler = nullptr;
	Platform::FindNextHandler = nullptr;
	Platform::FindCloseHandler = nullptr;
}

// ---- MapSeedClass::Save.

class SeedProbe : public MapSeedClass
{
public:
	bool SaveMission(char const * name, WideChar const * description) override
	{
		Name = name;
		Description = description;
		return Answer;
	}
	std::string Name;
	WideChar const * Description = nullptr;
	bool Answer = true;
};

std::vector<unsigned> Templates;

void TestSave()
{
	SeedProbe seed;
	Check("save: slot 2 with the name and the buffer", seed.Save("W22M.SED") && seed.Name == "W22M.SED"
		&& seed.Description == seed.DescriptionBuffer);
	seed.Answer = false;
	Check("save: slot 2's answer", !seed.Save("OTHER.SED") && seed.Name == "OTHER.SED");

	// Without a name: the save dialog (mode 2, the buffer as its
	// description), which finds no template here and answers false.
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		Templates.push_back(static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(name) & 0xFFFF));
		return nullptr;
	};
	seed.SpaceRequirement = 0;
	seed.Name.clear();
	Check("dialog: false", !seed.Save(nullptr));
	Check("dialog: mode 2, the buffer, the template", seed.Mode == 2
		&& static_cast<LoadOptionsClass &>(seed).Description == seed.DescriptionBuffer
		&& Templates == std::vector<unsigned>{0x2B4} && seed.Name.empty());
	Platform::FindResourceHandler = nullptr;
}

// ---- HouseTypeClass::ConstructNoInit.

void TestNoInit()
{
	HouseTypeClass & type = *new HouseTypeClass();
	static WideChar const before[] = u"Before";
	type.UIName = before;
	type.UINameLabel[0] = '\0';
	std::strcpy(type.ID, "W22MNOIN");
	type.VeteranInfantry.AddItem(nullptr);
	type.ConstructNoInit();
	Check("no-init: the empty label gives the empty name", type.UIName != before && type.UIName[0] == 0);
	Check("no-init: the rest kept", type.VeteranInfantry.Count == 1 && std::strcmp(type.ID, "W22MNOIN") == 0);
}

// ---- HSV_Is_Equal.

void TestHSV()
{
	// The executable hangs (`jmp $`); only FIX HSVEqualHang answers.
	if constexpr (Fixes::Enabled) {
		HSVColor const a{10, 20, 30};
		Check("hsv: equal (fix)", HSV_Is_Equal(a, HSVColor{10, 20, 30}));
		Check("hsv: hue (fix)", !HSV_Is_Equal(a, HSVColor{11, 20, 30}));
		Check("hsv: saturation (fix)", !HSV_Is_Equal(a, HSVColor{10, 21, 30}));
		Check("hsv: value (fix)", !HSV_Is_Equal(a, HSVColor{10, 20, 31}));
	}
}

} // namespace

int main()
{
	TestHasLoadable();
	TestSave();
	TestNoInit();
	TestHSV();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
