#include "mapseed/rmgdialog.h"

#include "convert/bytepalette.h"
#include "file/ccfileclass.h"
#include "file/rawfileclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "graphics/readpcx.h"
#include "graphics/surface.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "mapseed/mapseedclass.h"
#include "mapseed/rmgcache.h"
#include "mapseed/rmgcells.h"
#include "platform/dialogcontrol.h"
#include "platform/dircopy.h"
#include "platform/findfile.h"
#include "platform/postmessage.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "runtime/refcountptr.h"
#include "scenario/previewclass.h"
#include "scenario/scenarioclass.h"
#include "session/netsharelobby.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/dialogshims.h"
#include "ui/inputmanagerclass.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/progressscreenclass.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"
#include "ui/wwmouseclass.h"
#include "wol/wdt.h"

#include <cstdint>
#include <cstring>

bool RMG::SettingsChanged = false;  // 0xABE2D8
bool RMG::ChangeOnGenerate = true;  // 0x82B030 (initialized data: 1)
int RMG::unknown_82B02C = -1;       // 0x82B02C (initialized data: -1)

namespace {

char const PictureFile[] = "RandMap.img"; // 0x829ABC
char const CacheDirectory[] = "rmcache"; // 0x82BB1C

// The ranges Randomize_For_Type draws from, by map type (0 .. 4). The
// urban presence's and accessibility's minimums are the executable's
// 0xABED40 and 0xABED18, uninitialized data nothing writes: 0.
int const WaterMinimums[5] = {75, 0, 50, 0, 0};             // 0x82B0A8
int const WaterMaximums[5] = {100, 25, 100, 100, 100};      // 0x82B0BC
int const RuggednessMinimums[5] = {20, 20, 20, 20, 20};     // 0x82B10C
int const RuggednessMaximums[5] = {100, 100, 100, 100, 100}; // 0x82B120
int const UrbanMinimums[5] = {};                            // 0xABED40
int const UrbanMaximums[5] = {50, 100, 100, 100, 0};        // 0x82B0F8
int const AccessibilityMinimums[5] = {};                    // 0xABED18
int const AccessibilityMaximums[5] = {100, 100, 100, 100, 20}; // 0x82B0D0
int const RegionMinimums[5] = {50, 0, 35, 0, 0};            // 0x82B080
int const RegionMaximums[5] = {100, 100, 100, 100, 50};     // 0x82B094

// The thirteen controls the generate command disables meanwhile, in the
// executable's order.
int const GenerateControls[13] = {0x405, 0x3EA, 0x407, 0x406, 0x408, 0x3EB, 0x621, 0x620, 0x6C2, 0x6C3, 0x6C4,
	0x6C5, 0x5C0};

// The control `id` of `dialog` enabled or disabled, when there is one.
void Enable_Item(void * dialog, int id, int enable)
{
	if (void * const item = Platform::Get_Dialog_Item(dialog, id)) { // GetDlgItem 0x7E14A8
		Platform::Enable_Window(item, enable); // EnableWindow 0x7E14A0
	}
}

// Done (0x6C5) and save (0x6C3) disabled: the settings shown are not the
// map's any more.
void Disable_Done_And_Save(void * dialog)
{
	Enable_Item(dialog, 0x6C5, 0);
	Enable_Item(dialog, 0x6C3, 0);
}

// Load (0x6C2) and delete (0x6C4) enabled when a settings file is there.
void Enable_Load_And_Delete(void * dialog)
{
	int const loadable = MapSeedClass::Instance.HasLoadableFile() ? 1 : 0; // 0x559C20
	Enable_Item(dialog, 0x6C2, loadable);
	Enable_Item(dialog, 0x6C4, loadable);
}

// Instance's preview deleted (0xABE154).
void Delete_Preview()
{
	delete MapSeedClass::Instance.Preview; // 0x6406F0, 0x7C8B3D
	MapSeedClass::Instance.Preview = nullptr;
}

// A preview with a picture written to RandMap.img with the temperate
// palette, through a RawFileClass as the executable has it (0x65CA80,
// destroyed with 0x65CA00): the name is not looked up on the CD paths, so
// the picture is always written to the working directory.
void Write_Preview_Picture()
{
	RawFileClass file(PictureFile);
	Write_PCX_File(&file, MapSeedClass::Instance.Preview->ImageSurface, &FileSystem::TEMPERAT_PAL); // 0x7B05C0; +0x00; 0x885780
}

// Instance's settings' copy made again (LastSettings, 0xABE150): the old
// one deleted (slot 0 with 1), a new MapSeedClass (operator new 0x178,
// 0x595680) given the first 0x178 bytes of Instance (0x5E dwords, rep
// movs): the dialog's fields (its Description pointing at Instance's
// buffer), the file list's words (FileEntries, +0x20 .. +0x37: the copy
// shares Instance's items and frees them with itself) and the settings
// (FIX MapSeedLastSettingsList: the copy keeps its own empty list).
void Remake_Last_Settings()
{
	MapSeedClass & seed = MapSeedClass::Instance;
	delete seed.LastSettings;
	seed.LastSettings = new MapSeedClass();
	MapSeedClass & copy = *seed.LastSettings;
	copy.Mode = seed.Mode;                         // +0x04
	copy.Extension = seed.Extension;               // +0x08
	copy.Description = seed.Description;           // +0x0C
	copy.SpaceRequirement = seed.SpaceRequirement; // +0x10
	copy.Callback = seed.Callback;                 // +0x14
	copy.Result = seed.Result;                     // +0x18
	copy.unknown_1C = seed.unknown_1C;             // +0x1C
	if constexpr (!Fixes::Enabled) { // FIX MapSeedLastSettingsList (noted at Generate_Random_Map)
		// The vector's words but its vtable (+0x20, the same): the items
		// shared, and freed when the copy goes.
		copy.FileEntries.Items = seed.FileEntries.Items;                         // +0x24
		copy.FileEntries.Capacity = seed.FileEntries.Capacity;                   // +0x28
		copy.FileEntries.IsInitialized = seed.FileEntries.IsInitialized;         // +0x2C
		copy.FileEntries.IsAllocated = seed.FileEntries.IsAllocated;             // +0x2D
		copy.FileEntries.Count = seed.FileEntries.Count;                         // +0x30
		copy.FileEntries.CapacityIncrement = seed.FileEntries.CapacityIncrement; // +0x34
	}
	copy.Theater = seed.Theater;                   // +0x38
	copy.MapType = seed.MapType;                   // +0x3C
	copy.Resources = seed.Resources;               // +0x40
	copy.Ruggedness = seed.Ruggedness;             // +0x44
	copy.Time = seed.Time;                         // +0x48
	copy.WaterAmount = seed.WaterAmount;           // +0x4C
	copy.NumPlayers = seed.NumPlayers;             // +0x50
	copy.Tiberium = seed.Tiberium;                 // +0x54
	copy.TiberiumLayout = seed.TiberiumLayout;     // +0x58
	copy.Vegetation = seed.Vegetation;             // +0x5C
	copy.UrbanPresence = seed.UrbanPresence;       // +0x60
	copy.Width = seed.Width;                       // +0x64
	copy.Height = seed.Height;                     // +0x68
	copy.Accessibility = seed.Accessibility;       // +0x6C
	copy.RegionSize = seed.RegionSize;             // +0x70
	copy.Seed = seed.Seed;                         // +0x74
	std::memcpy(copy.DescriptionBuffer, seed.DescriptionBuffer, sizeof(copy.DescriptionBuffer)); // +0x78
}

// Instance's settings' copy deleted.
void Delete_Last_Settings()
{
	delete MapSeedClass::Instance.LastSettings; // slot 0 with 1
	MapSeedClass::Instance.LastSettings = nullptr;
}

// The idle call while the generator or the dialog runs (0x82AF14) and the
// settings' Callback (+0x14, 0xABDFEC). The Callback is LoadOptionsClass's
// void (*)(); it is called through that type, its answer not read, as in
// the executable.
void Set_Service(bool (*service)())
{
	RMG::IdleCallBack = service; // 0x82AF14
	MapSeedClass::Instance.Callback = reinterpret_cast<void (*)()>(service); // 0xABDFEC
}

// The ladder's territory of an internet tour game into `rules` (nothing
// otherwise).
void Find_Ladder_Rules(RefCountPtr & rules)
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	if (session.GameMode == 4 && session.unknown_0C == 3) { // 0xA8B244
		RefCountPtr found; // 0x65D430
		WOL::Ladder_Rules(&found, session.unknown_08); // 0x7B0390; 0xA8B240
		rules.Assign(found.Pointer); // 0x65D480; `found` released (0x65D460)
	}
}

} // namespace

