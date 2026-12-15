#pragma once

#include "abstract/abstractclass.h"
#include "power/powerclass.h"
#include "runtime/noticesink.h"
#include "runtime/structures.h"
#include "runtime/timer.h"
#include "stage/stageclass.h"
#include "ui/controlclass.h"
#include "ui/shapebuttonclass.h"

class ColorScheme;
struct IStream;
class FactoryClass;
struct SHPStruct;
class HouseClass;
class Surface;
class TechnoClass;
class TechnoTypeClass;
struct StripClass;

// (?) StageClass's constructor as the sidebar code has it out of line
// (0x6AC870, a __thiscall on `stage`): value 0, not changed, the timer
// started this frame with nothing left, rate 0, step 1. Named by
// behavior; a free function because StageClass (stage/stageclass.h) keeps
// its member defaults (MERGE).
void ConstructStage(StageClass & stage);

// (?) A timer on the system clock started with `timeLeft` left (0x4F1B00,
// a __thiscall constructor on `timer`): StartTime the SystemTimer's time
// (0x6C8C40, asked with the clock word), TimeLeft `timeLeft`; the clock
// word is not touched. Named by behavior; a free function because the
// timer type (runtime/timer.h) keeps its member defaults. The map
// object's loading constructor (SidebarClass::ConstructNoInit) is its one
// caller.
void ConstructSystemTimer(CDTimerClass & timer, int timeLeft);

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

	// Whether a cameo of kind `kind1` and type index `index1` goes before
	// one of `kind2` / `index2` in a strip (YRpp: SortsBefore, __stdcall).
	// Nothing goes after an empty slot (kind2 None). Two superweapons:
	// the shorter RechargeTime first, then the UI names compared (wcscmp,
	// ties go first). Two technos: those whose AIBasePlanningSide is the
	// player's side first; then ground units (neither ConsideredAircraft
	// nor Naval, counted only for unit and aircraft types) before
	// aircraft before naval, a superweapon before any techno; within a
	// group the lower TechLevel, then the lower cost for the player (slot
	// 33), then the UI names. Both types are looked up
	// (TechnoTypeClass::GetByTypeAndIndex) whatever the kinds.
	static bool SortsBefore(AbstractType kind1, int index1, AbstractType kind2, int index2);

	int ItemIndex = -1;                           // +0x00
	AbstractType ItemType = AbstractType::None;   // +0x04
	// YRpp's IsAlt: the executable stores a building type's whole BuildCat
	// here (ObjectTypeClass::IsBuildCat5) and SelectClass::Action reads it
	// back as the BuildCat that picks the production line (5, Combat: the
	// defenses' own); 0 for every other kind.
	int IsAlt = 0;                                // +0x08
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

	// (?) 0x6A8160: DARKEN.SHP taken from the mixes (MixFileClass::
	// Retrieve) into FileSystem::DARKEN_SHP; `id` is not read
	// (SidebarClass::One_Time does this four times in line). Named by
	// behavior.
	static void One_Time(int id);

	// (?) 0x6A8180: the sidebar image (+0xB8) of superweapon type `index`
	// (compared unsigned against the count), null out of range. No caller
	// in the executable. Named by behavior.
	static SHPStruct * Super_Cameo(unsigned index);

	// (?) 0x6A8860: the pending scroll count (+0x48) moved by `rows`: up
	// (when `up`) unless TopRowIndex is 0; down unless the rows below are
	// empty (for the observer when half the visible rows plus TopRowIndex
	// reach ObserverRowCount, else when twice TopRowIndex plus the visible
	// rows reach CameoCount). Whether it moved. No caller in the
	// executable. Named by behavior.
	bool Scroll_Rows(bool up, int rows);

	// (?) 0x6A8920 (0x6A89B0 is a part of it): Scroll_Rows by one, as
	// SidebarClass::Scroll has it for a strip, without its redraw. No
	// caller in the executable. Named by behavior.
	bool Scroll(bool up);

	// (?) 0x6A89E0: Scroll_Rows by the visible rows (1 for the observer),
	// the rows below judged as Scroll_Rows does. No caller in the
	// executable. Named by behavior.
	bool Scroll_Page(bool up);

	// (?) 0x6A8B10: NeedsRedraw set and a sidebar redraw requested (mode
	// 0, MapClass slot 14). No caller in the executable. Named by
	// behavior.
	void Flag_To_Redraw();

	// (?) 0x6A94F0: the progress shown on cameo `slot`: its factory's
	// (FactoryClass::GetProgress, 0 without one); while unknown_10 is 1
	// and that is below the slot's own Progress value, halfway between
	// the two (toward zero). No caller in the executable. Named by
	// behavior.
	int Cameo_Progress(int slot) const;

	// (?) 0x6ABA60: the first cameo of `kind` and `index` among the
	// CameoCount takes `factory`, the strip flagged (unknown_3D and
	// NeedsRedraw) and a sidebar redraw requested (mode 0); whether there
	// was one (SidebarClass::SetCameoFactory does this in line). Named by
	// behavior.
	bool Set_Factory(FactoryClass * factory, AbstractType kind, int index);

	// (?) 0x6AC740: the first of all 75 slots (not only the filled ones)
	// whose ItemIndex is `index` (the kind is not compared) flashes until
	// `frames` from now (FlashEndFrame). Nothing for none. No caller in
	// the executable. Named by behavior.
	void Flash_Cameo(int index, int frames);

	// (?) Puts a cameo of kind `kind` and type index `index` into the
	// list, before the first slot it sorts before (BuildType::SortsBefore,
	// the slot just past the old end included), the slots from there on
	// moving down one. CameoCount goes up first and stays up even when no
	// slot is found (the slot past the end holds a cameo that sorts
	// first). The new slot gets the kind and index, IsAlt from
	// ObjectTypeClass::IsBuildCat5 for a building type, no factory, its
	// progress at 0 with the timer started this frame and no rate, and no
	// flash. Named by behavior.
	void AddCameo(AbstractType kind, int index);

	// (?) `factory`'s production line is dropped from the strip: when it
	// builds a building, TechnoClass::ClearSidebarTabObject is told of it
	// first; every listed cameo with that factory has it abandon its
	// production (FactoryClass::AbandonProduction) and loses the factory
	// and the word after it. When one did, the strip is flagged
	// (NeedsRedraw), the map asked to redraw the sidebar (mode 0) and
	// SidebarClass::CameosChanged set. When no other listed cameo has a
	// factory (or none is listed) the byte at +0x3D is cleared. Answers
	// whether a cameo had the factory. Named by behavior.
	bool AbandonFactory(FactoryClass * factory);

	// (?) The tip of the cameo `slot` places past the first one shown (two
	// cameos a row from TopRowIndex). Null while the game is not running
	// (Game::IsActive), for a slot past the listed cameos and, a quirk of
	// the original, whenever the strip lists 75 cameos or more. A
	// superweapon cameo (kind Special) answers its type's UIName. A techno
	// cameo answers TXT_MONEY_FORMAT_2 filled with the type's UIName and
	// its cost for the player (slot 33), or TXT_MONEY_FORMAT_1 with the
	// cost alone when HideName is set, in SidebarClass::TooltipBuffer,
	// every space of it turned into a line break; null when the kind has
	// no type array. Named by behavior.
	WideChar const * GetTip(int slot);

	// (?) The strip drawn on the sidebar surface (DSurface::Sidebar), only
	// while AllowedToDraw is set and with `full` or NeedsRedraw (cleared;
	// SidebarClass::ActiveStripChanged set). Rows: the sidebar's
	// (VisibleCameoSlots' rule, inlined) plus one when unknown_3F is set.
	// Anyone but the observer sees two cameos a row from TopRowIndex, at
	// the strip's Location less SidebarBounds.X plus CameoColumnSpacing a
	// column, one down plus CameoRowSpacing a row (unknown_4C less
	// CameoRowSpacing further down with unknown_3F). A slot past CameoCount
	// draws only its flash. A Special cameo: its type's SidebarImage, its
	// readiness (SuperClass::NameReadiness) and its clock
	// (AnimStage + 1, unless ShouldDrawProgress says no), always. A techno
	// cameo: its type's cameo (GetCameo). With a factory the clock (its
	// progress, or halfway to the slot's own when that state is 1 and
	// further) and the "TXT_READY" text when it is done (no clock then);
	// it is drawn even without `full` while not done. Without one the
	// slot's state (unknown_10) decides: 0 only with `full`, 1 a clock at
	// half its own progress, 2 an empty clock, darkened, 3 no clock. The
	// cameo is darkened (DARKEN_SHP) when it cannot be built now: a building
	// while some cameo of the strip is in state 1 or 2, no factory building
	// for it (slot 37), or the player's CanBuild says
	// TemporarilyUnbuildable or IsAtBuildLimit (never with a factory, or in
	// states 1 and 3). Over that: a frame around it (DrawRectEx) while the
	// mouse is over its button and input is not locked; the darkening
	// flashed (frames 9 to 15 of every 16) until FlashEndFrame; the type's
	// name (DrawCameoName); the count of the type the player's primary
	// factory of its kind holds when more than one, or one that is not the
	// object being built; then the texts, and "TXT_HOLD" under the clock
	// when the factory has no rate or is suspended, or the state is 2. The
	// observer sees one player a row (two cameo rows, ObserverRowCount at
	// most): the side's background, the country's flag, the name, the
	// rank (internet games: "TXT_UNRANKED" below 1, else "GUI:ObsRank"),
	// "GUI:ObsKills", "GUI:ObsUnits" and "GUI:ObsCredits". unknown_50
	// takes unknown_4C at the end. SidebarClass::Draw calls it on the
	// showing strip. Named by behavior.
	void Draw(bool full);

	// (?) `name` drawn on the sidebar surface below a cameo while HideName
	// is set (the tips then leave the name out), nothing for a null name:
	// in the DarkRed scheme's colour (ColorScheme::Find with 1 row, its
	// BaseColor as hue, saturation and value, packed), in the game's font
	// clipped (SetField41) to `bounds`, wrapped at `width`, its last line's
	// bottom on `where`'s Y plus one line (the font's LineHeight less the
	// text's height), from `where`'s X (BitText::DrawText). A __fastcall
	// static (name in ECX, where in EDX). Named by behavior.
	static void DrawCameoName(WideChar const * name, Point2D const * where, RectangleStruct const * bounds, int width);

	// What the executable's constructor (0x6A80A0; SidebarClass's
	// constructor builds the four strips with it) does to a strip's
	// memory: its progress stage started this frame (value 0, unchanged,
	// nothing left, rate 0, step 1), Location (0, 0), Bounds the empty
	// rectangle at 0xB07DC8, Index 0, NeedsRedraw set, the bytes +0x3D to
	// +0x3F cleared, unknown_40 -1, TopRowIndex, unknown_48, unknown_4C,
	// unknown_50 and CameoCount 0; then each of the 75 cameos' stages
	// (BuildType::Construct) and, in a second pass, each cameo's ItemIndex
	// 0, ItemType None, the IsAlt dword (the flag and its three pad bytes)
	// 0 and no factory. AllowedToDraw, the cameos' unknown_10 and
	// FlashEndFrame keep what the memory held. A member here because the
	// struct keeps its member defaults for the loading path and the tests.
	void Construct();

	// (?) The strip emptied for a new game: the bytes +0x3D to +0x3F
	// cleared, unknown_40 -1, TopRowIndex, unknown_4C and CameoCount 0,
	// and every one of the 75 slots cleared (item 0 of kind None, not
	// IsAlt, no factory, unknown_10 0, FlashEndFrame 0) with its progress
	// at 0, its timer started this frame with nothing left and no rate
	// (HasChanged and Step are not touched). SidebarClass's Init_Clear
	// (0x6A5030) calls it on each strip. Named by behavior.
	void Init_Clear();

	// (?) The strip becomes tab `index` (Index) and lays out its cameo
	// buttons (SelectClass::Buttons, 60 a strip from index * 60): two
	// a row, for as many rows as the strip shows (VisibleCameoSlots' rows),
	// each button id 0xCA, 60 by 48, at the tab's corner (the map
	// object's Tabs[index].Location) plus CameoColumnSpacing a column and
	// one pixel plus CameoRowSpacing a row, showing slot row * 2 + column
	// of this strip. SidebarClass's Init_IO (0x6A5310) calls it. Named by
	// behavior.
	void Init_IO(int index);

	// (?) Takes the strip's 60 cameo buttons off the map's button list
	// (GScreenClass::RemoveButton, 0x4F4450). Named by behavior.
	void RemoveButtons();

	// (?) Puts the strip's first VisibleCameoSlots() cameo buttons
	// (SelectClass::Buttons from Index * 60) on the map's button list
	// (GScreenClass::AddButton), each taken out of whatever list it was
	// in first (LinkClass::Zap); SidebarClass::CameosChanged set. Named by
	// behavior.
	void AddButtons();

	// (?) AllowedToDraw set, then AddButtons' work in line. Nothing in
	// the executable calls it. Named by behavior.
	void Activate();

	// (?) AllowedToDraw cleared, then RemoveButtons' work in line.
	// Nothing in the executable calls it. Named by behavior.
	void Deactivate();

	// (?) AddCameo for a cameo not listed yet: false (nothing done) when
	// the strip lists more than 75 cameos (75 itself goes on) or already
	// lists that kind and index; otherwise "EVA_NewConstructionOptions"
	// is said (VoxClass::Play) unless a scenario is being set up
	// (ScenarioInit) or the kind is Special, the cameo added, NeedsRedraw
	// and SidebarClass::CameosChanged set, and true answered. Nothing in
	// the executable calls it. Named by behavior.
	bool AddUnique(AbstractType kind, int index);

	// (?) Drops the cameos the player can no longer build (nothing in
	// Armageddon mode or for an empty strip): a techno type is kept while
	// its FindFactory (slot 37: occupied factories allowed, unpowered
	// ones too, the player's) finds a factory whose owner can build it
	// (HouseClass::CanBuild, limits counted, not Unbuildable); a
	// superweapon (no techno type) while the player has it (Supers,
	// IsPresent). A dropped cameo with a factory queues an Abandon event
	// for the player (a building or its type also clears the placement:
	// CurrentBuilding, its type and owner -1, SetActiveFoundation of
	// none); a techno type the player has a primary factory for (kind
	// from slot 11, its Naval, category 0) queues an AbandonAll event.
	// The rest move up a slot; the freed last slot is emptied (its
	// stage's HasChanged and Step kept), NeedsRedraw is set. Then: if the
	// strip shown as tab Index has cameos, the scroll buttons are
	// updated; else its tab button is disabled and the first tab with
	// cameos is shown instead when it is another than the active one
	// (old tab button off, its strip hidden and its buttons off the list,
	// the new one's on, AddButtons, scroll buttons, CameosChanged); with
	// no tab left the scroll buttons are updated and, with the animation
	// shape (unknown_B0B478), the animation runs backwards from its frame
	// count. When anything was dropped, the scroll position follows the
	// first cameo that showed before and is still listed (its row moved
	// by half the slots it moved, toward zero, kept within 0 and half of
	// the cameos past one screen), or goes to the top; CameosChanged set.
	// Whether anything was dropped. Named by behavior.
	bool Recalc();

	// (?) One update of the strip (SidebarClass::Update calls it for each
	// of the four; `key` and `mouse` are not read): the scroll slide (a
	// row per pending step of unknown_48: up at once with TopRowIndex less
	// one and unknown_4C growing by unknown_B0B514 to CameoRowSpacing,
	// down with unknown_4C shrinking from CameoRowSpacing to 0 and then
	// TopRowIndex one more; the pending steps dropped when the strip
	// cannot go that way), the strip's own stage (while unknown_40 is
	// not -1: Progress steps to 7, then stops), the tab's flashing (tabs 0
	// and 1: StartFlashing(10, ...) on its tab button while a superweapon
	// of the player's should flash or a factory holds a finished
	// building, else StopFlashing), with unknown_3D the finished
	// factories (a unit, aircraft or infantry is placed by a Place event
	// for the zero cell and the cameo's unknown_10 cleared; a building
	// says "EVA_ConstructionComplete" and becomes the tab's object
	// (0x734250)), the progress of every cameo being built (unknown_10 1:
	// stopped while its factory has no rate, is suspended or on hold;
	// otherwise stepping to 0x34), and, while the strip is drawn for the
	// observer, the observer's rows refreshed (ladder records once after
	// Init_IO, then the kills, the owned count, the credits and the
	// colour). True when anything shown changed; then the sidebar, the
	// active strip and this strip are marked for a redraw (RedrawSidebar
	// twice), with SidebarBackgroundNeedsRedraw and ActiveStripChanged.
	// Named by behavior (YRpp has no StripClass member here).
	bool AI(int const & key, Point2D const & mouse);

	// (YRpp: CCToolTip::HideName, 0x884B8C) Whether cameo tips leave the
	// name out; Draw then writes it under the cameo (DrawCameoName).
	// Nothing in the executable sets it but a saved game's map object: it
	// is the map object's HideObjectNameInTooltip (+0x53A4) by its
	// address, one byte.
	static bool & HideName;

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

