// The scenario's object clear, the campaign list and the mouse layer's
// clear (wave 17b, middle range): Game::Clear_All_Objects empties the
// destroyed list (Count 0, storage freed), frees the SHP references' data
// (0x69E210, real since wave 18a: seen by its effect when the first object
// is deleted, the probe of W18aClear, which logs), deletes the target
// index's objects in id order (the table sorted first), releases the bullets, deletes the
// first object of each list until it is empty (probes whose destructors
// log; a dead object a destructor queues is removed by the
// RemoveAllInactive after that list), every type, the tactical view, the
// map's cells, and resets the beacons, with the "scenario is being set
// up" counter raised meanwhile. Game::Init_Campaigns reads every
// BATTLEMD*.INI the find shim reports (hidden, system, temporary and
// directory entries skipped) and BATTLEMD.INI itself unless one of them
// was called so (CCINIClass::ReadCCFile 0x4741F0, real since wave 17b:
// each file, written to the directory w17m_clear.d, lists one campaign
// under [Battles], which CampaignClass::CreateFromINIList makes; the
// campaigns made show which files were read and in what order).
// MapClass::MouseInitClear runs the sidebar's
// clear (0x6A5030, real since wave 18g: seen by its effects and the map's
// idle work it reaches, a handler) and then forgets the mini cursor. Expected
// values by hand from the pseudocode.
// VERIFIES 0x534450
// VERIFIES 0x52CB90
// VERIFIES 0x5BDF50
#include "fakes.h"
#include "w12a_typerules.h"
#include "w18a_clearprobe.h"
#include "w19l_callbackprobe.h"
#include "w25f_mapbuffers.h"

#include "abstract/abstractclass.h"
#include "abstracttype/abstracttypeclass.h"
#include "beacon/beaconmanagerclass.h"
#include "bullet/bulletclass.h"
#include "campaign/campaignclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "file/fileclass.h"
#include "game/gameclear.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "ini/cciniclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"
#include "platform/findfile.h"
#include "power/powerclass.h"
#include "runtime/pending.h"
#include "sidebar/sidebarclass.h"
#include "tactical/tacticalclass.h"
#include "target/targetindex.h"
#include "team/teamclass.h"
#include "trigger/destroyedobjects.h"
#include "trigger/tagclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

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

using V = std::vector<std::string>;
V Log;

// The dead object a destructor queues: its Release logs and answers 0
// (not deleted).
class Corpse : public AbstractClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	bool IsDead() const override { return true; }
	unsigned long OPENYR_SYSTEM_CALL Release() override
	{
		Log.push_back("inactive");
		return 0;
	}
};
Corpse * TheCorpse = nullptr;

// An object of the target index: its destructor takes it out.
class ProbeTarget : public FakeObject
{
public:
	explicit ProbeTarget(int id) : Id(id) { TargetIndex.Add_Index(id, this); }
	~ProbeTarget() override
	{
		Log.push_back("target " + std::to_string(Id));
		TargetIndex.Remove_Index(Id);
	}
	int Id;
};

// Any other object (ObjectClass's constructor registers it in the fourth
// notification list).
class ProbeObject : public FakeObject
{
public:
	~ProbeObject() override { Log.push_back("notify"); }
};

// A bullet (TypedFakeBullet: the bullet's destructor reads its type).
class ProbeBullet : public TypedFakeBullet
{
public:
	~ProbeBullet() override { Log.push_back("bullet"); }
};

class ProbeTag : public TagClass
{
public:
	ProbeTag() { TagClass::Array.AddItem(this); }
	~ProbeTag() override
	{
		Log.push_back("tag");
		DestroyedObjects.AddItem(TheCorpse);
	}
};

class ProbeTeam : public TeamClass
{
public:
	ProbeTeam() { TeamClass::Array.AddItem(this); }
	~ProbeTeam() override { Log.push_back("team"); }
};

class ProbeType : public AbstractTypeClass
{
public:
	ProbeType() : AbstractTypeClass("PROBE") {}
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	~ProbeType() override { Log.push_back("type"); }
};

int InitDuringClear = -1;
class ProbeTactical : public TacticalClass
{
public:
	~ProbeTactical() override
	{
		Log.push_back("tactical");
		InitDuringClear = Unsorted::ScenarioInit;
	}
};

class ProbeCell : public CellClass
{
public:
	~ProbeCell() override { Log.push_back("cell"); }
};

