// The sidebar layer's slots of the map object (wave 18g): One_Time,
// Init_Clear and the art (slots 50 and 53).
#include "sidebar/sidebarclass.h"

#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "file/filesystem.h"
#include "game/initialvalues.h"
#include "graphics/shpstruct.h"
#include "graphics/sidebarpalette.h"
#include "graphics/surface.h"
#include "mix/mixfileclass.h"
#include "power/powerclass.h"
#include "ui/ownerdraw.h"

#include <cstdio>
#include <new>

bool SidebarClass::ArtOwned[8] = {};            // 0xB0B488
bool SidebarClass::ObserverShapeOwned[15] = {}; // 0xB0B4CC

namespace {

// Frees `shape` when it is a block of its own and clears the flag. The
// pointer is left as it is (it dangles after a free, as in the original).
void FreeIfOwned(void * shape, bool & owned)
{
	if (owned) {
		::operator delete(shape); // 0x7C8B3D
		owned = false;
	}
}

// A drawer made anew from a copy of `palette` over the primary surface:
// the old one destroyed (slot 0, deleting) and forgotten, then
// ConvertClass(copy, copy, DSurface::Primary, 1, false) (0x48E740).
void RemakeDrawer(ConvertClass *& drawer, BytePalette const * palette)
{
	BytePalette const copy = *palette; // 0xC0 words copied (rep movsd)
	if (drawer != nullptr) {
		delete drawer;
		drawer = nullptr;
	}
	drawer = new ConvertClass(copy, copy, DSurface::Primary, 1, false); // 0x188 bytes; 0x887308
}

// `button` shows the shape read whole from `name` (SetShape called
// directly, no size of its own), takes the block's ownership
// (SetLoadedStatus) and draws through the sidebar's drawer.
void LoadButton(ShapeButtonClass & button, char const * name, bool & owned)
{
	SHPStruct * const shape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(name, owned)); // 0x4A38D0
	button.ShapeButtonClass::SetShape(shape, 0, 0); // 0x69DE00
	button.SetLoadedStatus(owned);                  // 0x69DEA0
	button.Drawer = FileSystem::SIDEBAR_PAL;        // +0x50; 0x87F6CC
}

// The observer's shapes, by ObserverShapes index (0x83F9E0 .. 0x83F938).
char const * const ObserverNames[15] = {
	"OBSALLI.SHP", "OBSSOVI.SHP", "OBSYURI.SHP", "RANI.SHP", "OBSI.SHP",
	"USAI.SHP", "JAPI.SHP", "FRAI.SHP", "GERI.SHP", "GBRI.SHP",
	"DJBI.SHP", "ARBI.SHP", "LATI.SHP", "RUSI.SHP", "YRII.SHP",
};

} // namespace

// gamemd 0x6A5000 SidebarClass::One_Time()
void SidebarClass::One_Time()
{
	PowerClass::One_Time(); // 0x63F7B0 on `this`
	// Quirk kept: the same shape is taken four times.
	for (int i = 0; i < 4; ++i) {
		FileSystem::DARKEN_SHP = static_cast<SHPStruct *>(MixFileClass::Retrieve("DARKEN.SHP", false)); // 0x83F92C; 0x5B40B0; 0xB07BC0
	}
}

// gamemd 0x6A5030 SidebarClass::Init_Clear()
void SidebarClass::Init_Clear()
{
	PowerClass::Init_Clear(); // 0x63F730 on `this`
	SidebarNeedsRedraw = true;  // +0x53A6
	unknown_bool_5515 = false;  // +0x5515
	unknown_bool_5514 = false;  // +0x5514
	for (StripClass & strip : Tabs) { // +0x1544, 0xF94 each
		strip.Init_Clear(); // 0x6A81B0
	}
	ActiveTabIndex = 0; // +0x539C
	unknown_53A0 = 0;   // +0x53A0
	// Slot 54 (+0xD8) of `this`: TabClass's entry (0x6D04F0), reached
	// through the tab layer's Instance, the one map object (no virtuals in
	// this tree; map/mouseclass.h).
	TabClass::Instance.Activate(0);
}