// The sidebar layer of the map object (YRpp SidebarClass.h): the layer
// above PowerClass, below TabClass. Only the fields the converted
// functions touch are declared, at their original offsets as
// documentation. Its redraw requests go to MapClass::Instance (GScreenClass
// slot 14, 0x4F42F0), the one map object.
class SidebarClass : public PowerClass
{
public:
	// The sidebar layer made (0x6A4E60): the power layer's constructor
	// first; the four strips' members (each one's progress stage started:
	// value 0, unchanged, the timer started this frame with nothing left,
	// rate 0, step 1; its 75 cameos built by BuildType's constructor);
	// the active tab 0, the frame at +0x53A0 0, the name tips and the
	// sidebar off, SidebarNeedsRedraw set, unknown_bool_53A8,
	// unknown_bool_5514 and unknown_bool_5515 cleared; then each strip
	// built again in place by StripClass's constructor (0x6A80A0,
	// StripClass::Construct). The words it does not store keep what the
	// memory held (0 for the one map object). TabClass's constructor
	// (0x6CFE20) runs it.
	SidebarClass();

	// The layer taken down: its deleting form (0x6AC7F0, slot 4 of the
	// vtable 0x7F3058) destroys the strips' cameos (Runtime::DestroyArray
	// with BuildType's empty destructor 0x40D260, the last strip first),
	// runs the radar layer's destructor (0x652C00) and frees the object
	// for bit 0 of its flag.
	~SidebarClass();

	// Asks for tab `tab` to be drawn again when it is the one showing: the
	// sidebar and the tab's strip are flagged and a redraw requested
	// (mode 0). Nothing for another tab.
	void RepaintSidebar(int tab);

	// (?) RepaintSidebar, and the frame at +0x53A0 is moved on to two
	// frames from now unless it is later already. Named by behavior
	// (BuildingClass slot 311 calls it).
	void RepaintSidebarSoon(int tab);

	// (?) RepaintSidebarSoon for the tab showing, without the test: the
	// sidebar and the active strip flagged, a redraw requested (mode 0),
	// the frame at +0x53A0 moved on to two frames from now unless later
	// already. Nothing in the executable calls it. Named by behavior.
	void RepaintActiveSoon();

	// (?) Each of the four strips rechecks its cameos (StripClass::Recalc);
	// when the active one dropped any, its strip and the sidebar are
	// flagged and a redraw requested (slot 14, mode 0). HouseClass::Update
	// calls it. Named by behavior.
	void Recalc();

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

	// (?) The cameo of an object of kind `kind` and type index `index`
	// forgets `factory`: StripClass::AbandonFactory on the strip of the
	// tab the kind belongs in (GetObjectTabIdx's rule, inlined), whose
	// answer is returned. A kind of no tab works on the memory before the
	// first strip (see FIX AbandonCameoNoTab, which answers false). Named
	// by behavior; HouseClass::AbandonProduction calls it for the player.
	bool AbandonCameo(AbstractType kind, int index, FactoryClass * factory);

	// (YRpp: AddCameo) Adds a cameo of kind `kind` and type index `index`
	// to the tab it belongs in (GetObjectTabIdx's rule, inlined). False,
	// with nothing done, in Armageddon mode, for a kind of no tab, a tab
	// with more than 75 cameos or a cameo already listed. Otherwise: EVA
	// announces new construction options outside scenario start (and not
	// for a SuperWeapon kind), the strip takes the cameo (StripClass::
	// AddCameo) and is flagged, the tab button is enabled, the scroll
	// buttons updated when that tab shows, the map object's slot 54
	// (TabClass::Activate) is called with 1, and when no tab had cameos
	// before, the first tab that has one now is switched to (as SetTab
	// does). The sidebar is flagged and a redraw requested (mode 0).
	bool AddCameo(AbstractType kind, int index);

	// (YRpp: SetTab) Shows tab `tab`: nothing when it shows already.
	// Otherwise the old tab's button is turned off, its strip stops
	// drawing and its 60 select buttons leave the map's button list; the
	// new tab's button is turned on, its strip draws and its first
	// VisibleCameoSlots() select buttons are put on the list (each taken
	// out of whatever list it was in first); the scroll buttons are
	// updated and the sidebar background flagged. YRpp says it answers
	// an int; the register holds nothing meant (void here).
	void SetTab(int tab);