void TestClear()
{
	Log.clear();
	TheCorpse = new Corpse(); // never deleted
	int const savedInit = Unsorted::ScenarioInit;
	int const savedLocomotors = LocomotionClass::LocomotorCount;

	DestroyedObjects.AddItem(TheCorpse); // emptied, not released
	new ProbeTarget(7);
	new ProbeTarget(3);
	Check("clear: the index unsorted", !TargetIndex.IsSorted && TargetIndex.IndexTable[0].ID == 7);
	ProbeBullet * const bullet = new ProbeBullet;
	bullet->RefCount = 1;
	new ProbeObject;
	new ProbeTag;
	new ProbeTeam;
	new ProbeType;
	TacticalClass::Instance = new ProbeTactical;
	MapClass::Instance.Cells.SetCapacity(16, nullptr);
	for (int i = 0; i < 16; ++i) {
		MapClass::Instance.Cells.Items[i] = nullptr;
	}
	MapClass::Instance.Cells.Items[5] = new ProbeCell;
	BeaconManagerClass::Instance.Beacons[2][1] = static_cast<BeaconClass *>(::operator new(0x40));
	BeaconManagerClass::Instance.AllocatedCount = 1;

	// A loaded SHP reference and the scratch block: unloaded and freed
	// before the first deletion.
	SHPReference reference;
	reference.Type = -1;
	reference.Loaded = true;
	reference.Data = new SHPStruct{};
	SHPReference::First = &reference;
	SHPStruct::ScratchData = new SHPStruct{};
	SHPStruct::ScratchSize = 0x300000;
	SHPStruct::ScratchIndex = 1;
	W18aClear::Watch shp([savedInit, &reference]() {
		Check("clear: the destroyed list emptied first", DestroyedObjects.Count == 0 && DestroyedObjects.Items == nullptr
			&& DestroyedObjects.Capacity == 0);
		Check("clear: the counter raised", Unsorted::ScenarioInit == savedInit + 1);
		Check("clear: the SHP references cleared first (0x69E210), the list kept", !reference.Loaded
			&& reference.Data == nullptr && SHPReference::First == &reference && SHPStruct::ScratchData == nullptr
			&& SHPStruct::ScratchSize == 0 && SHPStruct::ScratchIndex == 0);
		Log.push_back("shp");
	});
	shp.Arm();
	Game::Clear_All_Objects();

	Check("clear: the order", Log == V{"shp", "target 3", "target 7", "bullet", "notify", "tag", "inactive", "team", "type",
		"tactical", "cell"});
	Check("clear: the lists empty", TargetIndex.IndexCount == 0 && BulletClass::Array.Count == 0
		&& PointerExpiredNotification::NotifyInvalid_A8E360.Array.Count == 0 && TagClass::Array.Count == 0
		&& TeamClass::Array.Count == 0 && AbstractTypeClass::Array.Count == 0 && DestroyedObjects.Count == 0);
	Check("clear: the index sorted", TargetIndex.IsSorted);
	Check("clear: the bullet released once", LocomotionClass::LocomotorCount == savedLocomotors - 1);
	Check("clear: no tactical view", TacticalClass::Instance == nullptr && InitDuringClear == savedInit + 1);
	Check("clear: the cells", MapClass::Instance.Cells.Capacity == 0x40000 && MapClass::Instance.Cells.Items[5] == nullptr);
	Check("clear: the beacons", BeaconManagerClass::Instance.Beacons[2][1] == nullptr
		&& BeaconManagerClass::Instance.AllocatedCount == 0);
	Check("clear: the counter back", Unsorted::ScenarioInit == savedInit);
	LocomotionClass::LocomotorCount = savedLocomotors;
}

// The find shim's matches: a name and its attributes each.
struct Match
{
	char const * Name;
	unsigned Attributes;
};
std::vector<Match> Matches;
std::size_t NextMatch = 0;
int Closes = 0;

// The campaign files of the test's directory: each lists one campaign.
struct BattleFile
{
	char const * Name;
	char const * Id;
};
// On Windows file names ignore case: battlemd.ini is BATTLEMD.INI, as in
// the game, so it is not written apart and reads as MAIN.
#ifdef _WIN32
BattleFile const BattleFiles[] = {{"BATTLEMD.INI", "MAIN"}, {"BATTLEMD1.INI", "ONE"}, {"BATTLEMD2.INI", "TWO"},
	{"BATTLEMDX.INI", "X"}};
char const * const LowerId = "MAIN";
#else
BattleFile const BattleFiles[] = {{"BATTLEMD.INI", "MAIN"}, {"BATTLEMD1.INI", "ONE"}, {"battlemd.ini", "LOWER"},
	{"BATTLEMD2.INI", "TWO"}, {"BATTLEMDX.INI", "X"}};
char const * const LowerId = "LOWER";
#endif

void * FindFirst(char const * pattern, Platform::FindData * data)
{
	Check("campaigns: the pattern", std::strcmp(pattern, "BATTLEMD*.INI") == 0);
	NextMatch = 0;
	if (Matches.empty()) {
		return Platform::Find_Invalid();
	}
	data->Attributes = Matches[0].Attributes;
	std::strcpy(data->FileName, Matches[0].Name);
	NextMatch = 1;
	return &Matches;
}