// gamemd 0x6A5BF0 SidebarClass::DisposeOfArt()
void SidebarClass::DisposeOfArt()
{
	PowerClass::DisposeOfArt(); // 0x63F7E0 on `this`
	void * const art[8] = {GDIShapes[0], GDIShapes[1], GDIShapes[2], unknown_B0B474, // 0xB0B468 ..
		unknown_B0B478, unknown_B0B47C, unknown_B0B480, FileSystem::GCLOCK2_SHP};     // .. 0xB0B484
	for (int i = 0; i < 8; ++i) {
		FreeIfOwned(art[i], ArtOwned[i]); // 0xB0B488 + i
	}
	// Quirk kept: the observer's shape 4 is freed after shape 13.
	static int const order[15] = {0, 1, 2, 3, 5, 6, 7, 8, 9, 10, 11, 12, 13, 4, 14};
	for (int i : order) {
		FreeIfOwned(ObserverShapes[i], ObserverShapeOwned[i]); // 0xB0B490 + 4 i, 0xB0B4CC + i
	}
	InitialValues::g_b07df8.ClearShape();                     // 0xB07DF8; 0x69DE70
	InitialValues::SidebarClass_ToggleRepairButton.ClearShape(); // 0xB0B3A0
	for (ShapeButtonClass & tab : TabButtons) { // 0xB07C48, 0x60 each
		tab.ClearShape();
	}
	InitialValues::g_b0b328.ClearShape(); // 0xB0B328
	InitialValues::g_b0b408.ClearShape(); // 0xB0B408
}

// gamemd 0x6A5840 SidebarClass::Init_For_House()
void SidebarClass::Init_For_House()
{
	PowerClass::Init_For_House(); // 0x63F7C0 on `this`
	RemakeDrawer(FileSystem::SIDEBAR_PAL, OwnerDraw::GetSidebarPalette()); // 0x87F6CC; 0x72F4A0
	FileSystem::GCLOCK2_SHP = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("GCLOCK2.SHP", ArtOwned[7])); // 0xB0B484
	// One ownership flag for the buttons (a stack byte, cleared once
	// before the first; each read sets it).
	bool owned = false;
	LoadButton(InitialValues::g_b07df8, "SELL.SHP", owned);                         // 0xB07DF8
	LoadButton(InitialValues::SidebarClass_ToggleRepairButton, "REPAIR.SHP", owned); // 0xB0B3A0
	for (int i = 0; i < 4; ++i) {
		char name[0x100];
		std::snprintf(name, sizeof(name), "TAB%02d.SHP", i); // 0x83FA34; 0x7C8EF4
		LoadButton(TabButtons[i], name, owned); // 0xB07C48 + i * 0x60
	}
	LoadButton(InitialValues::g_b0b328, "R-DN.SHP", owned); // 0xB0B328
	LoadButton(InitialValues::g_b0b408, "R-UP.SHP", owned); // 0xB0B408
	GDIShapes[0] = FileSystem::LoadWholeFileEx("SIDE1.SHP", ArtOwned[0]); // 0xB0B468
	GDIShapes[1] = FileSystem::LoadWholeFileEx("SIDE2.SHP", ArtOwned[1]);
	GDIShapes[2] = FileSystem::LoadWholeFileEx("SIDE3.SHP", ArtOwned[2]);
	unknown_B0B474 = FileSystem::LoadWholeFileEx("ADDON.SHP", ArtOwned[3]); // 0xB0B474
	RemakeDrawer(FileSystem::OBSERVER_PAL, OwnerDraw::GetObserverPalette()); // 0x87F6D0; 0x72F4E0
	for (int i = 0; i < 15; ++i) {
		ObserverShapes[i] = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(ObserverNames[i], ObserverShapeOwned[i])); // 0xB0B490
	}
}