	// (?) 0x6A6220: unknown_bool_5515 set (`mode` 1), cleared (any other
	// mode) or flipped (-1); a change requests a sidebar redraw (slot 14,
	// mode 0) and sets SidebarNeedsRedraw, and when the flag ends clear
	// the cursor goes back to the default (slot 18, 0, false). The old
	// flag. No caller in the executable. Named by behavior.
	bool Toggle_unknown_5515(int mode);

	// (?) 0x6A6290: the same for unknown_bool_5514. No caller in the
	// executable. Named by behavior.
	bool Toggle_unknown_5514(int mode);

	// (?) 0x6A67A0: tab `tab` gained cameos (as AddCameo has it in line):
	// with no tab holding any, a sidebar animation (unknown_B0B478) starts
	// up (unknown_5398 1, unknown_5394 0); the tab's button enabled (when
	// it is not); the scroll buttons updated when it is the tab showing.
	// No caller in the executable. Named by behavior.
	void Tab_Gained_Cameos(int tab);

	// (?) 0x6A6820: tab `tab` may have lost its cameos: when it still
	// lists some, only the scroll buttons are updated. Otherwise its
	// button is disabled (GadgetClass::Disable, unchecked) and the first
	// tab with cameos is shown instead (SetTab in line without its
	// equality test, nothing when it is the one showing); with none left
	// the scroll buttons are updated and a sidebar animation
	// (unknown_B0B478) runs down from its last frame (unknown_5398 -1,
	// unknown_5394 its frame count). No caller in the executable. Named by
	// behavior.
	void Tab_Lost_Cameos(int tab);

	// (?) 0x6A74A0: the second half of SetTab: `tab` becomes
	// ActiveTabIndex (unchecked), its button turned on, its strip allowed
	// to draw and its visible cameo buttons put on the button list (each
	// unlinked first); CameosChanged set and the scroll buttons updated.
	// SidebarBackgroundNeedsRedraw is not set. No caller in the
	// executable. Named by behavior.
	void Show_Tab(int tab);

	// (?) 0x6A76F0: tab `tab`'s button flashes every 10 frames
	// (StartFlashing: delay 10, the frames to the next tenth as the first
	// delay, the flashed shape first when the next tenth is even);
	// CameosChanged set and a sidebar redraw requested (mode 0). Does not
	// read the object. No caller in the executable. Named by behavior.
	static void Flash_Tab(int tab);

	// (?) 0x6A7760: tab `tab`'s button stops flashing (StopFlashing). Does
	// not read the object. No caller in the executable. Named by behavior.
	static void Stop_Flash_Tab(int tab);

	// (?) 0x6A8080: `column` times CameoColumnSpacing (a __fastcall). No
	// caller in the executable. Named by behavior.
	static int Column_Offset(int column);

	// (?) 0x6A8090: `row` times CameoRowSpacing, plus 1 (a __fastcall). No
	// caller in the executable. Named by behavior.
	static int Row_Offset(int row);

	// (?) 0x6ABD10: the first tab whose strip lists cameos, -1 for none.
	// No caller in the executable (the sidebar has it in line). Named by
	// behavior.
	int First_Tab_With_Cameos() const;

	// (?) 0x6AC3E0: VisibleCameoSlots without its doubling: the 50-pixel
	// rows a strip shows. Does not read the object. No caller in the
	// executable. Named by behavior.
	static int Visible_Rows();

	// (?) Enables both scroll buttons when the showing tab lists more
	// cameos than VisibleCameoSlots() (for the observer: when four times
	// the word at 0x884CF8 is more), disables them otherwise. Named by
	// behavior.
	void UpdateScrollButtons();

	// (YRpp: Scroll) Scrolls the strip of tab `tab` (-1: the one showing)
	// one row up or down: its pending scroll count (+0x48) moves by one
	// and a redraw is requested (mode 0). False, with nothing done, while
	// a dialog is open (Unsorted::WSDialogCount), upward when the strip
	// is at its top row, and downward when the rows below are empty: for
	// the observer when half the visible rows plus the top row reach
	// ObserverRowCount, otherwise when twice the top row plus the visible
	// rows reach CameoCount.
	bool Scroll(bool up, int tab);

	// (?) Scroll by a page: as Scroll, with the pending scroll count
	// (+0x48) moved by the visible rows (by 1 for the observer) and no
	// check for an open dialog; downward the rows below are judged as in
	// Scroll (the observer's half rows included). No caller in the
	// executable. Named by behavior.
	bool ScrollPage(bool up, int tab);

	// (?) How many cameos a strip shows: two per 50-pixel row of the
	// sidebar below the part at the top (StripTop, and 0x12 or, for the
	// Allied player side, 0x1A pixels more) less 7. Does not read the
	// object. Named by behavior.
	static int VisibleCameoSlots();

	// (?) Makes the cameo of `type` flash for `frames` frames: the type's
	// index in its class's array (infantry, units, aircraft, buildings,
	// in that order; nothing for a type in none of them) picks the first
	// of the tab's 75 slots with that ItemIndex (the kind is not
	// compared; empty slots past CameoCount are searched too). The frame
	// at +0x53A0 is set to one past the flash's end even when no slot
	// matches; nothing at all for a kind of no tab. Named by behavior.
	void FlashCameo(TechnoTypeClass * type, int frames);

	// SidebarClass's entry of slot 54 (+0xD8) of the map object's vtable
	// (YRpp: SidebarClass::Activate), which TabClass's override calls
	// first: shows (1), hides (0) or flips (-1) the sidebar
	// (IsSidebarActive), and whether that changed it. While a recording
	// plays back (Unsorted::RecordingFlag 2) in a session other than the
	// campaign and mode 5, nothing is done and the old state is answered
	// (a quirk: not whether anything changed). When the state changed,
	// the radar's two buttons follow it (RadarClass::ListButtons) and:
	// Shown: the layout is made (InitGUI) and the sidebar flagged; the
	// buttons 0xB07DF8, the repair toggle, the four tabs (each released),
	// the scroll buttons 0xB0B328 and 0xB0B408, the background gadget
	// (SBGadgetClass) and the radar's (RTacticalClass) are put on the
	// list, each taken out of whatever list it was in first; every strip
	// goes to its top row, the tab buttons of strips with cameos are
	// enabled, the showing tab's button turned on and its strip drawn,
	// and its first VisibleCameoSlots() select buttons listed;
	// CameosChanged, the scroll buttons updated. Hidden: 0x5BF450 first
	// (another range's), then the same buttons, the showing strip's 60
	// select buttons and the radar's gadget leave the list. Either way the
	// sidebar is redrawn (mode 2).
	bool Activate(int control);

	// Slot 5 (+0x14; YRpp GScreenClass::One_Time) as SidebarClass has it
	// (TabClass's and ScrollClass's entry 0x6D0260 jumps here): the power
	// layer's first (PowerClass::One_Time), then DARKEN.SHP taken from the
	// mix files (MixFileClass::Retrieve, not as a block of its own) into
	// FileSystem::DARKEN_SHP. Quirk kept: four times over.
	void One_Time();

	// Slot 7 (+0x1C; YRpp GScreenClass::Init_Clear) as SidebarClass and
	// the layers above have it: the power layer's first
	// (PowerClass::Init_Clear); SidebarNeedsRedraw set, the bytes at
	// +0x5515 and +0x5514 cleared, each of the four strips emptied
	// (StripClass::Init_Clear), ActiveTabIndex and unknown_53A0 0, then
	// the sidebar hidden through the map object's slot 54 (Activate(0),
	// TabClass's). MouseClass::Init_Clear calls it.
	void Init_Clear();

	// Slot 50 (+0xC8; YRpp DisposeOfArt) as SidebarClass has it: the power
	// layer's first; then the shapes Init_For_House loaded freed where
	// they are blocks of their own (ArtOwned, ObserverShapeOwned; each
	// flag cleared). Quirk kept: the pointers are not cleared, so they
	// dangle after a free; and the observer's shapes go in the order 0 to
	// 3, 5 to 13, 4, 14. Then the sell and repair buttons, the four tab
	// buttons and the two scroll buttons give up their shapes
	// (ShapeButtonClass::ClearShape). The three shapes at 0xB0B478 to
	// 0xB0B480 are freed by their flags too, though nothing loads them.
	void DisposeOfArt();

	// Slot 53 (+0xD4; YRpp Init_For_House) as SidebarClass has it: the
	// power layer's first (PowerClass::Init_For_House); then the sidebar's
	// drawer (FileSystem::SIDEBAR_PAL) is made anew (the old one
	// destroyed) from a copy of SIDEBAR.PAL's palette (OwnerDraw's,
	// 0x72F4A0) over the primary surface (ConvertClass with the copy as
	// both palettes, 1, false); GCLOCK2.SHP read whole
	// (FileSystem::LoadWholeFileEx) into FileSystem::GCLOCK2_SHP; the sell
	// button (SELL.SHP), the repair toggle (REPAIR.SHP), the four tabs
	// (TAB00.SHP to TAB03.SHP) and the scroll buttons (R-DN.SHP, R-UP.SHP)
	// each shown with its shape (ShapeButtonClass::SetShape, then
	// SetLoadedStatus with whether the block is its own) and drawn through
	// the new drawer; SIDE1.SHP to SIDE3.SHP into GDIShapes and ADDON.SHP
	// into unknown_B0B474; the observer's drawer (FileSystem::OBSERVER_PAL)
	// made anew in the same way from OBSERVER.PAL's palette (0x72F4E0);
	// and the observer's fifteen shapes. Each file's ownership goes to its
	// flag (ArtOwned, ObserverShapeOwned). TabClass::Load_Command_Bar
	// calls it.
	void Init_For_House();

	// (?) Whether the shapes Init_For_House loads are blocks of their own
	// (freed by DisposeOfArt): GDIShapes[0..2], unknown_B0B474,
	// unknown_B0B478, unknown_B0B47C, unknown_B0B480 and
	// FileSystem::GCLOCK2_SHP, in that order; and ObserverShapes'.
	// Named by behavior.
	static bool ArtOwned[8];             // 0xB0B488
	static bool ObserverShapeOwned[15];  // 0xB0B4CC