int FindNext(void * handle, Platform::FindData * data)
{
	Check("campaigns: the handle", handle == &Matches);
	if (NextMatch >= Matches.size()) {
		return 0;
	}
	data->Attributes = Matches[NextMatch].Attributes;
	std::strcpy(data->FileName, Matches[NextMatch].Name);
	++NextMatch;
	return 1;
}

int FindClose(void * handle)
{
	Check("campaigns: the handle closed", handle == &Matches);
	++Closes;
	return 1;
}

V CampaignIds()
{
	V ids;
	for (int i = 0; i < CampaignClass::Array.Count; ++i) {
		ids.push_back(CampaignClass::Array.Items[i]->ID);
	}
	return ids;
}

void Campaigns(std::vector<Match> matches)
{
	Matches = std::move(matches);
	Log.clear();
	Closes = 0;
	while (CampaignClass::Array.Count != 0) {
		delete CampaignClass::Array.Items[0];
	}
	Game::Init_Campaigns();
}

void TestCampaigns()
{
	Platform::FindFirstHandler = FindFirst;
	Platform::FindNextHandler = FindNext;
	Platform::FindCloseHandler = FindClose;
	// The files, in a directory of the test's own.
	::mkdir("w17m_clear.d", 0755);
	Check("campaigns: the directory", ::chdir("w17m_clear.d") == 0);
	for (BattleFile const & battle : BattleFiles) {
		std::FILE * const file = std::fopen(battle.Name, "wb");
		if (file != nullptr) {
			std::fprintf(file, "[Battles]\r\n1=%s\r\n", battle.Id);
			std::fclose(file);
		}
	}

	// Nothing matches: BATTLEMD.INI itself.
	Campaigns({});
	Check("campaigns: none found", CampaignIds() == V{"MAIN"} && Closes == 0);

	// Hidden (2), system (4), directory (0x10) and temporary (0x100)
	// entries are skipped; read-only (1), archive (0x20) and normal (0x80)
	// ones read. One called battlemd.ini (any case): no more.
	Campaigns({{"BATTLEMD1.INI", 0x80}, {"BATTLEMDH.INI", 0x2}, {"BATTLEMDS.INI", 0x4}, {"BATTLEMDD.INI", 0x10},
		{"BATTLEMDT.INI", 0x100}, {"battlemd.ini", 0x21}, {"BATTLEMD2.INI", 0x1}});
	Check("campaigns: the matches", CampaignIds() == V{"ONE", LowerId, "TWO"} && Closes == 1);

	// Others only: BATTLEMD.INI after them.
	Campaigns({{"BATTLEMDX.INI", 0x20}});
	Check("campaigns: BATTLEMD.INI last", CampaignIds() == V{"X", "MAIN"} && Closes == 1);

	// BATTLEMD.INI as a hidden match does not count.
	Campaigns({{"BATTLEMD.INI", 0x2}});
	Check("campaigns: a hidden BATTLEMD.INI", CampaignIds() == V{"MAIN"} && Closes == 1);

	for (BattleFile const & battle : BattleFiles) {
		std::remove(battle.Name);
	}
	Check("campaigns: back out", ::chdir("..") == 0);
	::rmdir("w17m_clear.d");

	Platform::FindFirstHandler = nullptr;
	Platform::FindNextHandler = nullptr;
	Platform::FindCloseHandler = nullptr;
	Matches.clear();
}

void TestMouseClear()
{
	DisplayClass & display = DisplayClass::Instance;
	display.MouseCursorIsMini = true;
	display.MouseCursorLastIndex = 7;
	// The sidebar's clear (0x6A5030) is real since wave 18g: it clears the
	// layers below it down to the map's, whose idle work (Game::CallBack,
	// 0x48D080, three calls; real since wave 19a) is counted here at its
	// in-game movie question (tests/w19l_callbackprobe.h) with the
	// cursor as it is then; the tab showing back to 0 and the power
	// layer's output -1 (3 and 7 before) show the sidebar's and power's.
	int idle = 0;
	bool cursorThen = true;
	CallBackProbe::Probe callBack{[&] {
		++idle;
		cursorThen = cursorThen && DisplayClass::Instance.MouseCursorIsMini
			&& DisplayClass::Instance.MouseCursorLastIndex == 7;
	}};
	ScrollClass::Instance.ActiveTabIndex = 3; // +0x539C
	PowerClass::Instance.PowerOutput = 7;     // +0x153C
	MapClass::Instance.MouseInitClear();
	Check("mouse clear: the sidebar's clear first", idle == 3 && cursorThen && ScrollClass::Instance.ActiveTabIndex == 0
		&& PowerClass::Instance.PowerOutput == -1);
	Check("mouse clear: the mini cursor forgotten", !display.MouseCursorIsMini && display.MouseCursorLastIndex == 0);
}

} // namespace

int main()
{
	RulesToTheEnd(); // the type destructors announce to the rules
	TestMouseClear();
	TestCampaigns();
	TestClear(); // last: it deletes the campaigns too (every type)
	Check("campaigns: deleted with the types", CampaignClass::Array.Count == 0);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