// gamemd 0x596C70 MapSeedClass::Read_Dialog(void *) (?)
void MapSeedClass::Read_Dialog(void * dialog)
{
	// The selected item's data of a list (CB_GETCURSEL 0x147, then
	// CB_GETITEMDATA 0x150; SendMessageA 0x7E14A4).
	auto selected = [dialog](int id) {
		void * const list = Platform::Get_Dialog_Item(dialog, id); // GetDlgItem 0x7E14A8
		std::intptr_t const item = Platform::Send_Message(list, 0x147, 0, 0);
		return static_cast<int>(Platform::Send_Message(list, 0x150, static_cast<std::uintptr_t>(item), 0));
	};
	auto take = [](int & setting, int value) {
		int const before = setting;
		setting = value;
		if (before != value) {
			RMG::SettingsChanged = true; // 0xABE2D8
		}
	};
	take(MapType, selected(0x405));   // +0x3C
	take(Theater, selected(0x407));   // +0x38
	take(Resources, selected(0x408)); // +0x40
	take(Time, selected(0x3EA));      // +0x48
	int const width = Width;          // +0x64
	Width = selected(0x406);
	Height = Width;                   // +0x68
	if (width != Width) {
		RMG::SettingsChanged = true;
	}
	int const players = NumPlayers;   // +0x50
	NumPlayers = static_cast<int>(Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x3EB), 0x400, 0, 0)); // TBM_GETPOS
	if (players != NumPlayers) {
		RMG::SettingsChanged = true;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 'Place Urban Areas' (0.1): the box's state, for
		// the next map (the other settings are not drawn again for it).
		Library::Gamma1::Read_Urban_Box(dialog);
	}
	if (RMG::SettingsChanged) {
		Randomize_For_Type(MapType); // 0x597260
		// Instance's preview (0xABE154), whatever `this` is.
		Delete_Preview();
		RMG::SettingsChanged = false;
	}
	Clamp_Settings(); // 0x5975E0
}