	// Slot 34 (+0x88) of the map object's vtable (YRpp DisplayClass::
	// InitGUI, SidebarClass's override): lays the sidebar out. The power
	// layer's InitGUI first (PowerClass, then RadarClass and DisplayClass
	// below it), the sidebar's place (PlaceSidebar(false)), the three
	// SIDEGDI shapes loaded once (when the first is null). Then the
	// gadgets: the background (SBGadgetClass) at 16 pixels into the
	// sidebar on the view's top, then moved to the radar gadget's bottom
	// (left of the view, or right of it with the sidebar on the right)
	// and sized to the sidebar surface below that; the repair toggle at
	// (RepairButtonX, RepairButtonY), the sell button SellButtonOffset to
	// its right, the four tabs TabButtonSpacing apart from (TabButtonX,
	// TabButtonY), the two scroll buttons ScrollButtonSpacing apart from
	// (ScrollButtonX, ScrollButtonY), each told to redraw (GadgetClass's
	// MarkRedraw, called directly) and drawn on the sidebar surface (the
	// draw position's X the sidebar's negated X); then the select buttons
	// of every strip's visible rows (two a row, CameoColumnSpacing and
	// CameoRowSpacing apart from CameoX and one below StripTop; through
	// slots 25 and 18). With a tool tip manager: the tabs' tips (ids 203
	// to 206, the text asked for), the 60 cameo tips (1000 on) removed
	// and those of the first strip's visible slots added (their last byte
	// set), the sell ("TXT_SELL_MODE", 102) and repair ("TXT_REPAIR_MODE",
	// 101) tips and the scroll buttons' (200 for 0xB0B408, 201 for
	// 0xB0B328).
	void InitGUI();

	// Slot 8 (+0x20) of the map object's vtable (YRpp: GScreenClass::
	// Init_IO), the sidebar layer's override; TabClass::Init_IO calls it
	// first. The radar layer's (RadarClass::Init_IO, PowerClass's entry),
	// the side's layout (SetSideLayout) and the sidebar's place
	// (PlaceSidebar(false)); nothing more in Armageddon mode. Then the
	// buttons are made ready, each drawn on the sidebar surface (draw
	// position -480, 0; SIDEBAR_PAL), off, and its flash stopped
	// (ShapeButtonClass::StopFlashing): the repair toggle (0x65) at
	// (RepairButtonX, RepairButtonY) and the sell button (0x66)
	// SellButtonOffset to its right, both sticky toggles that flash; the
	// four tabs (0xCB to 0xCE) TabButtonSpacing apart from (TabButtonX,
	// TabButtonY), sticky, of toggle type 2, flashing and disabled; the
	// scroll buttons (0xC9 down, 0xC8 up), sticky with flags 0x55. Each
	// strip is placed at (CameoX, StripTop), 0x3C wide and StripHeight
	// high, and readied (StripClass::Init_IO). The layout is made
	// (InitGUI, slot 34) and the sidebar placed beside the view
	// (PlaceSidebar(true)); a shown sidebar is hidden and shown again
	// (slot 54, TabClass::Activate, with 0 then 1). In a LAN or internet
	// game (SessionClass GameMode 3 or 4) the diplomacy table is filled
	// with the human players (see DiplomacyHouses); in any case
	// DiplomacyNumHouses starts at 0 and unknown_550C is cleared.
	void Init_IO();

	// (?) The sidebar's layout for the player's side (ScenarioClass::
	// PlayerSideIndex): the repair toggle's row 8 pixels below the
	// sidebar's top (7 for the other sides), the tabs' row 31 (32)
	// pixels below that and StripTop 30 below the tabs; the sell button
	// 0x40 (0x34) right of the repair toggle, the tabs 0x1D (0x20) and
	// the cameo columns 0x3F (0x40) apart. A static (no object is read).
	// Named by behavior.
	static void SetSideLayout();

	// (?) Places the sidebar: with `fromScreen`, beside the view the
	// options' screen size makes (TacticalClass::ScreenViewBounds), else
	// beside DSurface::ViewBounds when the sidebar is on the right
	// (GameOptionsClass::SidebarMode), else where it is: X right of the
	// view, Y 0x9E, 168 wide and down to the view's bottom plus the
	// bottom strip (32), less its Y. Then from SidebarBounds (and the
	// side): CameoRowSpacing 50, StripHeight (the visible rows, as
	// VisibleCameoSlots counts them, times 50), the scroll buttons' row 7
	// below the strip and their spacing (0x2E, 0x2D for the other sides),
	// unknown_B0B514 50, and the columns of the cameos (0x16), the scroll
	// buttons (0x27), the repair toggle (0x14; 0x21 for the other sides)
	// and the tabs (0x1A; 0x14). Does not read the object. Named by
	// behavior.
	void PlaceSidebar(bool fromScreen);

	// (?) The layout SetSideLayout and PlaceSidebar make (pixels on the
	// screen). Named by behavior.
	static int RepairButtonX;       // 0xB0B4DC
	static int RepairButtonY;       // 0xB0B4E0
	static int SellButtonOffset;    // 0xB0B4E4  from the repair toggle's X
	static int TabButtonX;          // 0xB0B4E8
	static int TabButtonY;          // 0xB0B4EC
	static int TabButtonSpacing;    // 0xB0B4F0
	static int CameoX;              // 0xB0B4F4
	static int CameoColumnSpacing;  // 0xB0B4FC
	static int CameoRowSpacing;     // 0xB0B500
	static int StripHeight;         // 0xB0B504  the visible rows' height
	static int ScrollButtonX;       // 0xB0B508
	static int ScrollButtonY;       // 0xB0B50C
	static int ScrollButtonSpacing; // 0xB0B510
	static int unknown_B0B514;      // 0xB0B514  set to 50

	// (?) SIDEGDI1.SHP to SIDEGDI3.SHP (MixFileClass::Retrieve), loaded by
	// InitGUI; Init_For_House reads SIDE1.SHP to SIDE3.SHP into them
	// (ArtOwned[0..2]). Named by behavior.
	static void * GDIShapes[3]; // 0xB0B468

	// The map's tip for gadget `id` as SidebarClass has it (slot 33, +0x84;
	// YRpp DisplayClass::GetToolTip; the entry TabClass, ScrollClass and
	// MouseClass reach through 0x6D1800). The power layer's answer
	// (PowerClass::GetToolTip) when it has one. Otherwise: 200 and 201 the
	// scroll buttons' "Tip:ScrollUp" / "Tip:ScrollDown", 203 to 206 the tab
	// buttons' "Tip:Tab1" to "Tip:Tab4", each followed by a line with
	// "Tip:Disabled" in brackets (in DisabledTipBuffer) when its button is
	// disabled; from 1000 on the cameo slots the strip of the showing tab
	// shows (VisibleCameoSlots(), inlined): StripClass::GetTip with
	// `id` - 1000. Null for anything else. The ids are compared as signed.
	WideChar const * GetToolTip(unsigned id);

	// (YRpp: TooltipBuffer) The cameo tip StripClass::GetTip formats, 0x42
	// characters.
	static WideChar TooltipBuffer[0x42]; // 0xB07BC4

	// (?) The disabled button's tip GetToolTip formats (0x100 characters
	// up to the next variable). Named by behavior.
	static WideChar DisabledTipBuffer[0x100]; // 0xB079B0

	// The four tab buttons (YRpp: TabButtons).
	static ShapeButtonClass TabButtons[4]; // 0xB07C48

	// (?) The height of the sidebar above the strips, in pixels. Named by
	// behavior.
	static int StripTop; // 0xB0B4F8

	// (?) What the observer's scroll buttons compare: four cameos per
	// unit. The map object's DiplomacyNumHouses (0x884CF8 is its +0x5510):
	// bound to TabClass::Instance's. Named by behavior.
	static int & ObserverRowCount; // 0x884CF8

	// (?) The observer's table, one row a player (eight rows): the house,
	// its kills, units and credits, the colour scheme its texts are
	// printed in and its rank (shown in internet games). They are the map
	// object's diplomacy rows by their addresses (0x884B94 is its
	// +0x53AC): bound to TabClass::Instance's DiplomacyHouses,
	// DiplomacyKills, DiplomacyOwned, DiplomacyPowerDrain, DiplomacyColors
	// and unknown_544C. Init_IO and StripClass::AI fill them;
	// StripClass::Draw shows them to the observer. Named by behavior.
	static HouseClass * (&ObserverHouses)[8];  // 0x884B94
	static int (&ObserverKills)[8];            // 0x884BB4
	static int (&ObserverUnits)[8];            // 0x884BD4
	static int (&ObserverCredits)[8];          // 0x884BF4
	static ColorScheme * (&ObserverColors)[8]; // 0x884C14
	static int (&ObserverRanks)[8];            // 0x884C34

	// (?) The observer's pictures, which Init_For_House (0x6A5840) loads
	// (ObserverShapeOwned): the backgrounds of the three sides (OBSALLI,
	// OBSSOVI, OBSYURI: 0 to 2), the flags of the random and the observer
	// countries (RANI and OBSI: 3 and 4, for countries -2 and -3) and of
	// the ten countries 0 to 9 (USAI, JAPI, FRAI, GERI, GBRI, DJBI, ARBI,
	// LATI, RUSI, YRII: 5 to 14). Named by behavior.
	static SHPStruct * ObserverShapes[15]; // 0xB0B490

	// (?) The player's name StripClass::Draw copies for an observer's row
	// (0x80 characters up to the next variable). Named by behavior.
	static WideChar ObserverName[0x80]; // 0xB078B0

	// (?) The piece drawn under SIDEGDI3 (GDIShapes[2]) when the sidebar's
	// background is redrawn; ADDON.SHP, loaded with GDIShapes by
	// Init_For_House (ArtOwned[3]). Named by behavior.
	static void * unknown_B0B474; // 0xB0B474

	// Read by AddCameo when no tab has cameos (+0x5394/+0x5398 are set);
	// with 0xB0B47C and 0xB0B480 the three shapes Draw puts over the
	// strips (frame unknown_5394) while unknown_5398 is set. Nothing in
	// the converted code loads them (DisposeOfArt frees them by ArtOwned[4..6]).
	static void * unknown_B0B478; // 0xB0B478
	static void * unknown_B0B47C; // 0xB0B47C
	static void * unknown_B0B480; // 0xB0B480

	// (?) Set when a strip's cameos changed or the mouse entered or left
	// a select button. Named by behavior. The map object's
	// SidebarBackgroundNeedsRedraw (+0x53A7) by its address, one byte.
	static bool & CameosChanged; // 0x884B8F

	// (?) Set when the showing strip changed or the mouse entered or left
	// a select button. Named by behavior.
	static bool ActiveStripChanged; // 0xB0B518

	// Puts the sidebar surface (DSurface::Sidebar) on the screen (YRpp:
	// BlitSidebar). Nothing (ActiveStripChanged cleared) unless the sidebar
	// is active, the game active and the scenario started. The game
	// window's client corner, on the screen (GetClientRect, ClientToScreen;
	// moved right by the view's width with the sidebar on the right), is
	// where the sidebar surface's corner goes. Without `full` or a pending
	// ActiveStripChanged, and with the radar's redrawn rectangle
	// (unknown_rect_120C) equal to the empty one at 0xB07DC8, only the top
	// 16 rows go, and only while unknown_bool_53A8 is set (it is
	// cleared). Otherwise the mouse is drawn into the sidebar surface
	// (WWMouseClass slot 15) and: with the radar rectangle empty and not
	// `full`, the top 16 rows when unknown_bool_53A8 is set (cleared) and
	// the rows from SidebarBounds.Y down (SidebarBounds.Height of them
	// from the source; the surface's height less that offset on the
	// screen); else, while ActiveStripChanged is clear, the radar's
	// rectangle alone; else the whole surface. Each copy is slot 2 of the
	// primary surface (DSurface::Primary) with false, true. After any
	// copy MapClass::SidebarCursorPending is set; ActiveStripChanged is
	// cleared in every case.
	void BlitSidebar(bool full);

