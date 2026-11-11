#pragma once

#include "abstract/abstractclass.h"
#include "runtime/structures.h"
#include "stage/stageclass.h"

class FactoryClass;
class TechnoClass;

// One cameo of a sidebar strip: what can be built there and how far its
// production is. 0x34 bytes. Names and offsets from YRpp's SidebarClass.h
// (BuildType).
struct BuildType
{
	// The loading path and the tests: nothing listed.
	BuildType() = default;

	// What the executable's constructor (which YRpp lists as
	// BuildType(int, AbstractType)) does: it starts the progress stage
	// (value 0, unchanged, timer started this frame with nothing left,
	// rate 0, step 1) and touches nothing else, so the item, the factory
	// and the flash frame of a slot constructed in place keep what the
	// memory held.
	void Construct();

	int ItemIndex = -1;                           // +0x00
	AbstractType ItemType = AbstractType::None;   // +0x04
	bool IsAlt = false;                           // +0x08  set on buildings that go on tab 2
	FactoryClass * CurrentFactory = nullptr;      // +0x0C
	unsigned unknown_10 = 0;                      // +0x10
	StageClass Progress;                          // +0x14  how much of the object is built
	int FlashEndFrame = 0;                        // +0x30
};

// One tab of the sidebar: its list of cameos and scroll state. 0xF94
// bytes. Names and offsets from YRpp's SidebarClass.h (StripClass).
struct StripClass
{
	// (?) Whether the strip lists anything. Named by behavior.
	bool HasCameos() const;

	StageClass Progress;             // +0x00
	bool AllowedToDraw = false;      // +0x1C  prevents redrawing while the list is laid out
	Point2D Location{};              // +0x20
	RectangleStruct Bounds{};        // +0x28
	int Index = 0;                   // +0x38  the index of this tab
	bool NeedsRedraw = false;        // +0x3C
	unsigned char unknown_3D = 0;    // +0x3D
	unsigned char unknown_3E = 0;    // +0x3E
	unsigned char unknown_3F = 0;    // +0x3F
	unsigned unknown_40 = 0;         // +0x40
	int TopRowIndex = 0;             // +0x44  scroll position: the topmost visible row
	unsigned unknown_48 = 0;         // +0x48
	unsigned unknown_4C = 0;         // +0x4C
	unsigned unknown_50 = 0;         // +0x50
	int CameoCount = 0;              // +0x54  filled cameos
	BuildType Cameos[75];            // +0x58
};

// The sidebar layer of the map object (YRpp SidebarClass.h: SidebarClass
// derives from PowerClass, RadarClass, DisplayClass ..., and
// SidebarClass::Instance is the Map object at 0x87F7E8). As with
// RadarClass, a standalone class with only the fields the converted
// functions touch, at their original offsets as documentation (MERGE: the
// layer above PowerClass once the Map object is declared with its full
// type). Its redraw requests go to MapClass::Instance (GScreenClass slot
// 14, 0x4F42F0), the same object in the executable.
class SidebarClass
{
public:
	// Asks for tab `tab` to be drawn again when it is the one showing: the
	// sidebar and the tab's strip are flagged and a redraw requested
	// (mode 0). Nothing for another tab.
	void RepaintSidebar(int tab);

	// (?) RepaintSidebar, and the frame at +0x53A0 is moved on to two
	// frames from now unless it is later already. Named by behavior
	// (BuildingClass slot 311 calls it).
	void RepaintSidebarSoon(int tab);

	// A techno of the player's was destroyed: the cameo of its type may
	// be buildable again. Nothing while the sidebar is not active, for a
	// null techno or without a player. When the tab its kind belongs in
	// (GetObjectTabIdx with its kind and array index) is the one showing
	// and the player is at the type's build limit (HouseClass::IsAtBuildLimit),
	// the sidebar and that tab's strip are flagged, a redraw is requested
	// (mode 0) and the frame at +0x53A0 moved on to two frames from now
	// unless it is later already. A building of a Helipad type flags tab
	// 3's strip the same way while tab 3 shows (whatever the limit says).
	void OnTechnoDestroyed(TechnoClass * techno);