// gamemd 0x597260 MapSeedClass::Randomize_For_Type(int) (?)
void MapSeedClass::Randomize_For_Type(int type)
{
	Randomizer & random = Randomizer::Global; // 0x886B88
	WaterAmount = random.RandomRanged(WaterMinimums[type], WaterMaximums[type]);                 // +0x4C
	Ruggedness = random.RandomRanged(RuggednessMinimums[type], RuggednessMaximums[type]);        // +0x44
	UrbanPresence = random.RandomRanged(UrbanMinimums[type], UrbanMaximums[type]);               // +0x60
	Accessibility = random.RandomRanged(AccessibilityMinimums[type], AccessibilityMaximums[type]); // +0x6C
	RegionSize = random.RandomRanged(RegionMinimums[type], RegionMaximums[type]);                // +0x70
	Tiberium = Resources * 20;                     // +0x54 from +0x40
	TiberiumLayout = random.RandomRanged(0, 100);  // +0x58
	// Instance's lists (0xABE260, 0xABE27C: their Items), whatever `this`
	// is.
	int low = Instance.RMGVegetationMinimums.Items[type];  // +0x284
	int high = Instance.RMGVegetationMaximums.Items[type]; // +0x2A0
	if (low < 0) {
		low = 0;
	} else if (low > 100) {
		low = 100;
	}
	if (high < 0) {
		high = 0;
	} else if (high > 100) {
		high = 100;
	}
	if (low > high) {
		low = high;
	}
	Vegetation = random.RandomRanged(low, high);   // +0x5C
	Seed = random.RandomRanged(0, 0xFFFF);         // +0x74
}