	// Slot 16 (+0x40; YRpp GScreenClass::Draw) as SidebarClass has it:
	// the sidebar drawn on the sidebar surface (DSurface::Sidebar, which is
	// DSurface::Temp while it runs) and put on the screen. The radar's
	// redrawn rectangle (RadarClass unknown_rect_120C) is first reset to
	// the empty one at 0xB07DC8. `full` also holds with SidebarNeedsRedraw
	// or SidebarBackgroundNeedsRedraw. While the sidebar is active, `full`
	// and outside Armageddon mode (0xA8ED6B): with
	// SidebarBackgroundNeedsRedraw the background (SIDEGDI1 at the
	// sidebar's top, SIDEGDI2 repeated down from StripTop while the row
	// count ((SidebarBounds.Height - StripTop - 0x1A for the Allied side,
	// 0x12 otherwise, + SidebarBounds.Y - 7) / 50) is not reached, then
	// SIDEGDI3 and unknown_B0B474 under it), every piece through
	// FileSystem::SIDEBAR_PAL cut to the surface; then the sell and repair
	// buttons, the four tabs (forced) and the scroll buttons draw
	// themselves (ShapeButtonClass::Draw, forced only when the background
	// was drawn); with unknown_5398 the three shapes from unknown_B0B478
	// (frame unknown_5394, at StripTop); ActiveStripChanged is set. In any
	// case the showing strip draws itself (StripClass::Draw with
	// SidebarBackgroundNeedsRedraw), the power layer (PowerClass::Draw,
	// `full` or the background drawn), every one of those buttons drawn
	// since (IsDrawn, cleared) sets ActiveStripChanged, the game's tool
	// tip draws on the sidebar (ToolTipManager slot 3), and BlitSidebar
	// puts it on the screen (with ActiveStripChanged or
	// SidebarBackgroundNeedsRedraw). Both redraw requests are cleared.
	void Draw(bool full);

	// Slot 10 (+0x28; YRpp GScreenClass::Update) as SidebarClass has it:
	// outside Armageddon mode the sidebar shown (slot 54, Activate(1))
	// and each strip updated (StripClass::AI) with the mouse in the
	// sidebar's frame. While the sidebar is active: the animation over the
	// strips steps (unknown_5398 1 up to unknown_B0B478's frames, -1 down
	// to 0, then stops); unknown_bool_5514 takes whether the player has
	// buildings (a change redraws, and losing them resets the cursor); the
	// released buttons act: sell 0x8066 and repair 0x8065 (the main button
	// sound, SetSellMode / SetRepairMode -1), the tabs 0x80CB..0x80CE
	// (another tab: its button on, the old one off, the cameo buttons of
	// the old strip off the list and of the new one on, the scroll
	// buttons updated; the tab sound either way), the scroll buttons'
	// ids (with 0x8000, Shift ignored: a page, or one row for the
	// observer, added to the strip's unknown_48 with the tab sound while
	// it can go that way, else the scold sound); the tab buttons' AI, a
	// flash redrawing the sidebar. Then the sell and repair buttons are
	// turned off when the display's modes are, and the power layer's
	// update follows (PowerClass::Update).
	void Update(int const & key, Point2D const & mouse);

	// Slots 30 and 31 (+0x78, +0x7C; YRpp Load / Save) as SidebarClass has
	// them: the radar layer's Load (0x6568A0) and Save (0x656AC0), called
	// directly (PowerClass has none of its own), their answers passed on.
	long Load(IStream * stream);
	long Save(IStream * stream);

	// The loading constructor's SidebarClass part (0x6A4F20, YRpp
	// SidebarClass(NoInitClass)), run over the object a saved image was
	// read into (MouseClass::Load): DisplayClass's (ConstructNoInit), the
	// radar's three redraw lists and the 22 FoundationTypePixels vectors
	// made anew empty (what RadarClass::Load read into them is dropped),
	// the radar's step timer (unknown_timer_1500) started on the system
	// clock with nothing left, its sound handle made anew (the last word
	// kept), the power bar's step timer (unknown_timer_1520) started on
	// the system clock with nothing left; each strip's progress stage
	// restarted this frame (value 0, unchanged, rate 0, step 1; the
	// clock word kept) and its 75 cameos' stages too (BuildType::
	// Construct). Nothing else: the image's words stay.
	void ConstructNoInit();

	// (?) What the option setter (GameOptionsClass::Set, 0x5FB160) and
	// 0x5FA620 hand the SidebarCameoText option to, on the map object:
	// nothing (a bare `ret 4`). Named after that argument.
	void SetCameoTextShown(bool shown);

	StripClass Tabs[4];                         // +0x1544
	int unknown_5394 = 0;                       // +0x5394  the animation's frame
	int unknown_5398 = 0;                       // +0x5398  the animation's way: 1, -1 or 0
	int ActiveTabIndex = 0;                     // +0x539C
	int unknown_53A0 = 0;                       // +0x53A0  a frame number (?): see RepaintSidebarSoon
	bool HideObjectNameInTooltip = false;       // +0x53A4
	bool IsSidebarActive = false;               // +0x53A5
	bool SidebarNeedsRedraw = false;            // +0x53A6
	bool SidebarBackgroundNeedsRedraw = false;  // +0x53A7
	bool unknown_bool_53A8 = false;             // +0x53A8

	// The diplomacy table (YRpp: "Information for the Diplomacy menu"),
	// one row a player, which Init_IO fills in a LAN or internet game:
	// rows for the houses of human players that are not the observer
	// and whose country is not MultiplayPassive, in HouseClass::Array's
	// order, up to eight. A row: the house, its kills (the sums of
	// KilledUnitsOfHouses and KilledBuildingsOfHouses), what it owns
	// (aircraft, infantry, buildings and units), its credits
	// (IHouse::Available_Money, 0 when negative; YRpp calls the row
	// DiplomacyPowerDrain), the colour scheme (Grey for a defeated house,
	// its own scheme otherwise) and, in an internet game, six words of its
	// ladder record (WOL::FindLadder): rung, points, wins, losses,
	// disconnects and win streak (zero otherwise or without a record).
	HouseClass * DiplomacyHouses[8] = {};       // +0x53AC
	int DiplomacyKills[8] = {};                 // +0x53CC
	int DiplomacyOwned[8] = {};                 // +0x53EC
	int DiplomacyPowerDrain[8] = {};            // +0x540C  the credits (see above)
	ColorScheme * DiplomacyColors[8] = {};      // +0x542C
	int unknown_544C[8] = {};                   // +0x544C  ladder rung (signed: Draw shows none below 1)
	unsigned unknown_546C[8] = {};              // +0x546C  ladder points
	unsigned unknown_548C[8] = {};              // +0x548C  ladder wins
	unsigned unknown_54AC[8] = {};              // +0x54AC  ladder losses
	unsigned unknown_54CC[8] = {};              // +0x54CC  ladder disconnects
	unsigned unknown_54EC[8] = {};              // +0x54EC  ladder win streak
	unsigned char unknown_550C = 0;             // +0x550C  cleared by Init_IO
	int DiplomacyNumHouses = 0;                 // +0x5510  rows filled
	bool unknown_bool_5514 = false;             // +0x5514  YRpp's name; cleared by Init_Clear
	bool unknown_bool_5515 = false;             // +0x5515  YRpp's name; cleared by Init_Clear
};

namespace Unsorted {

// (YRpp: WSDialogCount) How many of the game's modal dialogs are open;
// the sidebar does not scroll while one is. Declared here until the
// dialog code has a header (MERGE).
extern int WSDialogCount; // 0xA8ED8C

} // namespace Unsorted

// The credits counter on the tab bar (YRpp MouseClass.h: TabDataClass;
// Credits.CPP in the executable's paths): the money shown and how it
// moves toward the player's. 0x10 bytes, TabClass's +0x551C.
struct TabDataClass
{
	// (?) Everything zero (0x4A2350). Named by behavior.
	void Clear();

	// (?) The counter drawn on the sidebar surface, only with `full` or
	// NeedsRedraw: the tab bar's background first (TabClass::
	// DrawBarBackground), then the text at half the sidebar surface's
	// width (toward zero) and 2 down, cut to the surface, in the bar's
	// text colour (TabClass::unknown_B0FA1C packed by
	// Drawing::RGB_To_Int), no back colour, style 0x4108. The
	// observer (HouseClass::CurrentPlayer is HouseClass::Observer) sees
	// LastValue as seconds of game time in TXT_TIME_FORMAT_HOURS (hours,
	// minutes, seconds; 99:59:59 at most); anyone else LastValue as "%ld",
	// after a tick sound (RulesClass::CreditTicks: the first when the
	// value rose, the second otherwise, PlayGlobal at panning 0x2000 and
	// half volume, only while the list has two) when ValueChanged.
	// NeedsRedraw and ValueChanged are cleared. Named by behavior.
	void Draw(bool full);

	// (?) The counter's step toward the money, once a frame (TabClass's
	// AI, 0x6D0680). The frame goes to LastUpdateFrame. The observer's
	// TargetValue is the game's elapsed time in seconds (ScenarioClass::
	// ElapsedTimer on the system clock, over 60 toward zero); when it
	// differs from LastValue (or with `force`) LastValue takes it. Anyone
	// else's is the player's Available_Money, 0 below 1; a mission timer
	// that runs or holds time (ScenarioClass::MissionTimer: StartTime not
	// -1, or TimeLeft not 0) sets NeedsRedraw and asks for a sidebar
	// redraw (mode 0) first. Then, when LastValue differs: with `force`
	// it takes the value (ValueChanged cleared); else it moves by an
	// eighth of the gap toward it (1 to 143, toward zero) with
	// ValueChanged set and ValueIncreased as the direction, and
	// ValueDelta is 1 for a rise, 3 otherwise (decremented first, the
	// decrement overwritten). Each change sets NeedsRedraw, asks for the
	// redraw (mode 0) and sets SidebarClass::unknown_bool_53A8. Named by
	// behavior (YRpp: TabDataClass, no members).
	void Update(bool force);

	// (?) The frame of the last Update (0x89F95C). Named by behavior.
	static int LastUpdateFrame;

