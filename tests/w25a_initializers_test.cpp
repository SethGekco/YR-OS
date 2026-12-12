// The static initializers of wave 25a, read first thing in main (the
// state each leaves before the game starts), and the constructors they
// run: the logic layer, the waypoint paths, the beacon manager, the theme
// player (its constructor 0x720960 too, on a stack object), the house
// list and the build choices, the shadow records (and Add, 0x6D6AF0, not a
// ledger function), the owner-draw record list, the OLE start-up, the CD
// drive list, the sync log and the spare credits counter. Expected values
// by hand from the disassembly: every vector empty, growing by 10, its
// own (IsInitialized), no storage; the theme player's -1s, volume 255; the
// sync log's 256 frames with 128 KB to allocate (0x20000 at +0x338) and
// nothing else; OLE initialized once.
// VERIFIES 0x40CB80
// VERIFIES 0x763590
// VERIFIES 0x430190
// VERIFIES 0x4E7E30
// VERIFIES 0x720960
// VERIFIES 0x4E6CE0
// VERIFIES 0x4F50F0
// VERIFIES 0x6D1B10
// VERIFIES 0x775D70
// VERIFIES 0x77B8A0
// VERIFIES 0x4796E0
// VERIFIES 0x646E10
// VERIFIES 0x4E7E90
#include "beacon/beaconmanagerclass.h"
#include "cddrive/cd.h"
#include "game/olestartup.h"
#include "game/synclog.h"
#include "house/houseclass.h"
#include "layer/logicclass.h"
#include "map/waypointpathclass.h"
#include "platform/com.h"
#include "sidebar/sidebarclass.h"
#include "tactical/shadowcontrolclass.h"
#include "theme/themeclass.h"
#include "ui/ownerdraw.h"

#include <cstdio>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

template<class T>
bool Empty(DynamicVectorClass<T> const & list)
{
	return list.Items == nullptr && list.Count == 0 && list.Capacity == 0 && list.IsInitialized
		&& !list.IsAllocated && list.CapacityIncrement == 10;
}

bool FreshTheme(ThemeClass const & theme)
{
	return theme.CurrentTheme == -1 && theme.LastTheme == -1 && theme.QueuedTheme == -1 && theme.Volume == 0xFF
		&& !theme.IsScoreRepeat && !theme.IsFading && !theme.IsScoreShuffle && theme.Themes.Items == nullptr
		&& theme.Themes.Capacity == 0 && theme.Themes.Count == 0 && theme.Themes.IsInitialized
		&& !theme.Themes.IsAllocated && theme.Themes.CapacityIncrement == 10 && theme.Stream == nullptr;
}

void TestAtStart()
{
	Check("logic layer: empty", Empty(LogicClass::Instance));
	Check("waypoint paths: empty", Empty(WaypointPathClass::Array));

	BeaconManagerClass const & beacons = BeaconManagerClass::Instance;
	bool none = true;
	for (auto const & house : beacons.Beacons) {
		for (BeaconClass * const beacon : house) {
			none = none && beacon == nullptr;
		}
	}
	Check("beacons: no beacon", none);
	Check("beacons: none allocated, no period", beacons.AllocatedCount == 0 && beacons.RadarBeaconAnimPeriod == 0);

	Check("theme player: built", FreshTheme(ThemeClass::Instance));

	Check("houses: empty", Empty(HouseClass::Array));
	Check("houses: the references name the list", &HouseClass::ArrayItems == &HouseClass::Array.Items
		&& &HouseClass::ArrayCount == &HouseClass::Array.Count
		&& &HouseClass::ArrayCapacity == &HouseClass::Array.Capacity
		&& &HouseClass::ArrayAllocated == &HouseClass::Array.IsAllocated);
	Check("build choices: empty", Empty(HouseClass::BuildChoices));
	Check("shadow records: empty", Empty(ShadowControlClass::Array));

	OwnerDraw::RecordList const & records = OwnerDraw::RecordList::Instance;
	Check("owner-draw records: none", records.Count == 0 && records.Capacity == 0 && records.Items == nullptr);

	// The static library links the start-up object only into a binary
	// that names it: this one does.
	OleStartup * volatile startup = &OleStartup::Instance;
	(void)startup;
	Check("OLE: initialized once at start-up", Platform_OleInitializeCount() == 1);

	bool drives = true;
	for (int const drive : CDDriveList::Instance.Drives) {
		drives = drives && drive == 0;
	}
	Check("CD drives: none", drives);

	bool frames = true;
	for (SyncLogFrame const & frame : Game::SyncLog) {
		bool layers = true;
		for (int i = 0; i < 5; ++i) {
			layers = layers && frame.LayerCounts[i] == 0 && frame.Layers[i] == nullptr;
		}
		frames = frames && layers && frame.TechnoCount == 0 && frame.Technos == nullptr && frame.LogicCount == 0
			&& frame.Logic == nullptr && frame.Buffer == nullptr && frame.BufferSize == 0x20000;
	}
	Check("sync log: 256 frames, 128 KB each to allocate", frames);

	TabDataClass const & spare = Unsorted::SpareTabData;
	Check("spare credits counter: cleared", spare.TargetValue == 0 && spare.LastValue == 0 && !spare.NeedsRedraw
		&& !spare.ValueIncreased && !spare.ValueChanged && spare.ValueDelta == 0);
}

void TestThemeObject()
{
	// The constructor on a stack object over dirty storage, and its exit
	// routine's work (0x4E7E50, not a ledger function) when it dies: the
	// list's storage freed when the list owns it.
	alignas(ThemeClass) unsigned char storage[sizeof(ThemeClass)];
	for (unsigned char & byte : storage) {
		byte = 0xAB;
	}
	ThemeClass * const theme = new (storage) ThemeClass();
	Check("theme constructor", FreshTheme(*theme));
	theme->Themes.Items = static_cast<ThemeControl **>(::operator new(4 * sizeof(ThemeControl *)));
	theme->Themes.Capacity = 4;
	theme->Themes.IsAllocated = true;
	theme->~ThemeClass();
	Check("theme destructor: storage freed", theme->Themes.Items == nullptr && !theme->Themes.IsAllocated
		&& theme->Themes.Capacity == 0);
}

void TestShadowAdd()
{
	// Add (0x6D6AF0, not a ledger function): a record of the ten words
	// appended.
	ShadowControlClass::Add(1, 2, 3, 4, 5, RectangleStruct{6, 7, 8, 9}, 10);
	Check("shadow add: one record", ShadowControlClass::Array.Count == 1);
	if (ShadowControlClass::Array.Count == 1) {
		ShadowControlClass const * const record = ShadowControlClass::Array.Items[0];
		Check("shadow add: the words", record != nullptr && record->Word00 == 1 && record->Word04 == 2
			&& record->Word08 == 3 && record->Word0C == 4 && record->Word10 == 5 && record->Rect14.X == 6
			&& record->Rect14.Y == 7 && record->Rect14.Width == 8 && record->Rect14.Height == 9
			&& record->Word24 == 10);
		::operator delete(ShadowControlClass::Array.Items[0]);
	}
	ShadowControlClass::Array.Clear();
}

} // namespace

int main()
{
	TestAtStart();
	TestThemeObject();
	TestShadowAdd();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