// gamemd 0x597380 MapSeedClass::Randomize() (?)
void MapSeedClass::Randomize()
{
	Randomizer & random = Randomizer::Global; // 0x886B88
	Theater = random.RandomRanged(0, 100) >= 50 ? 1 : 0; // +0x38
	MapType = random.RandomRanged(1, 4);   // +0x3C
	Time = random.RandomRanged(0, 3);      // +0x48
	Resources = random.RandomRanged(0, 3); // +0x40
	Width = random.RandomRanged(0, 3);     // +0x64
	Height = Width;                        // +0x68
	Randomize_For_Type(MapType);           // 0x597260
	LoadDescription(); // its body in line: LoadString (0x734E60) of TXT_RANDOM_MAP_DESCRIPTION, wcscpy into +0x78
	Seed = random.RandomRanged(0, 0xFFFF); // +0x74
	Clamp_Settings(); // 0x5975E0
}

// gamemd 0x597430 MapSeedClass::Apply_Ladder_Rules() (?)
void MapSeedClass::Apply_Ladder_Rules()
{
	RefCountPtr rules; // 0x65D430
	Find_Ladder_Rules(rules);
	if (rules.Pointer != nullptr) {
		WDTTerritory const & territory = *static_cast<WDTTerritory const *>(rules.Pointer);
		unsigned short const seed = static_cast<unsigned short>(territory.unknown_0C); // +0x0C, a word
		Seed = seed == 0 ? Randomizer::Global.RandomRanged(0, 0xFFFF) : seed; // +0x74
		auto size = [](unsigned char value) { return value <= 3 ? static_cast<int>(value) : 1; };
		Width = size(territory.unknown_12);  // +0x64 from +0x12
		Height = size(territory.unknown_13); // +0x68 from +0x13
		NumPlayers = 4;                      // +0x50
		switch (territory.unknown_1E) {      // +0x48 from +0x1E
		case 1:
			Time = 2;
			break;
		case 2:
			Time = 0;
			break;
		case 3:
			Time = 3;
			break;
		default: // 0 and above 3
			Time = 1;
			break;
		}
		MapType = territory.unknown_1C;            // +0x3C from +0x1C
		Theater = territory.unknown_1D;            // +0x38 from +0x1D
		RegionSize = territory.unknown_1F[2];      // +0x70 from +0x21
		Accessibility = territory.unknown_1F[5];   // +0x6C from +0x24
		Ruggedness = territory.unknown_1F[8];      // +0x44 from +0x27
		WaterAmount = territory.unknown_1F[11];    // +0x4C from +0x2A
		Tiberium = territory.unknown_1F[14];       // +0x54 from +0x2D
		TiberiumLayout = territory.unknown_1F[17]; // +0x58 from +0x30
		Vegetation = territory.unknown_1F[20];     // +0x5C from +0x33
		UrbanPresence = territory.unknown_1F[23];  // +0x60 from +0x36
		Resources = territory.Resources;           // +0x40 from +0x18
	}
	// `rules` released (0x65D460).
}