	int TargetValue = 0;          // +0x00
	int LastValue = 0;            // +0x04
	bool NeedsRedraw = false;     // +0x08
	bool ValueIncreased = false;  // +0x09
	bool ValueChanged = false;    // +0x0A
	int ValueDelta = 0;           // +0x0C
};

namespace Unsorted {

// (?) A credits counter of its own at 0xA83E18: its initializer clears it
// (TabDataClass::Clear, jumped to) and no other code of the executable
// names it. Named by behavior.
extern TabDataClass SpareTabData; // 0xA83E18

} // namespace Unsorted

// The layer above the sidebar (YRpp MouseClass.h: TabClass), below
// ScrollClass. Its INoticeSink part (runtime/noticesink.h) is at +0x5518
// (the vtable 0x7EDFAC), after the sidebar layer's fields: the planning
// mode's notice sink (Planning::unknown_AC4B80) is the map object seen
// through it.
class TabClass : public SidebarClass, public INoticeSink
{
public:
	// The one map object (MouseClass::Instance, map/mouseclass.h) seen as
	// its tab layer.
	static TabClass & Instance; // 0x87F7E8

	// The tab layer made (0x6CFE20): the sidebar layer's constructor
	// first; INoticeSink's vtable (0x7E1FBC) at +0x5518; the credits
	// (TabData) cleared (TabDataClass::Clear); both timers (+0x552C,
	// +0x5538) started this frame (Unsorted::CurrentFrame) with nothing
	// left (their clock words not written); TabClass's notice vtable
	// (0x7EDFAC); ThumbActive, MissionTimerPinged and unknown_byte_5546
	// set; the map's vtable (0x7EDFB4). Then the eleven command button
	// indices (AttackMoveIndex .. TypeSelectIndex) looked up by name in
	// ShapeButtonClass::ButtonNames (FindIndex in line: -1, the word at
	// 0x8427CC, for a name not there) and the object's notice part handed
	// to the planning mode (Planning::SetUnknown_AC4B80). ScrollClass's
	// constructor (0x692290) runs it.
	TabClass();

	// The layer taken down: its deleting form (0x5BE9E0, slot 4 of the
	// vtable 0x7EDFB4) destroys the strips' cameos (Runtime::DestroyArray
	// with BuildType's empty destructor 0x40D260, the last strip first),
	// runs the radar layer's destructor (0x652C00) and frees the object
	// for bit 0 of its flag. The notice part's vtable is not stored again.
	~TabClass();

	// INoticeSink slot 0 as the map object has it (0x6D1770, the vtable
	// 0x7EDFAC; a thiscall taking two words, `ret 8`): for
	// PlanningModeStarted the planning-mode command button
	// (ShapeButtonClass::GetButton(PlanningModeIndex) in line: its slot
	// read unchecked, a slot outside 0..24 no button) is turned on
	// (ToggleClass::TurnOn) unless it is on already; for PlanningModeEnded
	// it is turned off (TurnOff) when it is on; either way true. False for
	// any other notice. `param` is not read. A ledger function since wave
	// 25b (the vtables 0x7E195C and 0x7F108C name it too).
	bool Receive_Notice(int notice, int param) override;

	// Slot 5 (+0x14) as TabClass and ScrollClass have it (0x6D0260): a jump
	// to SidebarClass::One_Time.
	void One_Time();

	// Slot 50 (+0xC8; YRpp DisposeOfArt) as TabClass and the layers above
	// have it: the sidebar layer's first (SidebarClass::DisposeOfArt),
	// then each of the 25 command button shapes freed when it is a block
	// of its own (CommandButtonShapeOwned, cleared) and forgotten either
	// way.
	void DisposeOfArt();

	// Slot 53 (+0xD4; YRpp Init_For_House) as TabClass and the layers
	// above have it: the sidebar layer's first (SidebarClass::
	// Init_For_House, which goes down to the radar's and frees all the art
	// first); then Button00.SHP to Button24.SHP read whole
	// (FileSystem::LoadWholeFileEx) into CommandButtonShapes, each one's
	// ownership in CommandButtonShapeOwned; the first's size goes to
	// CommandButtonWidth and CommandButtonHeight; the command bar's start
	// (CommandBarStartX) is unknown_B0FC6C's X less CommandBarSlotCount
	// times unknown_B0FC68's width, unknown_B0CD10 that width less the
	// button's, CommandButtonY the bottom strip's Y (DisplayClass::
	// BottomStripRect) and CommandButtonStep unknown_B0CD10 plus the
	// button's width (so the piece's width). TabData's LastValue is set to
	// 0. Game::Prepare_Side_Mixfiles calls it. The first shape's size is
	// read unchecked in the original; without the file it is 0 x 0 here.
	void Load_Command_Bar();

	// (?) A thiscall that reads nothing of the object: in any game but a
	// campaign (SessionClass GameMode not 0) the special dialog
	// (Game::SpecialDialog) becomes 8. Game::KeyboardProcess calls it for
	// Tab. Named after the seam the middle range gave it.
	void Special_Dialog();

	// (?) How many command button slots the bar has (a __fastcall with the
	// count in ECX): CommandBarSlotCount takes it, and CommandBarStartX is
	// unknown_B0FC6C's X less the count times unknown_B0FC68's width, but
	// not left of unknown_B0FC60's right edge (its X plus its width).
	// RulesClass::Read_AdvancedCommandBar calls it. Named by behavior.
	static void SetCommandBarSlotCount(int count);

	// (?) What Load_Command_Bar and SetCommandBarSlotCount keep: whether
	// each command button shape is a block of its own, the first shape's
	// size, the bar's slot count, where its first slot starts, and the
	// piece's width less the button's. Named by behavior.
	static bool CommandButtonShapeOwned[25]; // 0xB0CBDC
	static int CommandButtonWidth;           // 0xB0CD38
	static int CommandButtonHeight;          // 0xB0CB50
	static int CommandBarSlotCount;          // 0xB0CB54
	static int CommandBarStartX;             // 0xB0CC2C
	static int unknown_B0CD10;               // 0xB0CD10

	// (?) Marks the mission timer as pinged and asks for a redraw (mode
	// 0). The trigger actions that start, stop or change the mission
	// timer call it. Named by behavior.
	void PingMissionTimer();

	// (?) Starts the credits counter's blink: MissionTimerPinged set, a
	// sidebar redraw (slot 14, mode 0) and InsufficientFundsBlinkTimer
	// started for 7 frames. HouseClass's AI (0x4F8440) calls it. Named by
	// behavior.
	void StartFundsBlink();

	// (?) Takes the 25 command buttons (ShapeButtonClass::Buttons) off the
	// list (slot 13, RemoveButton). Called by TabClass's AI (0x6D0680).
	// Named by behavior.
	void RemoveCommandButtons();

	// (?) Zaps each of the 25 command buttons (slot 8) and puts it on the
	// list (slot 12, AddButton): AddCommandButtons without the closed-bar
	// button and the tips. No caller in the executable. Named by
	// behavior.
	void AddCommandButtonsOnly();

	// (?) Takes the 25 command buttons and the bar's closing button
	// (0xB0CCB0) off the list (slot 13), then the tips of every existing
	// slot's button (by its ID) and tip 0xF0 off the game's tip manager:
	// the undoing of AddCommandButtons. No caller in the executable. Named
	// by behavior.
	void RemoveCommandButtonsAndTips();

	// (?) Opens the command bar when it is closed: the closed thumb
	// (0xB0CC40) leaves the list and the tip of id 0xF1 goes, ThumbActive
	// is set, the command bar goes on the list (AddCommandButtons),
	// MissionTimerPinged is set and the sidebar redrawn (slot 14, mode 0).
	// Called by HouseClass::AcceptDefeat (0x4FC0B0). Named by behavior.
	void OpenThumb();

	// (?) Closes the command bar when it is open: the 25 command buttons
	// and the open thumb (0xB0CCB0) leave the list, the tip of every
	// button a slot names (ShapeButtonClass::ButtonSlots, in 0..24) goes,
	// then the tip of id 0xF0; ThumbActive is cleared, the closed thumb
	// goes on the list with its tip "Tip:ThumbClosed" (put anew),
	// MissionTimerPinged is set and the sidebar redrawn (slot 14, mode
	// 0). Called by HouseClass::AcceptDefeat (0x4FC0B0). Named by
	// behavior.
	void CloseThumb();

	// (?) Wave 25b, the code no caller in the executable reaches (in
	// sidebar/tabclass.cpp): blocks the other members hold in line, out
	// of line. Each named by behavior.
	// 0x6CFDF0 (fastcall, index in ECX): whether `index` is from
	// Team01Index to Team03Index.
	static bool Is_Team_Button(int index);
	// 0x6CFE10 (fastcall): `index` less Team01Index, plus one.
	static int Team_Number(int index);
	// 0x6D0F10: Load_Command_Bar's loop, the 25 "Button%02d.SHP" shapes
	// read into CommandButtonShapes (FileSystem::LoadWholeFileEx), each
	// owned flag kept (one stack byte for all, cleared once).
	static void Load_Command_Button_Shapes();
	// 0x6D0F70: DisposeOfArt's loop, each owned shape freed and every
	// shape forgotten.
	static void Free_Command_Button_Shapes();
	// 0x6D0FB0 (fastcall: button in ECX, id in EDX, flags on the stack):
	// `button` takes `id`, SIDEBAR_PAL as its drawer and `flags`, IsOn and
	// ToggleType cleared.
	static void Set_Command_Button(ShapeButtonClass * button, int id, int flags);
	// 0x6D1130: Init_IO's block, the two thumb buttons set up (the open
	// one 0xB0CCB0 id 0xF0 at unknown_B0FC60's corner, the closed one
	// 0xB0CC40 id 0xF1 at unknown_B0FC64's; SIDEBAR_PAL, IsOn and
	// ToggleType cleared, Flags 5, unknown_B0FA90 as the shape).
	static void Setup_Thumbs();
	// 0x6D1570: the closed thumb (0xB0CC40) put on the list (slot 12) and
	// its tip "Tip:ThumbClosed" put anew (the game's tip manager).
	void Add_Closed_Thumb();
	// 0x6D15F0: the closed thumb taken off the list (slot 13) and the tip
	// of id 0xF1 removed.
	void Remove_Closed_Thumb();