	// Which tab an object of kind `kind` with type index `index` belongs
	// in: 2 for infantry, 3 for vehicles and aircraft, 0 for a building
	// (1 when ObjectTypeClass::IsBuildCat5 answers 5: a defense), 1 for
	// superweapons and specials, -1 for anything else. A __fastcall
	// static in the executable; the third word is not read.
	static int GetObjectTabIdx(AbstractType kind, int index, int unused);

	// The same from the type's kind alone and a building's BuildCat: 2
	// for an infantry type, 3 for a unit or aircraft type, 0 or 1 (BuildCat
	// 5) for a building type, -1 for anything else. A __fastcall static
	// in the executable; the third word is not read.
	static int GetObjectTabIdx(AbstractType kind, int buildCat, bool unused);

	// (?) The cameo of an object of kind `kind` and type index `index`,
	// on the tab that kind belongs in (GetObjectTabIdx's rule, inlined),
	// is given `factory` as its production line; the tab's strip is
	// flagged (NeedsRedraw and the byte after it) and a redraw requested
	// (mode 0). False when the tab lists no such cameo, or for a kind
	// that belongs in no tab (the executable then reads the strip before
	// the first). Named by behavior; HouseClass::Begin_Production calls
	// it for the player at this computer.
	bool SetCameoFactory(FactoryClass * factory, AbstractType kind, int index);

	StripClass Tabs[4];                         // +0x1544
	unsigned unknown_5394 = 0;                  // +0x5394
	unsigned unknown_5398 = 0;                  // +0x5398
	int ActiveTabIndex = 0;                     // +0x539C
	int unknown_53A0 = 0;                       // +0x53A0  a frame number (?): see RepaintSidebarSoon
	bool HideObjectNameInTooltip = false;       // +0x53A4
	bool IsSidebarActive = false;               // +0x53A5
	bool SidebarNeedsRedraw = false;            // +0x53A6
	bool SidebarBackgroundNeedsRedraw = false;  // +0x53A7
	bool unknown_bool_53A8 = false;             // +0x53A8
};

// The layer above the sidebar (YRpp MouseClass.h: TabClass). The one
// object is the Map object at 0x87F7E8 (MERGE as for SidebarClass).
class TabClass : public SidebarClass
{
public:
	// The Map object seen as its tab layer.
	static TabClass Instance; // 0x87F7E8

	// (?) Marks the mission timer as pinged and asks for a redraw (mode
	// 0). The trigger actions that start, stop or change the mission
	// timer call it. Named by behavior.
	void PingMissionTimer();

	bool ThumbActive = false;         // +0x5544
	bool MissionTimerPinged = false;  // +0x5545
};

// The layer above the tabs (YRpp MouseClass.h: ScrollClass; vtable
// 0x7F1094). The one object is the Map object at 0x87F7E8 (MERGE as for
// SidebarClass); its fields are YRpp's, at the code's offsets (YRpp's
// names for the last three bytes repeat +0x5548..+0x554A).
class ScrollClass : public TabClass
{
public:
	// The Map object seen as its scroll layer.
	static ScrollClass Instance; // 0x87F7E8

	// (?) Slot 35 of the map object's vtable (ScrollClass and MouseClass;
	// the layers below hold DisplayClass's 0x4AEAD0): DisplayClass's
	// CancelBand (on DisplayClass::Instance, the same object in the
	// executable), the byte at +0x555A cleared, and the mouse capture
	// given back when the game's window (Game::hWnd) has it. Named after
	// DisplayClass's.
	void CancelBand();

	unsigned unknown_int_5548 = 0;    // +0x5548
	unsigned char unknown_byte_554C = 0; // +0x554C
	unsigned unknown_int_5550 = 0;    // +0x5550
	unsigned unknown_int_5554 = 0;    // +0x5554
	bool unknown_byte_5558 = false;   // +0x5558
	bool unknown_byte_5559 = false;   // +0x5559
	bool unknown_byte_555A = false;   // +0x555A  cleared by CancelBand
};