// gamemd 0x595BC0 Random_Map_Dialog(bool (*)()) (?)
int Random_Map_Dialog(bool (*service)())
{
	int answer = 0;
	MapSeedClass::Instance.ReadGeneratorRules(); // 0x5981F0
	void * const dialog = UI::BeginDialog(reinterpret_cast<char const *>(std::uintptr_t{0x105}),
		&Random_Map_Dialog_Proc, 0); // 0x622650; 0x596300
	if (dialog != nullptr) {
		Set_Service(service);
		Platform::Set_Window_Long(dialog, 8, reinterpret_cast<std::intptr_t>(&answer)); // SetWindowLongA 0x7E1470
		Platform::Send_Message(dialog, 0x4A9, 0, 1); // SendMessageA 0x7E14A4
		UI::FocusOnWindow(dialog); // 0x622800
		while (answer == 0 && !UI::Updated()) { // 0x623120
			if (service != nullptr) {
				service();
			}
			Refresh_Dialog_Frame(false); // 0x532100
		}
		UI::EndDialog(dialog); // 0x622720
	}
	RMG::IdleCallBack = &Game::CallBack_False; // 0x82AF14; 0x48D1D0
	MapSeedClass::Instance.Callback = nullptr; // 0xABDFEC
	if (MapSeedClass::Instance.Preview != nullptr) { // 0xABE154
		if (MapSeedClass::Instance.Preview->ImageSurface != nullptr) {
			Write_Preview_Picture();
		}
		Delete_Preview();
	}
	if (MapSeedClass::Instance.LastSettings != nullptr) { // 0xABE150
		Delete_Last_Settings();
	}
	return answer;
}

// gamemd 0x595FB0 Generate_Random_Map(HWND, bool (*)()) (?)
void Generate_Random_Map(void * dialog, bool (*service)())
{
	MapSeedClass & seed = MapSeedClass::Instance; // 0xABDFD8
	RefCountPtr rules; // 0x65D430
	Find_Ladder_Rules(rules);
	if (rules.Pointer != nullptr) {
		seed.NumPlayers = 4; // 0xABE028
	}
	// "rmcache\" + the settings' hash + ".mmp" (strncpy, strncat; 0x82BB38,
	// 0x82BB30), the hash's block freed.
	char * const hash = NetShare::Settings_Hash_Text(); // 0x5E84D0
	char cacheName[0x80] = {};
	std::strncpy(cacheName, "rmcache\\", sizeof(cacheName));
	std::strncat(cacheName, hash, sizeof(cacheName) - std::strlen(cacheName) - 1);
	::operator delete(hash); // 0x7C8B3D
	std::strncat(cacheName, ".mmp", sizeof(cacheName) - std::strlen(cacheName) - 1);
	CCFileClass cache(cacheName); // 0x4739F0
	if (cache.Exists(false)) { // 0x473C50
		if (seed.Preview == nullptr) {
			seed.Preview = new PreviewClass(); // operator new(4), 0x6406E0
		}
		if (seed.Preview->ReadPCXPreview(cacheName)) { // 0x641DB0
			Write_Preview_Picture();
			Delete_Preview();
			return; // the file, its Buffer and `rules` go with the locals
		}
		Delete_Preview();
	}
	Set_Service(service);
	if (seed.Seed == -1) { // 0xABE04C
		seed.Seed = Randomizer::Global.RandomRanged(0, 0xFFFF); // 0x886B88
	}
	seed.Generate(true, dialog); // 0x598960
	// Drawn through unchecked, as in the executable: Generate (InitMap
	// with a preview) makes the preview when there is none.
	seed.Preview->GeneratePreviewImage(); // 0x641140
	if (SessionClass::Instance.GameMode == 4 && SessionClass::Instance.unknown_0C == 3) {
		NetShare::Send_Preview(seed.Preview); // 0x5E7EB0
	}
	// FIX MapSeedLastSettingsList: in Remake_Last_Settings, the executable
	// copies the file list's words (FileEntries) with the rest of the
	// first 0x178 bytes, so the copy shares Instance's file entries and
	// deletes them when it goes (Instance left with stale pointers, freed a
	// second time); this leaves the copy its own empty list.
	Remake_Last_Settings();
	ScenarioClass::Instance->SetFileName("RandomMap"); // 0xA8B230; 0x686700; 0x82BB24
	Refresh_Dialog_Frame(false); // 0x532100
	if (seed.Preview != nullptr) {
		if (seed.Preview->ImageSurface != nullptr) {
			// A RawFileClass (0x65CA80), as at Write_Preview_Picture.
			RawFileClass file(PictureFile);
			Write_PCX_File(&file, seed.Preview->ImageSurface, &FileSystem::TEMPERAT_PAL); // 0x7B05C0
			// FindFirstFileA (0x7E1208): the handle is not closed (quirk kept).
			Platform::FindData found;
			if (Platform::Find_First(CacheDirectory, &found) == Platform::Find_Invalid()) {
				Platform::Create_Directory(CacheDirectory); // CreateDirectoryA 0x7E1108, no attributes
			}
			Platform::Copy_File(PictureFile, cacheName, 0); // CopyFileA 0x7E1104
			RMG::PruneMapCache(); // 0x595CE0
			// The file's destructor (~RawFileClass 0x65CA00 in the executable).
		}
		Delete_Preview();
	}
	if (seed.LastSettings != nullptr) {
		Delete_Last_Settings();
	}
}