	// Slot 16 (+0x40) of the map object's vtable (YRpp: GScreenClass::
	// Draw, TabClass's override): the tab bar and the command bar, then
	// the sidebar layer (SidebarClass::Draw with `full`). The command bar
	// is redrawn with `full`, MissionTimerPinged or a command button
	// drawn since (IsDrawn), when the mouse moved within the bottom strip
	// (DisplayClass::BottomStripRect) or left it, or when DSurface::Temp
	// is none of the last surfaces it was drawn on (SurfaceHistory,
	// SurfaceCount of them; any of the other reasons empties the list).
	// Outside Armageddon mode: the tab bar's background
	// (unknown_B0FB08 at the sidebar surface's corner, ActiveStripChanged
	// set) and the credits (TabData.Draw, forced); with a redraw the
	// command bar on DSurface::Temp: unknown_B0FA3C at the bottom strip,
	// cut to its width; unknown_B0FA90 at the open (ThumbActive) or the
	// closed thumb's place (unknown_B0FC60 / unknown_B0FC64); with the
	// thumb open unknown_B0F9E4 copies of unknown_B0FAA8 from
	// unknown_B0FC68 rightward, each its width apart, and every command
	// button with a shape drawn (GadgetClass slot 27, forced; IsDrawn
	// cleared); unknown_B0FABC at unknown_B0FC6C's X (the Y the last
	// piece had); then the thumb button (open 0xB0CCB0 or closed
	// 0xB0CC40) draws itself. +0x5546 is set and MissionTimerPinged
	// cleared, and DSurface::Temp goes to the front of the history (four
	// at most). Without a redraw +0x5546 is cleared. Every piece is drawn
	// through FileSystem::SIDEBAR_PAL with flags 0.
	void Draw(bool full);

	// (?) The tab bar's background: unknown_B0FB08 at the sidebar
	// surface's corner, cut to it, through FileSystem::SIDEBAR_PAL; sets
	// SidebarClass::ActiveStripChanged. A static in effect (it reads no
	// object). Named by behavior.
	static void DrawBarBackground();

	// Slot 54 (+0xD8) of the map object's vtable (YRpp: SidebarClass::
	// Activate, TabClass's override): SidebarClass's Activate (0x6A7D70),
	// whose answer is the answer; when it changed something the command
	// bar follows. Shown: with the thumb open (ThumbActive) every command
	// button is put on the list (AddCommandButtons), with it closed the
	// thumb button (0xB0CC40) goes on with its tip "Tip:ThumbClosed".
	// Hidden: with the thumb open the 25 command buttons and the open
	// thumb (0xB0CCB0) leave the list and the tip of every button a slot
	// names (ShapeButtonClass::ButtonSlots, all 25) goes, then the tip of
	// id 0xF0; with it closed the closed thumb leaves and the tip of id
	// 0xF1 goes. The sidebar is redrawn (mode 2) either way. The tips are
	// the game's manager's (ToolTipManager::GameInstance), not checked
	// for null.
	bool Activate(int control);

	// (?) Puts the command bar on the list: each of the 25 command buttons
	// (ShapeButtonClass::Buttons) is unlinked (Zap, slot 8) and added,
	// then the open thumb (0xB0CCB0); then their tips: AttackMove, Beacon,
	// Cheer and Deploy, Guard and PlanningMode, Stop, the three teams and
	// TypeSelect (each "Tip:" and the name), and "Tip:ThumbOpen" for the
	// thumb. Named by behavior.
	void AddCommandButtons();

	// (?) Lays the command bar out: every button's shape is cleared
	// (SetShape with none); then for each of the 25 slot entries i whose
	// button exists, the button goes at X = its slot times
	// CommandButtonStep plus unknown_B0FC68's X, Y = CommandButtonY, when
	// it still ends (unknown_B0FC68's width added) within unknown_B0FC64's
	// right edge: id 0xD6 + i, SIDEBAR_PAL as its drawer, IsOn and
	// ToggleType cleared, Flags 5, then SetPosition (slot 25) and SetShape
	// (slot 34) with CommandButtonShapes[i]. The PlanningMode button
	// becomes a toggle that flashes (ToggleType 1, UseFlash); the buttons
	// from Team01Index to Team03Index take Flags 0x55. Reads nothing of
	// `this`. Named by behavior.
	void LayoutCommandButtons();

	// Slot 8 (+0x20) of the map object's vtable (YRpp: GScreenClass::
	// Init_IO, TabClass's override): the sidebar layer's (SidebarClass::
	// Init_IO); then, outside Armageddon mode and once the command bar's
	// art is loaded (IsArtLoaded), the command bar is laid out
	// (LayoutCommandButtons) and its two thumb buttons set up: the open
	// one (0xB0CCB0) id 0xF0 at unknown_B0FC60's corner, the closed one
	// (0xB0CC40) id 0xF1 at unknown_B0FC64's, each with SIDEBAR_PAL as its
	// drawer, IsOn and ToggleType cleared, Flags 5 and unknown_B0FA90 as
	// its shape (GadgetClass::SetPosition and ShapeButtonClass::SetShape
	// called directly, the size the shape's). Game::ChangeVideoMode calls
	// it after the view is resized.
	void Init_IO();

	// (?) Whether the command bar's art is loaded (unknown_B0FC0C). Named
	// by behavior.
	static bool IsArtLoaded();

	// Slot 10 (+0x28; YRpp GScreenClass::Update) as TabClass has it: the
	// credits' blink at its last frame marks the mission timer pinged and
	// redraws; the mouse over the bottom strip gets the default cursor
	// (MouseClass's UpdateCursor 0x5BDC80, called directly). The released
	// command buttons (ids 0x80D6 to 0x80EE) act by their indices
	// (AttackMove, Beacon, Cheer, Deploy, Guard, PlanningMode by its
	// toggle, Stop, the three teams: create, centre on or select, and
	// TypeSelect); the thumbs (0x80F0 closes the bar with the close
	// sound, 0x80F1 opens it with the open sound, not for an observer);
	// a team button with Ctrl (0xC0D6..) clears the team. Then the
	// credits (TabData.Update(false)) and the sidebar layer's update.
	void Update(int const & key, Point2D const & mouse);

	// (?) The command bar's "Button%02d.SHP" shapes (0xB0C148, 25 of
	// them) and where its buttons go: the row's Y (0xB0CC24) and the step
	// from one slot to the next (0xB0CC38). Load_Command_Bar sets them.
	// Named by behavior.
	static SHPStruct * CommandButtonShapes[25]; // 0xB0C148
	static int CommandButtonY;                  // 0xB0CC24
	static int CommandButtonStep;               // 0xB0CC38

	// (?) The command button indices (ShapeButtonClass::FindIndex of each
	// name) the map object's constructor (0x6CFE20) stores. Named by
	// behavior.
	static int AttackMoveIndex;   // 0xB0CD24
	static int BeaconIndex;       // 0xB0CB3C
	static int CheerIndex;        // 0xB0C1B8
	static int DeployIndex;       // 0xB0CB20
	static int GuardIndex;        // 0xB0CB68
	static int PlanningModeIndex; // 0xB0CC1C
	static int StopIndex;         // 0xB0CB6C
	static int Team01Index;       // 0xB0CC20
	static int Team02Index;       // 0xB0CC28
	static int Team03Index;       // 0xB0CD28
	static int TypeSelectIndex;   // 0xB0CB38

	// The command bar's art and places. They are the upper range's
	// globals, set by its art loader (0x72FA10 and 0x72FC60, not
	// converted): declared here until that code has a header (MERGE).
	// Named by address.
	static void * unknown_B0FB08;                     // 0xB0FB08  a shape
	static void * unknown_B0FA3C;                     // 0xB0FA3C  a shape
	static void * unknown_B0FA90;                     // 0xB0FA90  a shape
	static void * unknown_B0FAA8;                     // 0xB0FAA8  a shape
	static void * unknown_B0FABC;                     // 0xB0FABC  a shape
	static RectangleStruct * unknown_B0FC60;          // 0xB0FC60
	static RectangleStruct * unknown_B0FC64;          // 0xB0FC64
	static RectangleStruct * unknown_B0FC68;          // 0xB0FC68
	static RectangleStruct * unknown_B0FC6C;          // 0xB0FC6C
	static int unknown_B0F9E4;                        // 0xB0F9E4
	static bool unknown_B0FC0C;                       // 0xB0FC0C  set once the art is loaded (0x72F350, 0x72F540)
	static ColorStruct unknown_B0FA1C;                // 0xB0FA1C  the counter's text colour
	static void * unknown_B0FA68;                     // 0xB0FA68  a shape: the radar's opening animation

	// (?) Draw's memory of the command bar: the mouse's last place (a
	// function-local static in the executable, zeroed on the first call
	// under the guard bit at 0xB0CB58), whether it was within the bottom
	// strip, and the surfaces the bar was last drawn on, newest first.
	// Named by behavior.
	static Point2D LastMouse;             // 0xB0CBF8
	static bool MouseInBottomStrip;       // 0xB0CD40
	static unsigned SurfaceCount;         // 0xB0CD44
	static Surface * SurfaceHistory[4];   // 0xB0CC00

	TabDataClass TabData;             // +0x551C
	CDTimerClass unknown_timer_552C;  // +0x552C  YRpp's name
	CDTimerClass InsufficientFundsBlinkTimer; // +0x5538  YRpp's name
	bool ThumbActive = false;         // +0x5544
	bool MissionTimerPinged = false;  // +0x5545
	bool unknown_byte_5546 = false;   // +0x5546  set when Draw drew the command bar
};

// The layer above the tabs (YRpp MouseClass.h: ScrollClass; vtable
// 0x7F1094), below MouseClass; its fields are YRpp's, at the code's
// offsets (YRpp's names for the last three bytes repeat +0x5548..+0x554A).
class ScrollClass : public TabClass
{
public:
	// The one map object (MouseClass::Instance, map/mouseclass.h) seen as
	// its scroll layer.
	static ScrollClass & Instance; // 0x87F7E8

	// The scroll layer made (0x692290): the tab layer's constructor first;
	// the slowdown (unknown_int_5548), the drag's permission and press
	// (unknown_byte_554C, unknown_int_5550, unknown_int_5554), the drag's
	// start (unknown_byte_5558) and the held button (unknown_byte_555A)
	// cleared, edge scrolling on (unknown_byte_5559); the vtables 0x7F1094
	// and, at +0x5518, 0x7F108C. MouseClass's constructor (0x5BDA40) runs
	// it.
	ScrollClass();

	// The layer taken down: its deleting form (0x6938F0, slot 4 of the
	// vtable 0x7F1094) destroys the strips' cameos (Runtime::DestroyArray
	// with BuildType's empty destructor 0x40D260, the last strip first),
	// runs the radar layer's destructor (0x652C00) and frees the object
	// for bit 0 of its flag.
	~ScrollClass();

	// (?) Slot 35 of the map object's vtable (ScrollClass and MouseClass;
	// the layers below hold DisplayClass's 0x4AEAD0): DisplayClass's
	// CancelBand (on DisplayClass::Instance, the same object in the
	// executable), the byte at +0x555A cleared, and the mouse capture
	// given back when the game's window (Game::hWnd) has it. Named after
	// DisplayClass's.
	void CancelBand();