// gamemd 0x596300 Random_Map_Dialog_Proc(HWND, unsigned, WPARAM, LPARAM) (?)
std::intptr_t Random_Map_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return handled;
	}
	int * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // GetWindowLongA 0x7E1474
	MapSeedClass & seed = MapSeedClass::Instance; // 0xABDFD8
	if (message == 0x114) { // WM_HSCROLL
		void * const control = reinterpret_cast<void *>(lParam);
		if (control != nullptr && Platform::Get_Dialog_Control_Id(control) == 0x3EB) { // GetDlgCtrlID 0x7E13B4
			Disable_Done_And_Save(dialog);
			seed.Read_Dialog(dialog); // 0x596C70
			Platform::Invalidate_Rect(dialog, nullptr, 0); // InvalidateRect 0x7E149C
		}
		return 0;
	}
	if (message == 0xF) { // WM_PAINT
		if (seed.Preview != nullptr) { // 0xABE154
			if (!OwnerDraw::WindowSkipDraw(Platform::Get_Dialog_Item(dialog, 0x468))) { // 0x6067A0
				seed.Preview->DrawStartPoints(dialog); // 0x640710
			}
		}
		if (ProgressScreenClass::Instance.HasWindow()) { // 0xAC4F58; 0x643E60
			ProgressScreenClass::Instance.Draw(-1, -1); // 0x643AE0
		}
		Platform::Validate_Rect(dialog, nullptr); // ValidateRect 0x7E1478
		return 0;
	}
	if (message == 0x497) { // the dialog's start
		RMG::unknown_82B02C = -1; // 0x82B02C
		Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x620), Unsorted::ArmageddonMode ? 0 : 1); // 0xA8ED6B
		if (seed.Seed == -1) { // 0xABE04C
			seed.Seed = ScenarioClass::Instance->Random.RandomRanged(0, 0xFFFF); // 0xA8B230 +0x218
			RMG::SettingsChanged = true;
		}
		RMG::ChangeOnGenerate = true; // 0x82B030
		seed.Init_Dialog(dialog); // 0x596E50
		Enable_Load_And_Delete(dialog);
		Disable_Done_And_Save(dialog);
		return 0;
	}
	if (message != 0x111) { // WM_COMMAND
		return 0;
	}
	int const id = static_cast<int>(wParam & 0xFFFF);
	unsigned const notification = static_cast<std::uint32_t>(wParam) >> 16;
	switch (id) {
	case 0x621: // randomize
		seed.Read_Dialog(dialog);
		seed.Init_Dialog(dialog);
		seed.Randomize(); // 0x597380's body in line
		seed.Init_Dialog(dialog);
		Delete_Preview();
		Disable_Done_And_Save(dialog);
		Platform::Invalidate_Rect(dialog, nullptr, 0);
		return 0;
	case 0x5C0: // cancel
		*answer = 2;
		return 1;
	case 0x3EA:
	case 0x405:
	case 0x406:
	case 0x407:
	case 0x408:
		if (notification == 1) { // CBN_SELCHANGE
			Disable_Done_And_Save(dialog);
			seed.Read_Dialog(dialog);
			Platform::Invalidate_Rect(dialog, nullptr, 0);
		}
		return 0;
	case 0x620: { // generate
		WWMouseClass::Instance->HideCursor(); // 0x887640, slot 3
		if (RMG::ChangeOnGenerate) { // 0x82B030
			RMG::SettingsChanged = true; // 0xABE2D8
		} else {
			RMG::SettingsChanged = false;
			RMG::ChangeOnGenerate = true;
		}
		seed.Read_Dialog(dialog);
		// The starts forgotten (in line): eight cells NoCell, the count 0,
		// eight tiles (0, 0), the tile box 0.
		for (int i = 0; i < 8; ++i) {
			RMG::StartCells[i] = RMG::NoCell; // 0xABE304; 0xABE300
		}
		RMG::StartCount = 0; // 0xABED0C
		for (int i = 0; i < 8; ++i) {
			RMG::StartTiles[i][0] = 0; // 0xABE328
			RMG::StartTiles[i][1] = 0;
		}
		RMG::TileLeft = 0;   // 0xABDFD4
		RMG::TileTop = 0;    // 0xABDFD0
		RMG::TileWidth = 0;  // 0xABEC90
		RMG::TileHeight = 0; // 0xABECD0
		RMG::StartsToScenario(); // its body in line (0x58BB30)
		for (int control : GenerateControls) {
			Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, control), 0);
		}
		seed.LoadDescription(); // its body in line: TXT_RANDOM_MAP_DESCRIPTION into +0x78
		seed.Generate(true, dialog); // 0x598960
		seed.Preview->GeneratePreviewImage(); // 0x641140, unchecked as in Generate_Random_Map
		for (int control : GenerateControls) {
			Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, control), 1);
		}
		Remake_Last_Settings();
		WWMouseClass::Instance->ShowCursor(); // slot 4
		InputManagerClass::Instance->DoSomething(); // 0x87F770; 0x54F720
		Platform::Post_Message(dialog, 0xF, 0, 0); // PostMessageA 0x7E14AC, WM_PAINT
		return 0;
	}
	case 0x6C2: // load
		seed.Read_Dialog(dialog);
		if (seed.LoadDialog()) { // 0x5587F0
			RMG::ChangeOnGenerate = false; // 0x82B030
			Platform::Post_Message(dialog, 0x111, 0x620,
				reinterpret_cast<std::intptr_t>(Platform::Get_Dialog_Item(dialog, 0x620)));
		}
		while (WWMouseClass::Instance->GetRefCount() != 0) { // slot 10
			WWMouseClass::Instance->ShowCursor(); // slot 4
		}
		seed.Init_Dialog(dialog);
		return 0;
	case 0x6C3: // save
		seed.Read_Dialog(dialog);
		seed.SaveDialog(seed.DescriptionBuffer); // 0x558810; 0xABE050
		Enable_Load_And_Delete(dialog);
		return 0;
	case 0x6C4: // delete
		seed.Read_Dialog(dialog);
		seed.DeleteDialog(); // 0x558840
		Enable_Load_And_Delete(dialog);
		return 0;
	case 0x6C5: { // done
		seed.Read_Dialog(dialog);
		bool write = false;
		if (Unsorted::ArmageddonMode) { // 0xA8ED6B
			seed.Generate(false, dialog);
			write = true;
		} else if (seed.Preview == nullptr || seed.Preview->ImageSurface == nullptr) {
			seed.Generate(true, dialog);
			write = Unsorted::ArmageddonMode; // asked again
		}
		if (write) {
			ScenarioClass::Instance->SetFileName("Random Map"); // 0x686700; 0x82BB50
			ScenarioClass::Write_Scenario_INI("RandMap.Map", true); // 0x687CE0; 0x82BB44
		}
		*answer = 1;
		return 1;
	}
	default:
		return 0;
	}
}