	// Slot 26 (+0x68; YRpp MapClass::DraggingInProgress) as ScrollClass
	// and MouseClass have it (DisplayClass's entry 0x4AEBE0 answers
	// false): true while the byte at +0x555A is set, while user input is
	// locked (Unsorted::UserInputLocked), or while the tactical view's
	// field_D8 is neither 0 nor NaN (the x87 compare's equal flag).
	bool DraggingInProgress() const;

	// Slot 10 (+0x28; YRpp GScreenClass::Update) as ScrollClass has it:
	// the mouse tracked (TrackMouse), then the tab layer's (TabClass::
	// Update) with the same key and mouse.
	void Update(int const & key, Point2D const & mouse);

	// (?) Follows the mouse each update. Nothing while user input is
	// locked (Unsorted::UserInputLocked). The mouse (WWMouseClass slot 13)
	// less the battlefield's corner (DSurface::ViewBounds) is the point;
	// the planning mode's hover (Planning::UpdateHoverCursor) may take it.
	// While a button is held over the battlefield (unknown_byte_555A
	// exactly 1): the left one goes on with the band (DisplayClass::
	// LeftMouseButtonDown), the right one drags the view (DragScroll);
	// nothing else then. Otherwise the cursor for the cell under the
	// point (ProcessClickCoords, DecideAction with flags 1, ConvertAction
	// with the shroud) when it is on the map, then, while edge scrolling
	// is on (unknown_byte_5559) outside Armageddon mode, EdgeScroll.
	// Named by behavior.
	void TrackMouse();

	// (?) Scrolls the view when the mouse is at the screen's edge. Not
	// while a button is held (unknown_byte_555A 1). `point` is in the
	// battlefield's frame; on the screen it is at the edge when on or
	// beyond the first or last row or column of the screen (the
	// composite surface's size, the sidebar's width added to the width).
	// At the edge (or while unknown_int_5548, the slowdown, is 0 and the
	// mouse is away) the facing toward the point's sixth of the screen
	// (the left 16% and the right 16% of the display mode's width, the
	// top and bottom 21% of its height: the first pixel, the middle or the
	// last) is worked out from the window's centre (Math::atan2, as a
	// 16-bit facing in EdgeScrollFacing, its 8-bit form in
	// EdgeScrollDirection). Then the view scrolls toward the eighth of it
	// (ScrollMap), by the table's step for the speed (8 less the
	// slowdown, at least ScrollRate + 1; with the right button down one
	// more, kept in 4..8) times the rules' ScrollMultiplier, with the
	// cursor for that way (UpdateCursor 1..8, or 9..16 when the view
	// cannot move); every tick of EdgeScrollTimer (the system clock) the
	// slowdown grows by one while scrolling and shrinks by one (not below
	// 0) while not. Named by behavior.
	void EdgeScroll(Point2D const * point);

	// (?) Drags the view with the right button held: `point` against the
	// press (unknown_int_5550, unknown_int_5554). Only while the game is
	// active and the tactical view is up (or in Armageddon mode); the
	// drag starts once the mouse moved more than twice the system's drag
	// size (unknown_byte_5558), and cancels a band being dragged (slot
	// 49, the right button's release) or else is allowed
	// (unknown_byte_554C). The way (ScreenDirection8) is kept in
	// LastDragDirection. The move is pushed out to at least 5 pixels and
	// times 4 near the screen's edge (10 pixels); the ScrollMethod (0, 1
	// or 2: 2 drags the other way) divides it by ScrollRate + 1 (method 0
	// by 1, else 12 over it); methods 1 and 2 put the cursor back where
	// the press was (SetCursorPos). The view scrolls by those amounts and
	// the cursor shows the ways it cannot go (DragCursors by the blocked
	// directions' bits). Named by behavior.
	void DragScroll(Point2D const * point);

	// Slot 44 (+0xB0; YRpp RightMouseButtonClick) as ScrollClass and
	// MouseClass have it: unless user input is locked, the press is
	// remembered (unknown_int_5550, unknown_int_5554), no drag yet
	// (unknown_byte_5558) and the mouse shown (WWMouseClass slot 4).
	void RightMouseButtonClick(Point2D const * point);

	// Slot 49 (+0xC4; YRpp RightMouseButtonUp) as ScrollClass and
	// MouseClass have it: after a drag (unknown_byte_5558) the default
	// cursor (slot 18, SetCursor(0, MouseCursorIsMini)) and the drag
	// forgotten; else DisplayClass's (0x4AAD30).
	void RightMouseButtonUp(unsigned unused);

	// (?) The window's mouse messages for the battlefield (the window
	// procedure 0x7775C0 calls it with the message's words): only while
	// the tactical view is up, the scenario started (Game::
	// ScenarioStarted) or in
	// Armageddon mode, active, with a tactical view and a mouse, and
	// unless user input is locked (WM_CAPTURECHANGED still comes through).
	// WM_LBUTTONDOWN: on the map, unless the planning mode takes the
	// press (PickNodeAt) or a button is held, the cursor for the cell
	// (DecideAction flags 1, ConvertAction), the click (DisplayClass::
	// LeftMouseButtonClick), the mouse captured and the button held
	// (unknown_byte_555A). WM_LBUTTONUP: unless the planning mode takes
	// it (ReleaseNodeAt), with the button held, the release on the cell
	// (DecideAction flags 0, LeftMouseButtonUp), the button let go and the
	// capture released. WM_RBUTTONDOWN: the planning mode told
	// (RightButtonDown); with no button held, on the map: unless user
	// input is locked the press remembered as in RightMouseButtonClick;
	// the mouse captured and the button held. WM_RBUTTONUP: the planning
	// mode told (RightButtonUp); with the button held: after a drag the
	// default cursor (slot 18 with MouseCursorIsMini), else the right
	// button's release (DisplayClass::RightMouseButtonUp); the band
	// cancelled (DisplayClass::CancelBand), the button let go and the
	// capture released. WM_CAPTURECHANGED to another window with the
	// button held (exactly 1): CancelBand (slot 35). Named by behavior.
	void WindowMessage(void * window, unsigned const & message, unsigned const & wParam, int const & lParam);

	// Slot 8 (+0x20) as ScrollClass and MouseClass have it (0x40D270, a
	// jump): TabClass::Init_IO.
	void Init_IO();

	// (?) EdgeScroll's memory: its timer on the system clock (made by the
	// static initializer 0x692240: started, no time left), the last
	// facing (a 16-bit facing in a dword whose upper half is what the
	// stack held: the display mode's height) and its 8-bit form. Named by
	// behavior.
	static CDTimerClass EdgeScrollTimer;  // 0xB05638
	static unsigned EdgeScrollFacing;     // 0xB05690
	static unsigned EdgeScrollDirection;  // 0xB0565C

	// (?) EdgeScroll's step per speed (0x83E748, nine of them) and
	// DragScroll's cursor per set of blocked ways (0x83E790; bit 0 north,
	// 1 east, 2 south, 3 west). Named by behavior.
	static int const EdgeScrollSteps[9];
	static int const DragCursors[16];

	// (?) DragScroll's last way (0x83E76C, -1 at the start). Named by
	// behavior.
	static int LastDragDirection;

	int unknown_int_5548 = 0;         // +0x5548  EdgeScroll's slowdown (0 = full speed)
	bool unknown_byte_554C = false;   // +0x554C  the right drag is allowed (no band in the way)
	int unknown_int_5550 = 0;         // +0x5550  the right button's press, x
	int unknown_int_5554 = 0;         // +0x5554  the right button's press, y
	bool unknown_byte_5558 = false;   // +0x5558  the right drag has begun
	bool unknown_byte_5559 = false;   // +0x5559  edge scrolling is on
	bool unknown_byte_555A = false;   // +0x555A  a mouse button is held over the battlefield; cleared by CancelBand
};

// One cameo button of a strip (RTTI SidebarClass::StripClass::SelectClass;
// vtable 0x7F2FCC, 0x38 bytes): a 60 x 48 control with id 0 and flags 0x19.
// There are 240 of them, 60 per strip, at 0xB07E80 (Buttons[strip.Index *
// 60 + slot]). Named after the RTTI; field names by behavior.
class SelectClass : public ControlClass
{
public:
	// What the static initializer 0x6A4DC0 does for each of the 240:
	// ControlClass(0, 0, 0, 0x3C, 0x30, 0x19, false), Strip and Slot
	// null (IsMouseOver is left to the zeroed storage).
	SelectClass();

	// Slot 0: GadgetClass's destructor.
	~SelectClass() override;

	// Slot 28 (+0x70): the mouse came in: the tool tip delay is saved and
	// set to 0, IsMouseOver set, the strip flagged (NeedsRedraw), a redraw
	// requested (mode 0) and CameosChanged and ActiveStripChanged set.
	void OnMouseEnter() override;

	// Slot 29 (+0x74): the mouse left: the tool tip delay is restored,
	// IsMouseOver cleared, then as OnMouseEnter.
	void OnMouseLeave() override;

	// Slot 31 (+0x7C): a click on the cameo (build, hold, cancel, place;
	// sidebarclass.cpp).
	bool Action(unsigned flags, unsigned * key, KeyModifier modifier) override;

	// The 240 buttons.
	// (?) 0x6AACE0: the strip and the slot the button shows. No caller in
	// the executable. Named by behavior.
	void Set_Slot(StripClass * strip, int slot);

	// (?) 0x6ABA20: the mouse is over the button (IsMouseOver) and input
	// is not locked (Unsorted::UserInputLocked). No caller in the
	// executable. Named by behavior.
	bool Is_Hovered() const;

	static SelectClass Buttons[240]; // 0xB07E80

	StripClass * Strip = nullptr; // +0x2C  the strip the button is in
	int Slot = 0;                 // +0x30  (?) the cameo slot it shows
	bool IsMouseOver = false;     // +0x34
};

// The sidebar's background gadget (RTTI SidebarClass::SBGadgetClass;
// vtable 0x7F2F44, 0x24 bytes): a plain gadget SidebarClass::Activate puts
// on the button list; a click on it shows the default cursor. The one
// object is at 0xB07E58. Named after the RTTI.
class SBGadgetClass : public GadgetClass
{
public:
	// What the static initializer 0x6A4C10 builds: GadgetClass(0, 0, 1,
	// 1, LeftUp, false).
	SBGadgetClass();

	// Slot 0 (the deleting destructor 0x6AC7A0): GadgetClass's.
	~SBGadgetClass() override;

	// Slot 31 (+0x7C): asks for the default cursor (DisplayClass::
	// UpdateCursor(0, false)) and answers true, whatever the event.
	bool Action(unsigned flags, unsigned * key, KeyModifier modifier) override;

	// The one object (0xB07E58).
	static SBGadgetClass Instance;
};
