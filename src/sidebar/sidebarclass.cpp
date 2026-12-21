#include "sidebar/sidebarclass.h"

#include "library/delta1.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma11.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "library/gamma3.h"
#include "library/gamma4.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "map/mouseclass.h"
#include "platform/mouse.h"
#include "techno/technoclass.h"
#include "types/objecttypeclass.h"
#include "types/technotypeclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "audio/voxclass.h"
#include "graphics/sidebarpalette.h"
#include "graphics/surface.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "runtime/linkclass.h"
#include "scenario/scenarioclass.h"
#include "super/superweapontypeclass.h"
#include "ui/tooltipmanager.h"
#include "unittype/unittypeclass.h"

#include "movie/movie.h"
#include "platform/wprintf.h"
#include "power/powerclass.h"
#include "radar/radarclass.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "text/stringtable.h"
#include "convert/colorscheme.h"
#include "session/wol.h"

#include <cstdarg>
#include <cstddef>
#include <cstdint>


// gamemd 0x6AC7C0 BuildType::BuildType(int, AbstractType)
void BuildType::Construct()
{
	Progress.Value = 0;
	Progress.HasChanged = false;
	Progress.Timer.StartTime = Unsorted::CurrentFrame;
	Progress.Timer.TimeLeft = 0;
	Progress.Rate = 0;
	Progress.Step = 1;
}

// gamemd 0x6A80A0 StripClass::StripClass() (?)
void StripClass::Construct()
{
	Progress.Value = 0;                                // +0x00
	Progress.HasChanged = false;                       // +0x04
	Progress.Timer.StartTime = Unsorted::CurrentFrame; // +0x08; 0xA8ED84
	Progress.Timer.TimeLeft = 0;                       // +0x10
	Progress.Rate = 0;                                 // +0x14
	Progress.Step = 1;                                 // +0x18
	Location = Point2D{0, 0};                          // +0x20
	Bounds = RectangleStruct{InitialValues::g_b07dc8, InitialValues::g_b07dcc, InitialValues::g_b07dd0,
		InitialValues::g_b07dd4}; // +0x28; 0xB07DC8
	Index = 0;            // +0x38
	NeedsRedraw = true;   // +0x3C
	unknown_3D = 0;       // +0x3D
	unknown_3E = 0;       // +0x3E
	unknown_3F = 0;       // +0x3F
	unknown_40 = 0xFFFFFFFFu; // +0x40
	TopRowIndex = 0;      // +0x44
	unknown_48 = 0;       // +0x48
	unknown_4C = 0;       // +0x4C
	unknown_50 = 0;       // +0x50
	CameoCount = 0;       // +0x54
	for (BuildType & cameo : Cameos) { // +0x58, 75 of 0x34 bytes
		cameo.Construct();
	}
	for (BuildType & cameo : Cameos) {
		cameo.ItemIndex = 0;                   // +0x00
		cameo.ItemType = AbstractType::None;   // +0x04 (0)
		cameo.IsAlt = 0;                       // +0x08, a dword store in the executable
		cameo.CurrentFactory = nullptr;        // +0x0C
	}
}

// gamemd 0x6A4E60 SidebarClass::SidebarClass()
SidebarClass::SidebarClass()
	: PowerClass() // 0x63F6B0
{
	// The strips' members, in line: each one's progress stage (the
	// stage's constructor, 0x6AC870's body: its clock word not written)
	// and its 75 cameos through Runtime::ConstructArray (0x4068F0, 75 of
	// 0x34 bytes, BuildType's constructor 0x6AC7C0).
	for (StripClass & strip : Tabs) { // +0x1544, 4 of 0xF94 bytes
		strip.Progress.Value = 0;                                // +0x00
		strip.Progress.HasChanged = false;                       // +0x04
		strip.Progress.Timer.StartTime = Unsorted::CurrentFrame; // +0x08; 0xA8ED84
		strip.Progress.Timer.TimeLeft = 0;                       // +0x10
		strip.Progress.Rate = 0;                                 // +0x14
		strip.Progress.Step = 1;                                 // +0x18
		for (BuildType & cameo : strip.Cameos) { // +0x58
			cameo.Construct();
		}
	}
	ActiveTabIndex = 0;                     // +0x539C
	unknown_53A0 = 0;                       // +0x53A0
	HideObjectNameInTooltip = false;        // +0x53A4
	IsSidebarActive = false;                // +0x53A5
	SidebarNeedsRedraw = true;              // +0x53A6
	unknown_bool_53A8 = false;              // +0x53A8
	unknown_bool_5514 = false;              // +0x5514
	unknown_bool_5515 = false;              // +0x5515
	// The words not stored (+0x5394, +0x5398, +0x53A7, the diplomacy
	// table +0x53AC .. +0x550C, +0x5510) keep what the memory held: the
	// member defaults here (0), what the one map object (0x87F7E8, in the
	// executable's zeroed data) holds when it is built. Then the vtable
	// (0x7F3058).
	for (StripClass & strip : Tabs) {
		// StripClass's constructor (0x6A80A0) in place, behind the
		// placement new's test of the strip's address (never null); its
		// one argument (a stack byte's address) is not read.
		strip.Construct();
	}
}

// gamemd 0x6AC7F0 SidebarClass::~SidebarClass() (deleting)
SidebarClass::~SidebarClass()
{
	// The deleting form destroys each strip's cameos, the last strip
	// first (Runtime::DestroyArray 0x40AFD0 with BuildType's destructor
	// 0x40D260, a bare `ret`: nothing done), runs the radar layer's
	// destructor (0x652C00; PowerClass has no body) and frees the object
	// (0x7C8B3D) for bit 0 of its flag: `delete` of a SidebarClass here.
	// The members' own (empty) destructors and the bases' run after this
	// empty body.
}

// gamemd 0x6ABAC0 StripClass::HasCameos() const (?)
bool StripClass::HasCameos() const
{
	return CameoCount > 0;
}

// gamemd 0x6A60A0 SidebarClass::RepaintSidebar(int)
void SidebarClass::RepaintSidebar(int tab)
{
	if (tab == ActiveTabIndex) {
		SidebarNeedsRedraw = true;
		Tabs[tab].NeedsRedraw = true;
		MapClass::Instance.RedrawSidebar(0);
	}
}

// gamemd 0x6A60E0 SidebarClass::RepaintSidebarSoon(int) (?)
void SidebarClass::RepaintSidebarSoon(int tab)
{
	if (tab == ActiveTabIndex) {
		SidebarNeedsRedraw = true;
		Tabs[ActiveTabIndex].NeedsRedraw = true;
		MapClass::Instance.RedrawSidebar(0);
		if (unknown_53A0 <= Unsorted::CurrentFrame) {
			unknown_53A0 = Unsorted::CurrentFrame + 2;
		}
	}
}

// gamemd 0x6ABC60 SidebarClass::GetObjectTabIdx(AbstractType, int, int)
int SidebarClass::GetObjectTabIdx(AbstractType kind, int index, int unused)
{
	(void)unused;
	switch (kind) {
	case AbstractType::Infantry:
	case AbstractType::InfantryType:
		return 2;
	case AbstractType::Unit:
	case AbstractType::UnitType:
	case AbstractType::Aircraft:
	case AbstractType::AircraftType:
		return 3;
	case AbstractType::Building:
	case AbstractType::BuildingType:
		return ObjectTypeClass::IsBuildCat5(kind, index) == 5 ? 1 : 0;
	case AbstractType::Super:
	case AbstractType::SuperWeaponType:
	case AbstractType::Special:
		// LIBRARY Delta4 TabIndex= (Phobos 0.4): the weapon's own tab.
		return Library::Points ? Library::Delta4::Super_Tab(index) : 1;
	default:
		return -1;
	}
}

// gamemd 0x6ABCD0 SidebarClass::GetObjectTabIdx(AbstractType, BuildCat, bool)
int SidebarClass::GetObjectTabIdx(AbstractType kind, int buildCat, bool unused)
{
	(void)unused;
	if (kind == AbstractType::InfantryType) {
		return 2;
	}
	if (kind == AbstractType::UnitType || kind == AbstractType::AircraftType) {
		return 3;
	}
	if (kind == AbstractType::BuildingType) {
		return buildCat == 5 ? 1 : 0;
	}
	return -1;
}

// gamemd 0x6D0F00 TabClass::PingMissionTimer() (?)
void TabClass::PingMissionTimer()
{
	MissionTimerPinged = true;
	MapClass::Instance.RedrawSidebar(0);
}


// gamemd 0x6A5F20 SidebarClass::OnTechnoDestroyed(TechnoClass*)
void SidebarClass::OnTechnoDestroyed(TechnoClass * techno)
{
	if (!IsSidebarActive || techno == nullptr) { // +0x53A5
		return;
	}
	TechnoTypeClass * const type = techno->GetTechnoType(); // slot 33
	if (HouseClass::CurrentPlayer == nullptr) {
		return;
	}
	AbstractType const kind = techno->WhatAmI(); // slot 11
	int const index = techno->GetArrayIndex();   // slot 16
	// SidebarClass::GetObjectTabIdx(kind, index, ..) (0x6ABC60) inlined.
	int const tab = GetObjectTabIdx(kind, index, 0);
	if (tab == ActiveTabIndex) { // +0x539C
		if (HouseClass::CurrentPlayer->IsAtBuildLimit(type)) { // 0x50B370
			SidebarNeedsRedraw = true;                  // +0x53A6
			Tabs[ActiveTabIndex].NeedsRedraw = true;    // +0x1580 + tab * 0xF94
			MapClass::Instance.RedrawSidebar(0);
			if (unknown_53A0 <= Unsorted::CurrentFrame) {
				unknown_53A0 = Unsorted::CurrentFrame + 2;
			}
		}
	} else if (kind == AbstractType::Building && static_cast<BuildingClass *>(techno)->Type->Helipad // +0x520; +0x16CB
		&& ActiveTabIndex == 3) {
		SidebarNeedsRedraw = true;
		Tabs[3].NeedsRedraw = true; // +0x443C
		MapClass::Instance.RedrawSidebar(0);
		if (unknown_53A0 <= Unsorted::CurrentFrame) {
			unknown_53A0 = Unsorted::CurrentFrame + 2;
		}
	}
}


// gamemd 0x6938C0 ScrollClass::CancelBand() (?)
void ScrollClass::CancelBand()
{
	DisplayClass::CancelBand(); // 0x4AEAD0 on `this`
	unknown_byte_555A = false;
	if (Platform::Mouse_GetCapture() == Game::hWnd) { // GetCapture() == 0xB73550
		Platform::Mouse_ReleaseCapture();
	}
}

// gamemd 0x693060 ScrollClass::DraggingInProgress() const
bool ScrollClass::DraggingInProgress() const
{
	if (unknown_byte_555A || Unsorted::UserInputLocked) { // +0x555A; 0xA8ED9C
		return true;
	}
	TacticalClass const * const tactical = TacticalClass::Instance; // 0x887324
	if (tactical == nullptr) {
		return false;
	}
	// fcomp against 0.0f (0x7E1748): the equal flag is also set for NaN.
	return tactical->field_D8 < 0.0f || tactical->field_D8 > 0.0f; // +0xD8
}

// gamemd 0x6A6140 SidebarClass::SetCameoFactory(FactoryClass *, AbstractType, int) (?)
// (Ghidra's FUN_006A6140.)
bool SidebarClass::SetCameoFactory(FactoryClass * factory, AbstractType kind, int index)
{
	// GetObjectTabIdx (0x6ABC60), inlined.
	int tab;
	if (kind == AbstractType::Infantry || kind == AbstractType::InfantryType) { // 0xF, 0x10
		tab = 2;
	} else if (kind == AbstractType::Unit || kind == AbstractType::UnitType // 1, 0x28
		|| kind == AbstractType::Aircraft || kind == AbstractType::AircraftType) { // 2, 3
		tab = 3;
	} else if (kind == AbstractType::Building || kind == AbstractType::BuildingType) { // 6, 7
		tab = ObjectTypeClass::IsBuildCat5(kind, index) == 5 ? 1 : 0;
	} else if (kind == AbstractType::Special || kind == AbstractType::SuperWeaponType || kind == AbstractType::Super) { // 0x39, 0x20, 0x1F
		// LIBRARY Delta4 TabIndex= (Phobos 0.4).
		tab = Library::Points ? Library::Delta4::Super_Tab(index) : 1;
	} else {
		// Memory-unsafe in the original (the strip before the first is
		// read); here such a kind has no cameo.
		return false;
	}
	StripClass & strip = Tabs[tab]; // +0x1544, 0xF94 each
	for (int i = 0; i < strip.CameoCount; ++i) { // +0x54
		BuildType * at = &strip.Cameos[i]; // +0x58, 0x34 each
		if constexpr (Library::Points) {
			at = Library::Gamma3::Slot(strip, i, at); // LIBRARY Gamma3 Whiteboy fix (Ares 0.3)
		}
		BuildType & cameo = *at;
		if (cameo.ItemType == kind && cameo.ItemIndex == index) {
			cameo.CurrentFactory = factory; // +0x0C
			strip.unknown_3D = 1;          // +0x3D
			strip.NeedsRedraw = true;      // +0x3C
			MapClass::Instance.RedrawSidebar(0); // 0x4F42F0
			return true;
		}
	}
	return false;
}

// gamemd 0x6A4CE0 SidebarClass::TabButtons initializer (?)
// The constructor (0x69DCF0) on each of the four; the exit routine
// 0x6A4D10 runs the destructors, the last first.
// gamemd 0x6A4D10 SidebarClass::TabButtons exit routine (?)
// Behind guard bit 4 of 0xB07BB1, ShapeButtonClass's destructor (0x69DDC0)
// on each of the four.
ShapeButtonClass SidebarClass::TabButtons[4];      // 0xB07C48
int SidebarClass::StripTop = 0;                     // 0xB0B4F8
int & SidebarClass::ObserverRowCount = ScrollClass::Instance.DiplomacyNumHouses; // 0x884CF8: the map object's +0x5510
int Unsorted::WSDialogCount = 0;                    // 0xA8ED8C
void * SidebarClass::unknown_B0B474 = nullptr;      // 0xB0B474
void * SidebarClass::unknown_B0B478 = nullptr;      // 0xB0B478
void * SidebarClass::unknown_B0B47C = nullptr;      // 0xB0B47C
void * SidebarClass::unknown_B0B480 = nullptr;      // 0xB0B480
bool & SidebarClass::CameosChanged = MouseClass::Instance.SidebarBackgroundNeedsRedraw; // 0x884B8F, +0x53A7
bool SidebarClass::ActiveStripChanged = false;      // 0xB0B518
WideChar SidebarClass::TooltipBuffer[0x42] = {};    // 0xB07BC4
WideChar SidebarClass::DisabledTipBuffer[0x100] = {}; // 0xB079B0
bool & StripClass::HideName = MouseClass::Instance.HideObjectNameInTooltip; // 0x884B8C, +0x53A4

// gamemd 0x6A4DC0 SelectClass::Buttons initializer (?)
// The 240 buttons built in a loop (SelectClass's constructor in line: the
// ControlClass constructor 0x48E520 with (0, 0, 0, 0x3C, 0x30, 0x19,
// false), Strip and Slot null, the vtable 0x7F2FCC) and their exit
// routine (0x6A4E10, the destructors) registered with atexit.
// gamemd 0x6A4E10 SelectClass::Buttons exit routine (?)
// Behind guard bit 0x20 of 0xB07BB1, GadgetClass's destructor (0x4E1390)
// on each of the 240.
SelectClass SelectClass::Buttons[240]; // 0xB07E80

namespace {

// The C runtime's wcscmp (0x7CA5D3, ledger/library.tsv) on the game's
// 16-bit characters, compared unsigned: negative, 0 or positive.
int WideCompare(WideChar const * left, WideChar const * right)
{
	while (*left == *right && *left != 0) {
		++left;
		++right;
	}
	if (*left == *right) {
		return 0;
	}
	return static_cast<unsigned>(*left) < static_cast<unsigned>(*right) ? -1 : 1;
}

// The kinds that go on the superweapon tab: 0x1F, 0x39, 0x20.
bool IsSuperKind(AbstractType kind)
{
	return kind == AbstractType::Super || kind == AbstractType::Special || kind == AbstractType::SuperWeaponType;
}

// The tab a cameo kind goes on: GetObjectTabIdx's rule, which AddCameo
// and FlashCameo inline. -1 for a kind of no tab.
int TabOfKind(AbstractType kind, int index)
{
	switch (kind) {
	case AbstractType::Infantry:
	case AbstractType::InfantryType:
		return 2;
	case AbstractType::Unit:
	case AbstractType::UnitType:
	case AbstractType::Aircraft:
	case AbstractType::AircraftType:
		return 3;
	case AbstractType::Building:
	case AbstractType::BuildingType:
		return ObjectTypeClass::IsBuildCat5(kind, index) == 5 ? 1 : 0; // 0x5004E0
	case AbstractType::Special:
	case AbstractType::SuperWeaponType:
	case AbstractType::Super:
		// LIBRARY Delta4 TabIndex= (Phobos 0.4).
		return Library::Points ? Library::Delta4::Super_Tab(index) : 1;
	default:
		return -1;
	}
}

// The first tab that lists a cameo, -1 for none.
int FirstTabWithCameos(SidebarClass const & sidebar)
{
	return sidebar.First_Tab_With_Cameos(); // 0x6ABD10's body, in line
}

// GadgetClass::Enable / Disable (0x4E1450 / 0x4E1460, called directly)
// when the gadget's state differs (GadgetClass::IsEnabled, 0x4E1470).
void EnableButton(GadgetClass & button)
{
	if (!button.IsEnabled()) {
		button.GadgetClass::Enable();
	}
}

void DisableButton(GadgetClass & button)
{
	if (button.IsEnabled()) {
		button.GadgetClass::Disable();
	}
}

} // namespace

// gamemd 0x6A8420 BuildType::SortsBefore(AbstractType, int, AbstractType, int)
bool BuildType::SortsBefore(AbstractType kind1, int index1, AbstractType kind2, int index2)
{
	TechnoTypeClass * const type1 = TechnoTypeClass::GetByTypeAndIndex(kind1, index1); // 0x48DCD0
	TechnoTypeClass * const type2 = TechnoTypeClass::GetByTypeAndIndex(kind2, index2);
	if (kind2 == AbstractType::None) {
		return true;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta2 CameoPriority= (Phobos 0.2.2): first, the greater.
		int const order = Library::Delta2::Cameo_Order(kind1, index1, kind2, index2);
		if (order != 0) {
			return order > 0;
		}
	}
	bool const super1 = IsSuperKind(kind1);
	bool const super2 = IsSuperKind(kind2);
	if (super1 && super2) {
		SuperWeaponTypeClass const * const first = SuperWeaponTypeClass::ArrayItems[index1]; // 0xA8E334
		SuperWeaponTypeClass const * const second = SuperWeaponTypeClass::ArrayItems[index2];
		if (first->RechargeTime < second->RechargeTime) { // +0xB0
			return true;
		}
		if (first->RechargeTime > second->RechargeTime) {
			return false;
		}
		return WideCompare(first->UIName, second->UIName) <= 0; // +0x60; 0x7CA5D3
	}
	if (!super1 && !super2) {
		int const side = HouseClass::CurrentPlayer->Type->SideIndex; // 0xA83D4C; +0x34; +0xBC
		bool const mine1 = side == type1->AIBasePlanningSide;        // +0x6D0
		bool const mine2 = side == type2->AIBasePlanningSide;
		if (mine1 && !mine2) {
			return true;
		}
		if (!mine1 && mine2) {
			return false;
		}
	}
	// Aircraft and naval are only asked of unit and aircraft types; a type
	// can be both.
	bool const vehicle1 = kind1 == AbstractType::UnitType || kind1 == AbstractType::AircraftType; // 0x28, 3
	bool const aircraft1 = vehicle1 && type1->ConsideredAircraft; // +0xD96
	bool const naval1 = vehicle1 && type1->Naval;                 // +0xCCE
	bool const ground1 = !aircraft1 && !naval1;
	bool const vehicle2 = kind2 == AbstractType::UnitType || kind2 == AbstractType::AircraftType;
	bool const aircraft2 = vehicle2 && type2->ConsideredAircraft;
	bool const naval2 = vehicle2 && type2->Naval;
	bool const ground2 = !aircraft2 && !naval2;
	if (super1) {
		// Here the other is no superweapon, so one of its three groups
		// always holds: a superweapon goes first.
		if (aircraft2 || naval2 || ground2) {
			return true;
		}
	} else if (ground1) {
		if (super2) {
			return false;
		}
		if (aircraft2 || naval2) {
			return true;
		}
	} else if (aircraft1) {
		if (super2 || ground2) {
			return false;
		}
		if (naval2) {
			return true;
		}
	} else if (naval1) {
		if (super2 || ground2 || aircraft2) {
			return false;
		}
	}
	// Same group: the lower tech level, the lower cost, then the names.
	if (type1->TechLevel < type2->TechLevel) { // +0x634
		return true;
	}
	if (type1->TechLevel > type2->TechLevel) {
		return false;
	}
	int const cost1 = type1->GetActualCost(HouseClass::CurrentPlayer); // slot 33
	int const cost2 = type2->GetActualCost(HouseClass::CurrentPlayer);
	if (cost1 < cost2) {
		return true;
	}
	if (cost1 > cost2) {
		return false;
	}
	return WideCompare(type1->UIName, type2->UIName) <= 0; // +0x60; 0x7CA5D3
}

// gamemd 0x6A8710 StripClass::AddCameo(AbstractType, int) (?)
void StripClass::AddCameo(AbstractType kind, int index)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma3 Whiteboy fix (Ares 0.3): the same through a list without
		// the 75.
		if (Library::Gamma3::Add_Cameo(*this, kind, index)) {
			return;
		}
	}
	++CameoCount; // +0x54
	if (CameoCount <= 0) {
		return;
	}
	// The slot just past the old end is asked too (it holds what the
	// memory held: an empty slot sorts after everything). Past the 75th
	// the slots are read and written past the array (in the next strip or
	// the sidebar's fields), as in the original; they are reached through
	// the array's address so that the compiler keeps those accesses.
	BuildType * const cameos = Cameos; // +0x58
	int slot = 0;
	while (!BuildType::SortsBefore(kind, index, cameos[slot].ItemType, cameos[slot].ItemIndex)) { // 0x6A8420
		++slot;
		if (slot >= CameoCount) {
			// No place found: the count stays up (kept).
			return;
		}
		if constexpr (Fixes::Enabled) {
			// FIX StripCameoPast75: the executable reads the slot past the
			// 75th (in the next strip or the sidebar's fields); this gives
			// the cameo no place.
			if (slot >= 75) {
				return;
			}
		}
	}
	// The slots from `slot` move down one; when the strip held 75 already
	// the last one is written past the array, as in the original.
	int last = CameoCount - 1;
	if constexpr (Fixes::Enabled) {
		// FIX StripCameoPast75: the executable moves the 75th slot past the
		// array when the strip held 75 already; this drops it.
		last = last < 75 ? last : 74;
	}
	for (int i = last; i > slot; --i) {
		cameos[i] = cameos[i - 1]; // 0x34 bytes
	}
	BuildType & cameo = cameos[slot]; // +0x58 + slot * 0x34
	cameo.ItemType = kind;   // +0x04
	cameo.ItemIndex = index; // +0x00
	if (kind == AbstractType::BuildingType) {
		// The int result, the type's BuildCat, is the word at +0x08.
		cameo.IsAlt = ObjectTypeClass::IsBuildCat5(kind, index); // 0x5004E0
	}
	cameo.CurrentFactory = nullptr;                      // +0x0C
	cameo.unknown_10 = 0;                                // +0x10
	cameo.Progress.Value = 0;                            // +0x14
	cameo.Progress.Rate = 0;                             // +0x28
	cameo.Progress.Timer.StartTime = Unsorted::CurrentFrame; // +0x1C
	// +0x20 (Timer.Clock) gets an uninitialized stack word in the
	// original; it carries no data and is left as it is.
	cameo.Progress.Timer.TimeLeft = 0;                   // +0x24
	cameo.FlashEndFrame = 0;                             // +0x30
	// HasChanged (+0x18) and Step (+0x2C) are not touched.
}

// gamemd 0x6AC430 SidebarClass::VisibleCameoSlots() (?)
int SidebarClass::VisibleCameoSlots()
{
	int const top = ScenarioClass::Instance->PlayerSideIndex != 0 ? 0x12 : 0x1A; // 0xA8B230; +0x34B8
	int const height = DSurface::SidebarBounds.Height - StripTop - top - 7 + DSurface::SidebarBounds.Y; // 0x886F9C, 0xB0B4F8, 0x886F94
	return height / 50 * 2;
}

// gamemd 0x6A6A00 SidebarClass::Scroll(bool, int)
bool SidebarClass::Scroll(bool up, int tab)
{
	if (Unsorted::WSDialogCount != 0) { // 0xA8ED8C
		return false;
	}
	if (tab == -1) {
		tab = ActiveTabIndex; // +0x539C
	}
	StripClass & strip = Tabs[tab]; // +0x1544 + tab * 0xF94
	if (up) {
		if (strip.TopRowIndex == 0) { // +0x44
			return false;
		}
		--strip.unknown_48; // +0x48
		MapClass::Instance.RedrawSidebar(0); // slot 14
		return true;
	}
	// VisibleCameoSlots inlined without its doubling: the rows.
	int const top = ScenarioClass::Instance->PlayerSideIndex != 0 ? 0x12 : 0x1A; // 0xA8B230; +0x34B8
	int const rows = (DSurface::SidebarBounds.Height - StripTop - top - 7 + DSurface::SidebarBounds.Y) / 50; // 0x886F9C, 0xB0B4F8, 0x886F94
	bool more;
	if (HouseClass::CurrentPlayer == HouseClass::Observer) { // 0xA83D4C, 0xAC1198
		more = rows / 2 + strip.TopRowIndex < ObserverRowCount; // 0x884CF8
	} else {
		more = (strip.TopRowIndex + rows) * 2 < strip.CameoCount; // +0x54
	}
	if (!more) {
		return false;
	}
	++strip.unknown_48;
	MapClass::Instance.RedrawSidebar(0);
	return true;
}

// gamemd 0x6A6AF0 SidebarClass::ScrollPage(bool, int) (?)
bool SidebarClass::ScrollPage(bool up, int tab)
{
	if (tab == -1) {
		tab = ActiveTabIndex; // +0x539C
	}
	StripClass & strip = Tabs[tab]; // +0x1544 + tab * 0xF94
	// VisibleCameoSlots inlined without its doubling: the rows (worked out
	// again for the way down, the side read once).
	bool const sideOne = ScenarioClass::Instance->PlayerSideIndex != 0; // 0xA8B230; +0x34B8
	int const rows = (DSurface::SidebarBounds.Height - StripTop - (sideOne ? 0x12 : 0x1A) - 7 + DSurface::SidebarBounds.Y)
		/ 50; // 0x886F9C, 0xB0B4F8, 0x886F94
	bool const observer = HouseClass::CurrentPlayer == HouseClass::Observer; // 0xA83D4C, 0xAC1198
	int const step = observer ? 1 : rows;
	if (up) {
		if (strip.TopRowIndex == 0) { // +0x44
			return false;
		}
		strip.unknown_48 -= static_cast<unsigned>(step); // +0x48
	} else {
		if (observer) {
			if (rows / 2 + strip.TopRowIndex >= ObserverRowCount) { // 0x884CF8
				return false;
			}
		} else if ((strip.TopRowIndex + rows) * 2 >= strip.CameoCount) { // +0x54
			return false;
		}
		strip.unknown_48 += static_cast<unsigned>(step);
	}
	MapClass::Instance.RedrawSidebar(0); // slot 14 (+0x38) of `this`
	return true;
}

// gamemd 0x6A6610 SidebarClass::UpdateScrollButtons() (?)
void SidebarClass::UpdateScrollButtons()
{
	int const slots = VisibleCameoSlots(); // inlined
	bool more;
	if (HouseClass::CurrentPlayer == HouseClass::Observer) { // 0xA83D4C, 0xAC1198
		more = ObserverRowCount * 4 > slots; // 0x884CF8
	} else {
		more = Tabs[ActiveTabIndex].CameoCount > slots; // +0x1598 + tab * 0xF94
	}
	if (more) {
		EnableButton(InitialValues::g_b0b328);
		EnableButton(InitialValues::g_b0b408);
	} else {
		DisableButton(InitialValues::g_b0b328);
		DisableButton(InitialValues::g_b0b408);
	}
}

// gamemd 0x6A7590 SidebarClass::SetTab(int)
void SidebarClass::SetTab(int tab)
{
	if (tab == ActiveTabIndex) { // +0x539C
		return;
	}
	TabButtons[ActiveTabIndex].TurnOff(); // 0xB07C48 + tab * 0x60; 0x723EB0
	StripClass & old = Tabs[ActiveTabIndex];
	old.AllowedToDraw = false; // +0x1C
	for (int i = 0; i < 60; ++i) {
		DisplayClass::Instance.RemoveButton(&SelectClass::Buttons[old.Index * 60 + i]); // 0x4F4450 on 0x87F7E8; +0x38
	}
	ActiveTabIndex = tab;
	TabButtons[tab].TurnOn(); // 0x723EA0
	StripClass & shown = Tabs[ActiveTabIndex];
	shown.AllowedToDraw = true;
	int const slots = VisibleCameoSlots(); // inlined
	for (int i = 0; i < slots; ++i) {
		SelectClass & button = SelectClass::Buttons[shown.Index * 60 + i];
		button.LinkClass::Zap(); // 0x5565F0
		DisplayClass::Instance.AddButton(&button); // 0x4F4410 on 0x87F7E8
	}
	CameosChanged = true; // 0x884B8F
	UpdateScrollButtons(); // 0x6A6610
	SidebarBackgroundNeedsRedraw = true; // +0x53A7
}

// gamemd 0x6A6300 SidebarClass::AddCameo(AbstractType, int)
bool SidebarClass::AddCameo(AbstractType kind, int index)
{
	if (Unsorted::ArmageddonMode) { // 0xA8ED6B
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 SW.ShowCameo= (Ares 0.2).
		if (Library::Gamma2::Hidden_Cameo(kind, index)) {
			return false;
		}
	}
	int const firstBefore = FirstTabWithCameos(*this);
	int const tab = TabOfKind(kind, index); // GetObjectTabIdx inlined
	if (tab < 0) {
		// Memory-unsafe in the original (the strip before the first is
		// read and, when its count allows, written); here such a kind has
		// no cameo.
		return false;
	}
	StripClass & strip = Tabs[tab]; // +0x1544 + tab * 0xF94
	bool full = strip.CameoCount > 75; // 0x4B
	if constexpr (Library::Points) {
		full = full && !Library::Gamma3::Cameos_Unbounded(); // LIBRARY Gamma3 Whiteboy fix (Ares 0.3)
	}
	if (full) {
		return false;
	}
	for (int i = 0; i < strip.CameoCount; ++i) {
		BuildType * at = &strip.Cameos[i];
		if constexpr (Library::Points) {
			at = Library::Gamma3::Slot(strip, i, at); // LIBRARY Gamma3 Whiteboy fix (Ares 0.3)
		}
		if (at->ItemType == kind && at->ItemIndex == index) {
			return false;
		}
	}
	if (Unsorted::ScenarioInit == 0 && kind != AbstractType::Super) { // 0xA8E7AC; 0x1F
		VoxClass::Play("EVA_NewConstructionOptions", -1, -1); // 0x83FA64; 0x752700
	}
	strip.AddCameo(kind, index); // 0x6A8710
	strip.NeedsRedraw = true; // +0x3C
	CameosChanged = true;     // 0x884B8F
	if (FirstTabWithCameos(*this) == -1 && unknown_B0B478 != nullptr) { // 0xB0B478
		unknown_5398 = 1; // +0x5398
		unknown_5394 = 0; // +0x5394
	}
	EnableButton(TabButtons[tab]); // 0xB07C48 + tab * 0x60
	if (tab == ActiveTabIndex) {
		UpdateScrollButtons(); // 0x6A6610
	}
	// Slot 54 (+0xD8) of the map object, `this` in the original.
	TabClass::Instance.Activate(1);
	if (firstBefore == -1) {
		int const first = FirstTabWithCameos(*this);
		if (first != ActiveTabIndex) {
			// SetTab (0x6A7590) inlined, without its equality test.
			TabButtons[ActiveTabIndex].TurnOff(); // 0x723EB0
			StripClass & old = Tabs[ActiveTabIndex];
			old.AllowedToDraw = false;
			for (int i = 0; i < 60; ++i) {
				DisplayClass::Instance.RemoveButton(&SelectClass::Buttons[old.Index * 60 + i]); // 0x4F4450
			}
			ActiveTabIndex = first;
			// Memory-unsafe in the original for first == -1 (cannot happen
			// here: the strip just took a cameo).
			TabButtons[first].TurnOn(); // 0x723EA0
			StripClass & shown = Tabs[ActiveTabIndex];
			shown.AllowedToDraw = true;
			int const slots = VisibleCameoSlots(); // 0x6AC430
			for (int i = 0; i < slots; ++i) {
				SelectClass & button = SelectClass::Buttons[shown.Index * 60 + i];
				button.LinkClass::Zap(); // 0x5565F0
				DisplayClass::Instance.AddButton(&button); // 0x4F4410
			}
			CameosChanged = true;
			UpdateScrollButtons(); // 0x6A6610
			SidebarBackgroundNeedsRedraw = true; // +0x53A7
		}
	}
	SidebarNeedsRedraw = true; // +0x53A6
	MapClass::Instance.RedrawSidebar(0); // slot 14 (+0x38)
	if (tab == ActiveTabIndex) {
		ActiveStripChanged = true; // 0xB0B518
	}
	return true;
}

// gamemd 0x6AC5F0 SidebarClass::FlashCameo(TechnoTypeClass *, int) (?)
void SidebarClass::FlashCameo(TechnoTypeClass * type, int frames)
{
	// The type's index in the first of the four arrays that holds it.
	int index = -1;
	for (int i = 0; i < InfantryTypeClass::Array.Count && index < 0; ++i) { // 0xA8E348
		if (InfantryTypeClass::Array.Items[i] == type) {
			index = i;
		}
	}
	for (int i = 0; i < UnitTypeClass::Array.Count && index < 0; ++i) { // 0xA83CE0
		if (UnitTypeClass::Array.Items[i] == type) {
			index = i;
		}
	}
	for (int i = 0; i < AircraftTypeClass::Array.Count && index < 0; ++i) { // 0xA8B218
		if (AircraftTypeClass::Array.Items[i] == type) {
			index = i;
		}
	}
	for (int i = 0; i < BuildingTypeClass::Array.Count && index < 0; ++i) { // 0xA83C68
		if (BuildingTypeClass::Array.Items[i] == type) {
			index = i;
		}
	}
	if (index < 0) {
		return;
	}
	int const tab = TabOfKind(type->WhatAmI(), index); // slot 11; GetObjectTabIdx inlined
	if (tab < 0) {
		return;
	}
	StripClass & strip = Tabs[tab];
	int bound = 75; // 0x4B, not CameoCount
	if constexpr (Library::Points) {
		bound = Library::Gamma3::Flash_Bound(strip); // LIBRARY Gamma3 Whiteboy fix (Ares 0.3)
	}
	for (int i = 0; i < bound; ++i) {
		BuildType * at = &strip.Cameos[i];
		if constexpr (Library::Points) {
			at = Library::Gamma3::Slot(strip, i, at); // LIBRARY Gamma3 Whiteboy fix (Ares 0.3)
		}
		if (at->ItemIndex == index) { // the kind is not compared (kept)
			at->FlashEndFrame = Unsorted::CurrentFrame + frames; // +0x30
			break;
		}
	}
	unknown_53A0 = Unsorted::CurrentFrame + 1 + frames; // +0x53A0
}

// gamemd 0x6A7D70 SidebarClass::Activate(int)
bool SidebarClass::Activate(int control)
{
	bool const old = IsSidebarActive; // +0x53A5
	int const mode = SessionClass::Instance.GameMode; // 0xA8B238
	if ((Unsorted::RecordingFlag & 2) != 0 && mode != 0 && mode != 5) { // 0xA8D5F8
		return old; // quirk kept: the old state, not whether it changed
	}
	if (control == -1) {
		IsSidebarActive = !old;
	} else {
		IsSidebarActive = control == 1;
	}
	bool const changed = IsSidebarActive != old;
	if (!changed) {
		return changed;
	}
	// On the map object (`this`), the same object as RadarClass::Instance.
	RadarClass::Instance.ListButtons(IsSidebarActive); // 0x652E50
	// Slots 12 and 13 (+0x30, +0x34) of the map object are GScreenClass's
	// AddButton (0x4F4410) and RemoveButton (0x4F4450); slot 14 (+0x38)
	// the redraw request (MapClass::RedrawSidebar).
	auto const list = [](GadgetClass & gadget) {
		gadget.LinkClass::Zap(); // 0x5565F0
		DisplayClass::Instance.AddButton(&gadget);
	};
	if (IsSidebarActive) {
		InitGUI(); // slot 34 (+0x88)
		SidebarNeedsRedraw = true; // +0x53A6
		list(InitialValues::g_b07df8);                          // 0xB07DF8
		list(InitialValues::SidebarClass_ToggleRepairButton);   // 0xB0B3A0
		for (ShapeButtonClass & button : TabButtons) {          // 0xB07C48 .. 0xB07DC8
			button.LinkClass::Zap();
			button.IsPressed = false; // +0x2C
			DisplayClass::Instance.AddButton(&button);
		}
		list(InitialValues::g_b0b328); // 0xB0B328, called directly
		list(InitialValues::g_b0b408); // 0xB0B408, called directly
		list(SBGadgetClass::Instance);  // 0xB07E58
		list(RTacticalClass::Instance); // 0xB04A10
		for (int i = 0; i < 4; ++i) {
			Tabs[i].TopRowIndex = 0; // +0x1544 + i * 0xF94 + 0x44
			if (Tabs[i].CameoCount > 0) { // +0x54
				TabButtons[i].GadgetClass::Enable(); // 0x4E1450, called directly
			}
		}
		TabButtons[ActiveTabIndex].TurnOn(); // +0x539C; 0x723EA0
		StripClass & shown = Tabs[ActiveTabIndex];
		shown.AllowedToDraw = true; // +0x1C
		int const slots = VisibleCameoSlots(); // 0x6AC430 inlined
		for (int i = 0; i < slots; ++i) {
			list(SelectClass::Buttons[shown.Index * 60 + i]); // 0xB07E80; +0x38
		}
		CameosChanged = true;  // 0x884B8F
		UpdateScrollButtons(); // 0x6A6610
		MapClass::Instance.RedrawSidebar(2);
		return changed;
	}
	Game::StopInGameMovies(); // 0x5BF450
	DisplayClass::Instance.RemoveButton(&InitialValues::g_b07df8);
	DisplayClass::Instance.RemoveButton(&InitialValues::SidebarClass_ToggleRepairButton);
	DisplayClass::Instance.RemoveButton(&SBGadgetClass::Instance);
	for (ShapeButtonClass & button : TabButtons) {
		DisplayClass::Instance.RemoveButton(&button);
	}
	DisplayClass::Instance.RemoveButton(&InitialValues::g_b0b328);
	DisplayClass::Instance.RemoveButton(&InitialValues::g_b0b408);
	StripClass const & shown = Tabs[ActiveTabIndex];
	for (int i = 0; i < 60; ++i) {
		DisplayClass::Instance.RemoveButton(&SelectClass::Buttons[shown.Index * 60 + i]); // 0x4F4450, called directly
	}
	DisplayClass::Instance.RemoveButton(&RTacticalClass::Instance);
	MapClass::Instance.RedrawSidebar(2);
	return changed;
}

int TabClass::AttackMoveIndex = 0;   // 0xB0CD24
int TabClass::BeaconIndex = 0;       // 0xB0CB3C
int TabClass::CheerIndex = 0;        // 0xB0C1B8
int TabClass::DeployIndex = 0;       // 0xB0CB20
int TabClass::GuardIndex = 0;        // 0xB0CB68
int TabClass::PlanningModeIndex = 0; // 0xB0CC1C
int TabClass::StopIndex = 0;         // 0xB0CB6C
int TabClass::Team01Index = 0;       // 0xB0CC20
int TabClass::Team02Index = 0;       // 0xB0CC28
int TabClass::Team03Index = 0;       // 0xB0CD28
int TabClass::TypeSelectIndex = 0;   // 0xB0CB38

namespace {

// The command button whose index is `index`: ShapeButtonClass::GetButton
// (0x6CFD40) as the callers here have it inlined. Modelling: the original
// reads ButtonSlots[index] unchecked, and the constructor stores -1 for a
// name it does not find, which would read the word before the slots (a
// global the host does not lay out as the executable does); here an index
// outside the slots names no button. No mod sees it: the names come from
// the executable's own table and none is missing from it.
ShapeButtonClass * CommandButton(int index)
{
	if (index < 0 || index >= ShapeButtonClass::SlotCount) {
		return nullptr;
	}
	int const slot = ShapeButtonClass::ButtonSlots[index]; // 0xB0CB78
	if (slot >= 0 && slot < 25) {
		return &ShapeButtonClass::Buttons[slot]; // 0xB0C1C0 + slot * 0x60
	}
	return nullptr;
}

// A tip for `button` with `text` as ShapeButtonClass::SetToolTip (0x6D09C0)
// has it, inlined: a cleared ToolTip (0x6D1810) with the button's id and
// rectangle, the button's old tip removed (0x724730), the new one added
// (0x724580). Nothing for no button.
void AddTip(ShapeButtonClass * button, char const * text)
{
	if (button == nullptr) {
		return;
	}
	ToolTip tip;
	tip.GadgetID = button->ID;                      // +0x24
	tip.Bounds = RectangleStruct{button->X, button->Y, button->Width, button->Height}; // +0x0C..+0x18
	tip.Text = text;
	ToolTipManager::GameInstance->Remove(tip.GadgetID); // 0x887368
	ToolTipManager::GameInstance->Add(tip);
}

} // namespace

// gamemd 0x6D04F0 TabClass::Activate(int)
bool TabClass::Activate(int control)
{
	bool const changed = SidebarClass::Activate(control); // 0x6A7D70
	if (!changed) {
		return changed;
	}
	if (IsSidebarActive) { // +0x53A5
		if (ThumbActive) { // +0x5544
			AddCommandButtons(); // 0x6D1200
			MapClass::Instance.RedrawSidebar(2); // slot 14 (+0x38)
			return changed;
		}
		DisplayClass::Instance.AddButton(&InitialValues::g_b0cc40); // slot 12 (+0x30); 0xB0CC40
		// The tip by hand (the button's address is tested for null first,
		// as SetToolTip's caller would); its last byte cleared.
		ToolTip tip;
		tip.GadgetID = InitialValues::g_b0cc40.ID; // 0xB0CC64
		tip.Bounds = RectangleStruct{InitialValues::g_b0cc40.X, InitialValues::g_b0cc40.Y, InitialValues::g_b0cc40.Width, InitialValues::g_b0cc40.Height};
		tip.Text = "Tip:ThumbClosed"; // 0x842838
		tip.Unknown_18 = false;
		ToolTipManager::GameInstance->Remove(tip.GadgetID);
		ToolTipManager::GameInstance->Add(tip);
		MapClass::Instance.RedrawSidebar(2);
		return changed;
	}
	if (ThumbActive) {
		for (ShapeButtonClass & button : ShapeButtonClass::Buttons) { // 0xB0C1C0 .. 0xB0CB20
			DisplayClass::Instance.RemoveButton(&button); // slot 13 (+0x34)
		}
		DisplayClass::Instance.RemoveButton(&InitialValues::g_b0ccb0); // 0xB0CCB0
		for (int const slot : ShapeButtonClass::ButtonSlots) { // 0xB0CB78 .. 0xB0CBDC
			if (slot >= 0 && slot < 25) {
				ToolTipManager::GameInstance->Remove(ShapeButtonClass::Buttons[slot].ID); // +0x24
			}
		}
		ToolTipManager::GameInstance->Remove(0xF0);
		MapClass::Instance.RedrawSidebar(2);
		return changed;
	}
	DisplayClass::Instance.RemoveButton(&InitialValues::g_b0cc40);
	ToolTipManager::GameInstance->Remove(0xF1);
	MapClass::Instance.RedrawSidebar(2);
	return changed;
}

SHPStruct * TabClass::CommandButtonShapes[25] = {}; // 0xB0C148
int TabClass::CommandButtonY = 0;                    // 0xB0CC24
int TabClass::CommandButtonStep = 0;                 // 0xB0CC38

// gamemd 0x6D0FD0 TabClass::LayoutCommandButtons() (?)
void TabClass::LayoutCommandButtons()
{
	(void)this;
	for (ShapeButtonClass & button : ShapeButtonClass::Buttons) { // 0xB0C1C0 .. 0xB0CB20
		button.SetShape(nullptr, 0, 0); // 0x69DE00
	}
	RectangleStruct const & bar = *unknown_B0FC64;    // 0xB0FC64
	int const barRight = bar.Width + bar.X;
	for (int i = 0; i < ShapeButtonClass::SlotCount; ++i) {
		int const slot = ShapeButtonClass::ButtonSlots[i]; // 0xB0CB78
		if (slot < 0 || slot >= 25) {
			continue;
		}
		ShapeButtonClass & button = ShapeButtonClass::Buttons[slot];
		RectangleStruct const & cell = *unknown_B0FC68; // 0xB0FC68
		int const x = slot * CommandButtonStep + cell.X;
		if (cell.Width + x > barRight) {
			continue;
		}
		button.ID = i + 0xD6;                     // +0x24
		button.Drawer = FileSystem::SIDEBAR_PAL;  // +0x50; 0x87F6CC
		button.IsOn = false;                      // +0x2D
		button.ToggleType = 0;                    // +0x30
		button.Flags = 5;                         // +0x20
		button.SetPosition(x, CommandButtonY);    // slot 25
		button.SetShape(CommandButtonShapes[i], 0, 0); // slot 34
	}
	if (ShapeButtonClass * const planning = CommandButton(PlanningModeIndex)) { // 0xB0CC1C
		planning->ToggleType = 1;  // +0x30
		planning->UseFlash = true; // +0x40
	}
	for (int index = Team01Index; index <= Team03Index; ++index) { // 0xB0CC20, 0xB0CD28
		if (ShapeButtonClass * const team = CommandButton(index)) {
			team->Flags = 0x55;
		}
	}
}

// gamemd 0x6D03A0 TabClass::Init_IO()
void TabClass::Init_IO()
{
	SidebarClass::Init_IO(); // 0x6A5310
	if (Unsorted::ArmageddonMode || !IsArtLoaded()) { // 0xA8ED6B; 0x72F430
		return;
	}
	LayoutCommandButtons(); // 0x6D0FD0
	SHPStruct * const shape = static_cast<SHPStruct *>(unknown_B0FA90); // 0xB0FA90, read once for both
	// The open thumb. The rectangle is copied whole; only its corner is
	// used.
	ShapeButtonClass & open = InitialValues::g_b0ccb0; // 0xB0CCB0
	open.ID = 0xF0;                           // +0x24
	open.Drawer = FileSystem::SIDEBAR_PAL;    // +0x50; 0x87F6CC
	open.IsOn = false;                        // +0x2D
	open.ToggleType = 0;                      // +0x30
	open.Flags = 5;                           // +0x20
	RectangleStruct const openPlace = *unknown_B0FC60; // 0xB0FC60
	open.GadgetClass::SetPosition(openPlace.X, openPlace.Y); // 0x4E1A20, called directly
	open.ShapeButtonClass::SetShape(shape, 0, 0);            // 0x69DE00, called directly
	// The closed thumb.
	ShapeButtonClass & closed = InitialValues::g_b0cc40; // 0xB0CC40
	closed.ID = 0xF1;
	closed.Drawer = FileSystem::SIDEBAR_PAL;
	closed.IsOn = false;
	closed.ToggleType = 0;
	closed.Flags = 5;
	RectangleStruct const closedPlace = *unknown_B0FC64; // 0xB0FC64
	closed.GadgetClass::SetPosition(closedPlace.X, closedPlace.Y);
	closed.ShapeButtonClass::SetShape(shape, 0, 0);
}

// gamemd 0x72F430 TabClass::IsArtLoaded() (?)
bool TabClass::IsArtLoaded()
{
	return unknown_B0FC0C; // 0xB0FC0C
}

namespace {

// Whether `house` gets a row of the diplomacy table: a human player's
// house that is not the observer and whose country is not
// MultiplayPassive (Init_IO's two inline walks).
bool TakesDiplomacyRow(HouseClass const * house)
{
	return house != nullptr
		&& !house->Type->MultiplayPassive  // +0x34; +0x1A6 compared with 1
		&& house != HouseClass::Observer   // 0xAC1198
		&& house->IsHumanPlayer;           // +0x1EC
}

// The house of row `row` (0-based) of the diplomacy table: the row-th
// house of HouseClass::Array that TakesDiplomacyRow, or null.
HouseClass * DiplomacyHouse(int row)
{
	int seen = 0;
	for (int i = 0; i < HouseClass::ArrayCount; ++i) { // 0xA80238
		HouseClass * const house = HouseClass::ArrayItems[i]; // 0xA8022C
		if (!TakesDiplomacyRow(house)) {
			continue;
		}
		if (seen == row) {
			return house;
		}
		++seen;
	}
	return nullptr;
}

// A shape button of the sidebar made ready as Init_IO has it: drawn on
// the sidebar surface through SIDEBAR_PAL, ID `id`, sticky.
void ReadyButton(ShapeButtonClass & button, unsigned id)
{
	button.IsSticky = true;                     // +0x1D
	button.ID = id;                             // +0x24
	button.UseSidebarSurface = true;            // +0x4C
	button.Drawer = FileSystem::SIDEBAR_PAL;    // +0x50; 0x87F6CC
}

// The toggles' part: drawn at -480, 0 (the sidebar surface's corner on a
// 640-wide screen; InitGUI moves it), off, of toggle type `type`,
// flashing.
void ReadyToggle(ShapeButtonClass & button, unsigned id, int type)
{
	ReadyButton(button, id);
	button.DrawPosition = Point2D{-480, 0}; // +0x44 (0xFFFFFE20), +0x48
	button.IsOn = false;                    // +0x2D
	button.ToggleType = type;               // +0x30
	button.UseFlash = true;                 // +0x40
}

} // namespace

// gamemd 0x6A5310 SidebarClass::Init_IO()
void SidebarClass::Init_IO()
{
	// PowerClass's entry of slot 8 is the radar layer's, called directly.
	RadarClass::Instance.Init_IO(); // 0x653010 on the map object
	SetSideLayout();     // 0x6A5090
	PlaceSidebar(false); // 0x6A5130
	if (Unsorted::ArmageddonMode) { // 0xA8ED6B
		return; // unknown_550C is left as it was
	}

	ShapeButtonClass & repair = InitialValues::SidebarClass_ToggleRepairButton; // 0xB0B3A0
	repair.X = RepairButtonX; // 0xB0B3AC; 0xB0B4DC
	repair.Y = RepairButtonY; // 0xB0B3B0; 0xB0B4E0
	ReadyToggle(repair, 0x65, 1);
	repair.StopFlashing(); // 0x69DFF0

	ShapeButtonClass & sell = InitialValues::g_b07df8; // 0xB07DF8
	sell.X = SellButtonOffset + repair.X; // 0xB0B4E4; the stored X read back
	sell.Y = repair.Y;
	ReadyToggle(sell, 0x66, 1);
	sell.StopFlashing();

	for (int i = 0; i < 4; ++i) {
		ShapeButtonClass & tab = TabButtons[i]; // 0xB07C48, 0x60 bytes each
		tab.X = TabButtonSpacing * i + TabButtonX; // 0xB0B4F0, 0xB0B4E8
		tab.Y = TabButtonY;                        // 0xB0B4EC
		ReadyToggle(tab, 0xCB + i, 2);
		tab.GadgetClass::Disable(); // 0x4E1460, called directly
		tab.StopFlashing();
	}

	ShapeButtonClass & down = InitialValues::g_b0b328; // 0xB0B328
	ReadyButton(down, 0xC9);
	down.Flags = 0x55; // +0x20
	down.StopFlashing();
	ShapeButtonClass & up = InitialValues::g_b0b408; // 0xB0B408
	ReadyButton(up, 0xC8);
	up.Flags = 0x55;
	up.StopFlashing();

	for (int i = 0; i < 4; ++i) {
		StripClass & strip = Tabs[i]; // +0x1544, 0xF94 bytes each
		strip.Location = Point2D{CameoX, StripTop};               // +0x20; 0xB0B4F4, 0xB0B4F8
		strip.Bounds = RectangleStruct{0, 0, 0x3C, StripHeight};  // +0x28; 0xB0B504
		strip.Init_IO(i); // 0x6A8220
	}

	InitGUI();          // slot 34 (+0x88)
	PlaceSidebar(true); // 0x6A5130
	if (IsSidebarActive) { // +0x53A5
		// Slot 54 (+0xD8) of the map object, `this` in the original.
		TabClass::Instance.Activate(0); // 0x6D04F0
		TabClass::Instance.Activate(1);
	}

	DiplomacyNumHouses = 0; // +0x5510
	int const mode = SessionClass::Instance.GameMode; // 0xA8B238
	if (mode == 3 || mode == 4) {
		DiplomacyHouses[0] = DiplomacyHouse(0); // +0x53AC
		// The rows are indexed by DiplomacyNumHouses, read anew for each
		// store in the executable.
		while (DiplomacyHouses[DiplomacyNumHouses] != nullptr) {
			int const row = DiplomacyNumHouses;
			HouseClass * const house = DiplomacyHouses[row];
			unsigned kills = 0; // the sum wraps as the executable's does
			for (int k = 0; k < 20; ++k) {
				kills += static_cast<unsigned>(house->KilledUnitsOfHouses[k]); // +0x53E4
			}
			for (int k = 0; k < 20; ++k) {
				kills += static_cast<unsigned>(house->KilledBuildingsOfHouses[k]); // +0x5438
			}
			DiplomacyKills[row] = static_cast<int>(kills); // +0x53CC
			DiplomacyOwned[row] = static_cast<int>(static_cast<unsigned>(house->OwnedAircraft) // +0x2F8
				+ static_cast<unsigned>(house->OwnedInfantry)    // +0x2F4
				+ static_cast<unsigned>(house->OwnedBuildings)   // +0x2F0
				+ static_cast<unsigned>(house->OwnedUnits));     // +0x2E8; +0x53EC
			long const money = house->Available_Money(); // IHouse slot 6 (+0x18) on +0x24
			DiplomacyPowerDrain[row] = money < 0 ? 0 : static_cast<int>(money); // +0x540C
			// The executable also tests for a null house (Grey) first; the
			// loop has none. The observer never has a row: its branch is
			// kept but not reached.
			ColorScheme * color;
			if (house == HouseClass::Observer) {
				color = ColorScheme::Find("LightGrey", 1); // 0x836ECC; 0x68CA50
			} else if (house->Defeated) { // +0x1F5
				color = ColorScheme::Find("Grey", 1); // 0x822728
			} else {
				color = ColorScheme::Array.Items[house->ColorSchemeIndex]; // 0xB054D4; +0x16054
			}
			DiplomacyColors[row] = color; // +0x542C
			unknown_544C[row] = 0;
			unknown_546C[row] = 0;
			unknown_548C[row] = 0;
			unknown_54AC[row] = 0;
			unknown_54CC[row] = 0;
			unknown_54EC[row] = 0;
			if (SessionClass::Instance.GameMode == 4) { // read again
				WOL::TLadder * const ladder = WOL::FindLadder(house->UIName); // +0x1602A; 0x77DA50
				if (ladder != nullptr) {
					unknown_544C[row] = static_cast<int>(ladder->rung); // +0x1C
					unknown_546C[row] = ladder->points;      // +0x10
					unknown_548C[row] = ladder->wins;        // +0x08
					unknown_54AC[row] = ladder->losses;      // +0x0C
					unknown_54CC[row] = ladder->disconnects; // +0x20
					unknown_54EC[row] = ladder->win_streak;  // +0x30
					delete ladder; // 0x7C8B3D
				}
			}
			++DiplomacyNumHouses;
			HouseClass * const next = DiplomacyHouse(DiplomacyNumHouses);
			if (DiplomacyNumHouses < 8) {
				DiplomacyHouses[DiplomacyNumHouses] = next;
				continue;
			}
			// Quirk kept: the eighth row's search for a ninth house stores
			// one past DiplomacyHouses, in DiplomacyKills[0]: 0 without a
			// ninth (so an eight-player game shows the first player's kills
			// as 0), the house's address (its low 32 bits) with one.
			DiplomacyKills[0] = static_cast<int>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(next)));
			break;
		}
	}
	unknown_550C = 0; // +0x550C
}

// gamemd 0x6D1200 TabClass::AddCommandButtons() (?)
void TabClass::AddCommandButtons()
{
	(void)this;
	for (ShapeButtonClass & button : ShapeButtonClass::Buttons) { // 0xB0C1C0 .. 0xB0CB20
		button.Zap();                                 // slot 8
		DisplayClass::Instance.AddButton(&button);    // slot 12 (+0x30)
	}
	DisplayClass::Instance.AddButton(&InitialValues::g_b0ccb0); // 0xB0CCB0
	// SetToolTip inlined for the first four, with GetButton inlined for
	// the next two; the last six call both.
	AddTip(CommandButton(AttackMoveIndex), "Tip:AttackMove"); // 0x8428DC
	AddTip(CommandButton(BeaconIndex), "Tip:Beacon");         // 0x8428D0
	AddTip(CommandButton(CheerIndex), "Tip:Cheer");           // 0x8428C4
	AddTip(CommandButton(DeployIndex), "Tip:Deploy");         // 0x8428B8
	ShapeButtonClass::SetToolTip(CommandButton(GuardIndex), "Tip:Guard");                 // 0x6D09C0; 0x8428AC
	ShapeButtonClass::SetToolTip(CommandButton(PlanningModeIndex), "Tip:PlanningMode");   // 0x842898
	ShapeButtonClass::SetToolTip(ShapeButtonClass::GetButton(StopIndex), "Tip:Stop");     // 0x6CFD40; 0x84288C
	ShapeButtonClass::SetToolTip(ShapeButtonClass::GetButton(Team01Index), "Tip:Team01"); // 0x842880
	ShapeButtonClass::SetToolTip(ShapeButtonClass::GetButton(Team02Index), "Tip:Team02"); // 0x842874
	ShapeButtonClass::SetToolTip(ShapeButtonClass::GetButton(Team03Index), "Tip:Team03"); // 0x842868
	ShapeButtonClass::SetToolTip(ShapeButtonClass::GetButton(TypeSelectIndex), "Tip:TypeSelect"); // 0x842858
	ShapeButtonClass::SetToolTip(&InitialValues::g_b0ccb0, "Tip:ThumbOpen"); // 0x842848
}

// gamemd 0x6AACB0 SelectClass::SelectClass()
// ControlClass's constructor (0x48E520) with (0, 0, 0, 0x3C, 0x30, 0x19,
// false), Strip (+0x2C) and Slot (+0x30) cleared, the vtable 0x7F2FCC.
SelectClass::SelectClass()
	: ControlClass(0, 0, 0, 0x3C, 0x30, 0x19, false)
{
	Strip = nullptr; // +0x2C
	Slot = 0;        // +0x30
}

// gamemd 0x6A4C10 SBGadgetClass::Instance initializer (?)
// gamemd 0x6A4C40 SBGadgetClass::Instance exit routine (?)
SBGadgetClass SBGadgetClass::Instance; // 0xB07E58

// gamemd 0x6A4E40 SBGadgetClass::SBGadgetClass()
// GadgetClass's constructor (0x4E12F0) with (0, 0, 1, 1, LeftUp, false),
// then the vtable 0x7F2F44.
SBGadgetClass::SBGadgetClass()
	: GadgetClass(0, 0, 1, 1, static_cast<unsigned>(GadgetFlag::LeftUp), false)
{
}

// gamemd 0x6AC7A0 SBGadgetClass::~SBGadgetClass()
SBGadgetClass::~SBGadgetClass() = default;

// gamemd 0x6ABA40 SBGadgetClass::Action(unsigned int, unsigned int *, KeyModifier) (?)
bool SBGadgetClass::Action(unsigned flags, unsigned * key, KeyModifier modifier)
{
	(void)flags;
	(void)key;
	(void)modifier;
	DisplayClass::Instance.UpdateCursor(0, false); // 0x5BDC80 on the map object
	return true;
}

// gamemd 0x6AC780 SelectClass::~SelectClass()
SelectClass::~SelectClass() = default;

// gamemd 0x6AB990 SelectClass::OnMouseEnter()
void SelectClass::OnMouseEnter()
{
	ToolTipManager::GameInstance->SaveTimerDelay(); // 0x887368; 0x724530
	ToolTipManager::GameInstance->SetTimerDelay(0); // 0x724520
	IsMouseOver = true;         // +0x34
	Strip->NeedsRedraw = true;  // +0x2C; +0x3C
	MapClass::Instance.RedrawSidebar(0); // 0x4F42F0
	SidebarClass::CameosChanged = true;      // 0x884B8F
	SidebarClass::ActiveStripChanged = true; // 0xB0B518
}

// gamemd 0x6AB9E0 SelectClass::OnMouseLeave()
void SelectClass::OnMouseLeave()
{
	ToolTipManager::GameInstance->RestoreTimeDelay(); // 0x724540
	IsMouseOver = false;
	Strip->NeedsRedraw = true;
	MapClass::Instance.RedrawSidebar(0);
	SidebarClass::CameosChanged = true;
	SidebarClass::ActiveStripChanged = true;
}

#include "game/gameoptionsclass.h"
#include "platform/windowops.h"
#include "ui/wwmouseclass.h"

// gamemd 0x6A70E0 SidebarClass::BlitSidebar(bool)
// From the disassembly (the pseudocode loses the stack rectangles).
void SidebarClass::BlitSidebar(bool full)
{
	do {
		if (!IsSidebarActive || !Game::IsActive || !Game::ScenarioStarted) { // +0x53A5; 0xA8E9A0; 0xA8ED5C
			break;
		}
		// Without a handler the platform shim writes nothing; the corner
		// is then (0, 0) here.
		LTRBStruct client{0, 0, 0, 0};
		Platform::Get_Client_Rect(Game::hWnd, &client); // 0x7E14C4; 0xB73550
		Point2D corner{client.Left, client.Top};
		Platform::Client_To_Screen(Game::hWnd, &corner); // 0x7E14B8
		int const shift = GameOptionsClass::Instance.SidebarMode ? DSurface::ViewBounds.Width : 0; // 0xA8EB7C; 0x886FA8
		// The radar's rectangle, the map object's +0x120C by its address.
		RectangleStruct const & radar = RadarClass::Instance.unknown_rect_120C; // 0x8809F4
		bool const radarEmpty = radar.X == InitialValues::g_b07dc8 && radar.Y == InitialValues::g_b07dcc // 0xB07DC8
			&& radar.Width == InitialValues::g_b07dd0 && radar.Height == InitialValues::g_b07dd4;
		Surface * const sidebar = DSurface::Sidebar;   // 0x887300
		Surface * const primary = DSurface::Primary;   // 0x887308
		int const width = DSurface::SidebarBounds.Width; // 0x886F98
		if (!ActiveStripChanged && !full) { // 0xB0B518
			ActiveStripChanged = false;
			if (radarEmpty) {
				if (!unknown_bool_53A8) { // +0x53A8
					break;
				}
				WWMouseClass::Instance->func_3C(sidebar, true); // 0x887640; slot 15
				RectangleStruct const to{corner.X + shift, corner.Y, width, 0x10};
				RectangleStruct const from{0, 0, width, 0x10};
				primary->CopyFromPart(&to, sidebar, &from, false, true); // slot 2
				unknown_bool_53A8 = false;
				MapClass::SidebarCursorPending = true; // 0xB0B519
				break;
			}
		} else {
			ActiveStripChanged = true;
		}
		WWMouseClass::Instance->func_3C(sidebar, true);
		if (radarEmpty && !full) {
			if (unknown_bool_53A8) {
				RectangleStruct const to{corner.X + shift, corner.Y, width, 0x10};
				RectangleStruct const from{0, 0, width, 0x10};
				primary->CopyFromPart(&to, sidebar, &from, false, true);
				unknown_bool_53A8 = false;
			}
			int const top = DSurface::SidebarBounds.Y; // 0x886F94
			RectangleStruct const from{0, top, width, DSurface::SidebarBounds.Height}; // 0x886F9C
			RectangleStruct const to{corner.X + shift, top + corner.Y, width, sidebar->GetHeight() - top}; // slot 32
			primary->CopyFromPart(&to, sidebar, &from, false, true);
		} else if (!ActiveStripChanged) {
			RectangleStruct const to{shift + radar.X + corner.X, radar.Y + corner.Y, radar.Width, radar.Height};
			primary->CopyFromPart(&to, sidebar, &radar, false, true);
		} else {
			RectangleStruct whole;
			RectangleStruct const * const rect = sidebar->GetRect(&whole); // slot 30
			RectangleStruct const from{0, 0, rect->Width, rect->Height};
			RectangleStruct const to{corner.X + shift, corner.Y, rect->Width, rect->Height};
			primary->CopyFromPart(&to, sidebar, &from, false, true);
		}
		MapClass::SidebarCursorPending = true;
	} while (false);
	ActiveStripChanged = false;
}

#include "abstract/abstractclass.h"
#include "audio/vocclass.h"
#include "event/eventclass.h"
#include "factory/factoryclass.h"
#include "house/houseclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "super/superclass.h"

namespace {

// GUIBuildSound at full volume in the middle (0x750920 with panning
// 0x2000, 1.0f and no controller), as every branch of the click plays it.
void PlayBuildSound()
{
	VocClass::PlayGlobal(RulesClass::Instance->GUIBuildSound, 0x2000, 1.0f, nullptr); // 0x8871E0; +0x18C
}

// EventClass::OutList.Add, inlined after every event the click makes
// (0xA802C8 count, 0xA802D0 tail, 0xA802D4 events, 0xA83A54 times): a full
// queue drops the event.
void Queue(EventClass const & event)
{
	EventClass::OutList.Add(event);
}

// The progress stage started anew at `rate` (inlined): its value is set
// by the caller, the rate and the time left both `rate`, the timer
// started this frame. Timer.Clock gets an uninitialized stack word in the
// original; it carries no data and is left as it is.
void StartProgress(StageClass & progress, int rate)
{
	progress.Rate = rate;                               // +0x14
	progress.Timer.StartTime = Unsorted::CurrentFrame;  // +0x08; 0xA8ED84
	progress.Timer.TimeLeft = rate;                     // +0x10
}

} // namespace

// gamemd 0x6AAD00 SelectClass::Action(unsigned, unsigned *, KeyModifier)
bool SelectClass::Action(unsigned flags, unsigned * key, KeyModifier modifier)
{
	StripClass * const strip = Strip; // +0x2C
	if (strip == nullptr) {
		return true;
	}
	DisplayClass & display = DisplayClass::Instance; // the Map object 0x87F7E8
	HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	int const index = Slot + strip->TopRowIndex * 2; // +0x30, +0x44
	// The original reads the slot's item before testing the index against
	// the count; past the 75 cameos that read is outside the strip. The
	// values matter only for an index below the count, so nothing is read
	// for one past the array here.
	bool inStrip = index >= 0 && index < 75;
	BuildType * cameo = inStrip ? &strip->Cameos[index] : nullptr; // +0x58 + index * 0x34
	if constexpr (Library::Points) {
		// LIBRARY Gamma3 Whiteboy fix (Ares 0.3): a listed cameo past the 75th.
		if (Library::Gamma3::Cameos_Unbounded() && index >= 75 && index < strip->CameoCount) {
			inStrip = true;
			cameo = &Library::Gamma3::Cameo(*strip, index);
		}
	}
	int const itemIndex = inStrip ? cameo->ItemIndex : -1;                         // +0x58
	AbstractType const kind = inStrip ? cameo->ItemType : AbstractType::None;      // +0x5C
	int const buildCat = inStrip ? cameo->IsAlt : 0;                              // +0x60, the BuildCat
	FactoryClass * const factory = inStrip ? cameo->CurrentFactory : nullptr;      // +0x64
	display.UpdateCursor(0, false); // 0x5BDC80
	bool const shift = (static_cast<int>(modifier) & 1) != 0;

	do {
		if (!inStrip || index >= strip->CameoCount) { // +0x54
			flags = 0;
			break;
		}
		if (kind == AbstractType::Special) { // 0x1F
			if (itemIndex == -1) {
				flags = 0;
				break;
			}
			if ((flags & 8) != 0) {
				flags &= ~8u;
			}
			if ((flags & 0x10) != 0) {
				display.CurrentSWTypeIndex = -1; // +0x11B8
			}
			if ((flags & 1) == 0 || static_cast<unsigned>(player->Supers.Count) <= static_cast<unsigned>(itemIndex)) { // +0x264
				break;
			}
			PlayBuildSound();
			SuperClass * const super = player->Supers.Items[itemIndex]; // +0x258
			if (!super->CanFire()) { // 0x6CC360
				// 0x6CC070 is an empty function (library.tsv: dropped).
				if constexpr (Library::Points) {
					// LIBRARY Gamma2 EVA.Impatient= (Ares 0.2).
					Library::Gamma2::Impatient(super);
				}
				break;
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 SW.ManualFire= (Ares 0.2): no cursor.
				if (Library::Gamma2::No_Manual_Fire(super->Type)) {
					break;
				}
				// LIBRARY Gamma12 SW.UseAITargeting= (Ares 3.0): no cursor; the
				// event aims as the AI would (its cell marked -1, -1).
				if (Library::Gamma12::Uses_AI_Targeting(super->Type)) {
					Queue(EventClass(player->ArrayIndex, EventType::SpecialPlace, super->Type->ArrayIndex,
						CellStruct{-1, -1}));
					break;
				}
			}
			if (player->Supers.Items[itemIndex]->Type->Action == 0) { // +0x28; +0xBC
				// No targeting: fired at once, at cell (0, 0).
				CellStruct const cell{0, 0};
				Queue(EventClass(player->ArrayIndex, EventType::SpecialPlace,
					player->Supers.Items[itemIndex]->Type->ArrayIndex, cell)); // +0x30; +0x98; 0x4C6B60
				break;
			}
			display.CurrentBuilding = nullptr;              // +0x11A4
			display.CurrentBuildingType = nullptr;          // +0x11A8
			display.CurrentBuildingOwnerArrayIndex = -1;    // +0x11AC
			display.SetActiveFoundation(nullptr);           // 0x4A8BF0
			display.SetRepairMode(0);                       // 0x4AC8C0
			display.SetSellMode(0);                         // 0x4AC660
			display.PowerToggleMode = false;                // +0x11B2
			display.PlanningMode = false;                   // +0x11B3
			display.PlaceBeaconMode = false;                // +0x11B4
			display.CurrentSWTypeIndex = itemIndex;         // +0x11B8
			MapClass::UnselectAll();                        // 0x48DC90
			if constexpr (Library::Points) {
				// LIBRARY Gamma4 EVA.SelectTarget= (Ares 0.4).
				if (char const * const line = Library::Gamma4::Select_Target_Line(super->Type, "EVA_SelectTarget")) {
					VoxClass::Play(line, -1, -1);
				}
			} else {
				VoxClass::Play("EVA_SelectTarget", -1, -1);     // 0x83FB78; 0x752700
			}
			break;
		}

		TechnoTypeClass * const type = TechnoTypeClass::GetByTypeAndIndex(kind, itemIndex); // 0x48DCD0
		if (type == nullptr) {
			flags = 0;
			break;
		}
		int const naval = type->Naval ? 1 : 0; // +0xCCE
		if ((flags & 8) != 0) {
			flags &= ~8u;
		}
		if ((flags & 0x10) != 0) {
			// A right click: hold, then cancel.
			if (factory == nullptr) {
				if (cameo->unknown_10 == 1) { // +0x68
					cameo->unknown_10 = 2;
					strip->NeedsRedraw = true; // +0x3C
					MapClass::Instance.RedrawSidebar(0); // 0x4F42F0
					PlayBuildSound();
					VoxClass::Play("EVA_OnHold", -1, -1); // 0x83FB6C
					Queue(EventClass(player->ArrayIndex, EventType::Suspend, static_cast<int>(kind), itemIndex, naval)); // 0x4C6970
				}
				FactoryClass * const primary = player->GetPrimaryFactory(kind, type->Naval, buildCat); // 0x500510
				if (primary != nullptr && primary->IsQueued(type)) { // 0x4CA6B0
					PlayBuildSound();
					EventType const what = shift ? EventType::AbandonAll : EventType::Abandon; // 0x2E, 0x10
					Queue(EventClass(player->ArrayIndex, what, static_cast<int>(kind), itemIndex, naval));
				}
			} else {
				if (display.CurrentBuilding != nullptr && AbstractClass::AsTechno(display.CurrentBuilding) != nullptr) { // 0x40DD70
					display.CurrentBuilding = nullptr;
					display.CurrentBuildingType = nullptr;
					display.CurrentBuildingOwnerArrayIndex = -1;
					display.SetActiveFoundation(nullptr);
				}
				if (factory->Production.Rate == 0 || factory->IsSuspended) { // +0x38; +0x70
					PlayBuildSound();
					VoxClass::Play("EVA_Canceled", -1, -1); // 0x83FB8C
					EventType const what = shift ? EventType::AbandonAll : EventType::Abandon;
					Queue(EventClass(player->ArrayIndex, what, static_cast<int>(kind), itemIndex, naval));
				} else {
					PlayBuildSound();
					VoxClass::Play("EVA_OnHold", -1, -1);
					Queue(EventClass(player->ArrayIndex, EventType::Suspend, static_cast<int>(kind), itemIndex, naval));
					// The strip of the button's own index on the global
					// sidebar (0x880D68 + Index * 0xF94).
					TabClass::Instance.Tabs[strip->Index].NeedsRedraw = true; // +0x38
				}
			}
		}
		if ((flags & 1) == 0) {
			break;
		}

		if (factory != nullptr && (factory->Production.Rate == 0 || factory->IsSuspended)) {
			// A left click on a held or finished item.
			if (!factory->IsDone()) { // 0x4CA130
				// Resume.
				PlayBuildSound();
				VoxClass::Play(kind == AbstractType::InfantryType ? "EVA_Training" : "EVA_Building", -1, -1); // 0x83FB48, 0x83FB38
				TechnoTypeClass const * const again = TechnoTypeClass::GetByTypeAndIndex(cameo->ItemType, cameo->ItemIndex);
				int const againNaval = again != nullptr && again->Naval ? 1 : 0;
				player->FlagFactoryKind(kind, type->Naval, buildCat); // 0x5005B0
				Queue(EventClass(player->ArrayIndex, EventType::Produce, static_cast<int>(cameo->ItemType), cameo->ItemIndex,
					againNaval));
				cameo->unknown_10 = 1;
				int progress = 0;
				if (cameo->CurrentFactory != nullptr) {
					progress = cameo->CurrentFactory->GetProgress(); // 0x4CA120
				}
				// Quirk kept: unknown_10 was set to 1 just above, so the test
				// always holds: a stage ahead of the factory is averaged.
				if (cameo->unknown_10 == 1 && progress < cameo->Progress.Value) { // +0x6C
					progress = (progress + cameo->Progress.Value) / 2;
				}
				cameo->Progress.Value = progress;
				int const frames = factory->GetBuildTimeFrames() + 1; // 0x4C9FB0
				StartProgress(cameo->Progress, frames);
				strip->NeedsRedraw = true;
				MapClass::Instance.RedrawSidebar(0);
				SidebarClass::CameosChanged = true; // 0x884B8F
				break;
			}
			TechnoClass * const object = factory->GetObject(); // 0x4CA160
			if (object == nullptr) {
				// Quirk kept: the display's word at +0x11B8 is set to 1, not
				// to the item.
				if (factory->GetSpecialItem() != -1) { // 0x4CA170
					display.CurrentSWTypeIndex = 1;
				}
				break;
			}
			PlayBuildSound();
			BuildingClass * const builder = object->FindFactory(false, false); // slot 100
			if (builder == nullptr) {
				Queue(EventClass(object->GetOwningHouseIndex(), EventType::Abandon, static_cast<int>(kind), itemIndex, naval)); // slot 14
				VoxClass::Play("EVA_UnableToComply", -1, -1); // 0x83FB58
				break;
			}
			if (object->WhatAmI() == AbstractType::Building) { // slot 11
				player->BeginPlacement(builder, object); // 0x4FB840
				break;
			}
			CellStruct const cell{InitialValues::g_b07dd8, InitialValues::g_b07dda}; // 0xB07DD8
			Queue(EventClass(object->GetOwningHouseIndex(), EventType::Place, kind, -1, naval, cell)); // 0x4C6AE0
			break;
		}

		// A left click on an idle item: build it.
		FactoryClass * const primary = player->GetPrimaryFactory(kind, type->Naval, buildCat); // 0x500510
		TechnoTypeClass * const again = TechnoTypeClass::GetByTypeAndIndex(cameo->ItemType, cameo->ItemIndex);
		int const againNaval = again != nullptr && again->Naval ? 1 : 0;
		bool const atLimit = player->IsAtBuildLimit(again); // 0x50B370
		bool busy;
		if (primary != nullptr
			&& ((primary->Production.Rate != 0 && !primary->IsSuspended) || primary->Object != nullptr // +0x38, +0x70, +0x58
				|| primary->QueuedObjects.Count > 0)) { // +0x50
			busy = true;
			if (kind == AbstractType::BuildingType) {
				VoxClass::Play("EVA_UnableToComply", -1, -1);
				break;
			}
		} else {
			busy = false;
			if (!atLimit) {
				VoxClass::Play(kind == AbstractType::InfantryType ? "EVA_Training" : "EVA_Building", -1, -1);
			}
		}
		bool const flagged = player->IsFactoryKindFlagged(kind, type->Naval, buildCat); // 0x500700
		bool flaggedNow = false;
		if (!atLimit) {
			PlayBuildSound();
			if (primary == nullptr && !flagged) {
				player->FlagFactoryKind(kind, type->Naval, buildCat);
				flaggedNow = true;
			}
			Queue(EventClass(player->ArrayIndex, EventType::Produce, static_cast<int>(cameo->ItemType), cameo->ItemIndex,
				againNaval));
			if constexpr (Library::Points) {
				// LIBRARY Gamma12 Shift + left click (Ares 3.0): five in all.
				for (int more = Library::Gamma12::Shift_Queue(again, shift) - 1; more > 0; --more) {
					Queue(EventClass(player->ArrayIndex, EventType::Produce, static_cast<int>(cameo->ItemType),
						cameo->ItemIndex, againNaval));
				}
			}
		}
		if (!flaggedNow && flagged) {
			break;
		}
		if (busy || atLimit) {
			break;
		}
		cameo->unknown_10 = 1;
		strip->NeedsRedraw = true;
		MapClass::Instance.RedrawSidebar(0);
		TechnoTypeClass * const built = TechnoTypeClass::GetByTypeAndIndex(kind, cameo->ItemIndex);
		if (built == nullptr) {
			break;
		}
		// The stage runs ahead of the factory: only when the house can pay
		// for MaxAhead of the 54 steps and a factory can take the type.
		int const ahead = Game::Network::MaxAhead; // 0xA8B550
		int const need = built->GetActualCost(player) * ahead / FactoryClass::StepCount; // slot 33
		if (player->Available_Money() < need) { // IHouse slot 6 (+0x24)
			break;
		}
		if (built->FindFactory(true, false, false, player) == nullptr) { // slot 37
			break;
		}
		int time = built->GetBuildSpeed(); // slot 34
		if (built->WhatAmI() == AbstractType::BuildingType && static_cast<BuildingTypeClass *>(built)->Wall // +0x1571
			// LIBRARY Gamma11 BuildTime.Speed= (Ares 2.0): final.
			&& (Library::Points ? !Library::Gamma11::Build_Time_Final(built) : true)) {
			time = FPU::Ftol(FPU::Chop_Multiply(time, RulesClass::Instance->WallBuildSpeedCoefficient)); // +0x758
		}
		int const least = ahead + 15;
		if (time <= least) {
			time = least;
		}
		int rate = time / FactoryClass::StepCount;
		// Quirk kept: rounded up against MaxAhead + 15, not the time.
		if (rate * FactoryClass::StepCount < least) {
			++rate;
		}
		if (rate < 1) {
			rate = 1;
		} else if (rate > 0xFF) {
			rate = 0xFF;
		}
		cameo->Progress.Value = 0;
		StartProgress(cameo->Progress, rate);
	} while (false);

	ControlClass::Action(flags, key, KeyModifier::None); // 0x48E5A0
	return true;
}

// gamemd 0x6ABB60 StripClass::AbandonFactory(FactoryClass *) (?)
bool StripClass::AbandonFactory(FactoryClass * factory)
{
	if (factory != nullptr && factory->GetObject() != nullptr // 0x4CA160
		&& factory->GetObject()->WhatAmI() == AbstractType::Building) {
		TechnoClass * const object = factory->GetObject();
		TechnoClass * const building = object != nullptr && object->WhatAmI() == AbstractType::Building ? object : nullptr;
		TechnoClass::ClearSidebarTabObject(building); // 0x734270
	}
	bool found = false;
	bool noOther = true;
	if (CameoCount > 0) { // +0x54
		for (int i = 0; i < CameoCount; ++i) {
			BuildType * at = &Cameos[i]; // +0x58, 0x34 each
			if constexpr (Library::Points) {
				at = Library::Gamma3::Slot(*this, i, at); // LIBRARY Gamma3 Whiteboy fix (Ares 0.3)
			}
			BuildType & cameo = *at;
			if (cameo.CurrentFactory == factory) { // +0x0C
				// With a null factory every cameo without one matches and
				// AbandonProduction is called on null (a fault).
				if constexpr (Fixes::Enabled) {
					// FIX AbandonNullFactory: the executable calls
					// AbandonProduction on the matched factory unchecked
					// (on null when asked for a null factory); this leaves
					// the call out then.
					if (factory != nullptr) {
						factory->AbandonProduction(); // 0x4C9FF0
					}
				} else {
					factory->AbandonProduction(); // 0x4C9FF0
				}
				cameo.CurrentFactory = nullptr;
				cameo.unknown_10 = 0;
				found = true;
			} else if (cameo.CurrentFactory != nullptr) {
				noOther = false;
			}
		}
		if (found) {
			NeedsRedraw = true; // +0x3C
			MapClass::Instance.RedrawSidebar(0);
			SidebarClass::CameosChanged = true; // 0x884B8F
		}
		if (!noOther) {
			return found;
		}
	}
	unknown_3D = 0; // +0x3D
	return found;
}

// gamemd 0x6ABAD0 SidebarClass::AbandonCameo(AbstractType, int, FactoryClass *) (?)
bool SidebarClass::AbandonCameo(AbstractType kind, int index, FactoryClass * factory)
{
	int const tab = GetObjectTabIdx(kind, index, 0); // inlined 0x6ABC60
	if constexpr (Fixes::Enabled) {
		// FIX AbandonCameoNoTab: the executable works on the strip at tab
		// -1 for a kind of no tab (the memory before the first strip:
		// garbage C++ cannot reproduce; the default reads it as a strip);
		// this answers false then.
		if (tab < 0) {
			return false;
		}
	}
	return (&Tabs[0])[tab].AbandonFactory(factory); // +0x1544, unchecked
}

namespace {

char const SidebarFile[] = "D:\\ra2mdpost\\Sidebar.CPP"; // 0x83FAC4, only for the debug print

// swprintf (0x7CA564) into `out`; unbounded in the original, cut at the
// buffer's end here.
template <std::size_t N>
void FormatTip(WideChar (&out)[N], WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, N, format, args);
	va_end(args);
}

} // namespace

// gamemd 0x6A92E0 StripClass::GetTip(int) (?)
WideChar const * StripClass::GetTip(int slot)
{
	int const index = slot + TopRowIndex * 2; // +0x44
	if (!Game::IsActive) { // 0xA8E9A0
		return nullptr;
	}
	bool none = index >= CameoCount || CameoCount >= 75; // +0x54; the second compares the count, not the index
	if constexpr (Library::Points) {
		if (Library::Gamma3::Cameos_Unbounded()) { // LIBRARY Gamma3 Whiteboy fix (Ares 0.3)
			none = index >= CameoCount;
		}
	}
	if (none) {
		return nullptr;
	}
	if (index < 0) {
		// Memory-unsafe in the original (a slot before the array is read);
		// no tip here.
		return nullptr;
	}
	BuildType const * at = &Cameos[index]; // +0x58, 0x34 each
	if constexpr (Library::Points) {
		at = Library::Gamma3::Slot(*this, index, at); // LIBRARY Gamma3 Whiteboy fix (Ares 0.3)
	}
	BuildType const & cameo = *at;
	if constexpr (Library::Points) {
		// LIBRARY Delta1 [ToolTips] ExtendedToolTips= (Phobos 0.1).
		if (WideChar const * const tip = Library::Delta1::Extended_Tip(cameo.ItemType, cameo.ItemIndex)) {
			return tip;
		}
	}
	if (cameo.ItemType == AbstractType::Special) { // +0x04; 0x1F
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 Money.Amount= (Ares 0.2): the cost in the tip.
			if (WideChar const * const tip = Library::Gamma2::Super_Tip(SuperWeaponTypeClass::ArrayItems[cameo.ItemIndex])) {
				return tip;
			}
		}
		return SuperWeaponTypeClass::ArrayItems[cameo.ItemIndex]->UIName; // 0xA8E334; +0x60
	}
	TechnoTypeClass * const type = TechnoTypeClass::GetByTypeAndIndex(cameo.ItemType, cameo.ItemIndex); // 0x48DCD0
	if (type == nullptr) {
		return nullptr;
	}
	WideChar (&buffer)[0x42] = SidebarClass::TooltipBuffer; // 0xB07BC4
	if (HideName) { // 0x884B8C
		int const cost = type->GetActualCost(HouseClass::CurrentPlayer); // slot 33; 0xA83D4C
		FormatTip(buffer, StringTable::LoadString("TXT_MONEY_FORMAT_1", nullptr, SidebarFile, 0xC6C), cost); // 0x83FAB0
	} else {
		int const cost = type->GetActualCost(HouseClass::CurrentPlayer);
		FormatTip(buffer, StringTable::LoadString("TXT_MONEY_FORMAT_2", nullptr, SidebarFile, 0xC6E), // 0x83FA9C
			type->UIName, cost); // +0x60
	}
	// Every space becomes a line break (wcslen 0x7CA405, then a pass).
	int length = 0;
	while (buffer[length] != 0) {
		++length;
	}
	for (int i = 0; i < length; ++i) {
		if (buffer[i] == u' ') {
			buffer[i] = u'\n';
		}
	}
	return buffer;
}

// gamemd 0x6AC210 SidebarClass::GetToolTip(unsigned int)
WideChar const * SidebarClass::GetToolTip(unsigned id)
{
	WideChar const * tip = PowerClass::GetToolTip(id); // 0x640450 on `this`
	if (tip != nullptr) {
		return tip;
	}
	int const which = static_cast<int>(id); // compared as signed
	GadgetClass const * button;
	if (which == 200) {
		tip = StringTable::LoadString("Tip:ScrollUp", nullptr, SidebarFile, 0x13CD); // 0x83FC2C
		button = &InitialValues::g_b0b408;
	} else if (which == 201) {
		tip = StringTable::LoadString("Tip:ScrollDown", nullptr, SidebarFile, 0x13D3); // 0x83FBFC
		button = &InitialValues::g_b0b328;
	} else if (which >= 203 && which < 207) {
		static char const * const Labels[4] = {"Tip:Tab1", "Tip:Tab2", "Tip:Tab3", "Tip:Tab4"}; // 0x83FBF0, 0x83FBE4, 0x83FBD8, 0x83FBCC
		static int const Lines[4] = {0x13DB, 0x13DD, 0x13DF, 0x13E1};
		int const tab = which - 203;
		tip = StringTable::LoadString(Labels[tab], nullptr, SidebarFile, Lines[tab]);
		button = &TabButtons[tab]; // 0xB07C48, 0x60 each
	} else {
		// A cameo of the showing strip (VisibleCameoSlots, inlined).
		if (which < 1000 || which >= VisibleCameoSlots() + 1000) {
			return nullptr;
		}
		return Tabs[ActiveTabIndex].GetTip(which - 1000); // +0x539C; +0x1544, 0xF94 each
	}
	if (!button->IsEnabled()) { // 0x4E1470
		FormatTip(DisabledTipBuffer, u"%s\n(%s)", tip, // 0x83FC0C; 0xB079B0
			StringTable::LoadString("Tip:Disabled", nullptr, SidebarFile, 0x13F4)); // 0x83FC1C
		return DisabledTipBuffer;
	}
	return tip;
}

#include "drawing/shapedraw.h"
#include "graphics/shpstruct.h"
#include "graphics/sidebarpalette.h"

namespace {

// One sidebar piece: frame `frame` of `shape` at (x, y) on the sidebar
// surface, cut to `bounds` (CC_Draw_Shape 0x4AED70 through SIDEBAR_PAL,
// flags 0x400, brightness 1000).
void DrawSidebarPiece(void * shape, int frame, int x, int y, RectangleStruct const & bounds)
{
	Point2D const where{x, y};
	CC_Draw_Shape(DSurface::Sidebar, FileSystem::SIDEBAR_PAL, static_cast<SHPStruct *>(shape), frame, &where, // 0x887300, 0x87F6CC
		&bounds, 0x400, nullptr, 0, 0, 1000, 0, nullptr, 0, 0, 0);
}

// The IsDrawn flag (+0x54) of a sidebar button: when set it is cleared and
// the sidebar must go to the screen again.
void TakeDrawn(ShapeButtonClass & button)
{
	if (button.IsDrawn) {
		button.IsDrawn = false;
		SidebarClass::ActiveStripChanged = true; // 0xB0B518
	}
}

} // namespace

// gamemd 0x6A6C30 SidebarClass::Draw(bool)
// From the disassembly (the pseudocode keeps the rectangles on the stack).
void SidebarClass::Draw(bool full)
{
	// The radar's rectangle, the map object's +0x120C by its address.
	RadarClass::Instance.unknown_rect_120C = RectangleStruct{InitialValues::g_b07dc8, InitialValues::g_b07dcc, // 0x8809F4
		InitialValues::g_b07dd0, InitialValues::g_b07dd4}; // 0xB07DC8
	Surface * const savedTemp = DSurface::Temp; // 0x887314
	DSurface::Temp = DSurface::Sidebar;         // 0x887300
	bool drewBackground = false;
	int const height = DSurface::Sidebar->GetHeight(); // slot 32
	int const width = DSurface::Sidebar->GetWidth();   // slot 31
	RectangleStruct const bounds{0, 0, width, height};
	full = full || SidebarNeedsRedraw || SidebarBackgroundNeedsRedraw; // +0x53A6, +0x53A7
	if (IsSidebarActive && full && !Unsorted::ArmageddonMode) { // +0x53A5; 0xA8ED6B
		if (SidebarBackgroundNeedsRedraw) {
			DrawSidebarPiece(GDIShapes[0], 0, 0, DSurface::SidebarBounds.Y, bounds); // 0xB0B468; 0x886F94
			drewBackground = true;
			int y = StripTop; // 0xB0B4F8
			// The row count is worked out again for every row.
			for (int row = 0;; ++row) {
				int const sideRoom = ScenarioClass::Instance->PlayerSideIndex == 0 ? 0x1A : 0x12; // 0xA8B230; +0x34B8
				int const rows = (DSurface::SidebarBounds.Height - StripTop - sideRoom + DSurface::SidebarBounds.Y - 7) / 50; // 0x886F9C
				if (row >= rows) {
					break;
				}
				DrawSidebarPiece(GDIShapes[1], 0, 0, y, bounds); // 0xB0B46C
				y += static_cast<SHPStruct *>(GDIShapes[1])->Height; // +0x04
			}
			DrawSidebarPiece(GDIShapes[2], 0, 0, y, bounds); // 0xB0B470
			DrawSidebarPiece(unknown_B0B474, 0, 0, y + static_cast<SHPStruct *>(GDIShapes[2])->Height, bounds); // 0xB0B474
		}
		InitialValues::g_b07df8.ShapeButtonClass::Draw(drewBackground);                       // 0x69DEB0
		InitialValues::SidebarClass_ToggleRepairButton.ShapeButtonClass::Draw(drewBackground); // 0xB0B3A0
		for (ShapeButtonClass & tab : TabButtons) { // 0xB07C48
			tab.ShapeButtonClass::Draw(true);
		}
		InitialValues::g_b0b328.ShapeButtonClass::Draw(drewBackground);
		InitialValues::g_b0b408.ShapeButtonClass::Draw(drewBackground);
		if (unknown_5398 != 0) { // +0x5398
			int const frame = static_cast<int>(unknown_5394); // +0x5394
			DrawSidebarPiece(unknown_B0B478, frame, 0, StripTop, bounds);
			DrawSidebarPiece(unknown_B0B47C, frame, 0, StripTop, bounds);
			DrawSidebarPiece(unknown_B0B480, frame, 0, StripTop, bounds);
		}
		ActiveStripChanged = true; // 0xB0B518
	}
	Tabs[ActiveTabIndex].Draw(SidebarBackgroundNeedsRedraw); // +0x539C, +0x1544; 0x6A9540
	PowerClass::Draw(full || drewBackground);                // 0x63FB20 on `this`
	TakeDrawn(InitialValues::g_b07df8);
	TakeDrawn(InitialValues::SidebarClass_ToggleRepairButton);
	for (ShapeButtonClass & tab : TabButtons) {
		TakeDrawn(tab);
	}
	TakeDrawn(InitialValues::g_b0b328);
	TakeDrawn(InitialValues::g_b0b408);
	if (ToolTipManager::GameInstance != nullptr) { // 0x887368
		ToolTipManager::GameInstance->Draw(true); // slot 3
	}
	BlitSidebar(ActiveStripChanged || SidebarBackgroundNeedsRedraw); // 0x6A70E0
	SidebarNeedsRedraw = false;
	SidebarBackgroundNeedsRedraw = false;
	DSurface::Temp = savedTemp;
}

// (StripClass::Draw, 0x6A9540, is in sidebar/stripdraw.cpp.)

#include "drawing/drawing.h"
#include "drawing/textprint.h"
#include "ui/wwmouseclass.h"

void * TabClass::unknown_B0FB08 = nullptr;            // 0xB0FB08
void * TabClass::unknown_B0FA3C = nullptr;            // 0xB0FA3C
void * TabClass::unknown_B0FA90 = nullptr;            // 0xB0FA90
void * TabClass::unknown_B0FAA8 = nullptr;            // 0xB0FAA8
void * TabClass::unknown_B0FABC = nullptr;            // 0xB0FABC
RectangleStruct * TabClass::unknown_B0FC60 = nullptr; // 0xB0FC60
RectangleStruct * TabClass::unknown_B0FC64 = nullptr; // 0xB0FC64
RectangleStruct * TabClass::unknown_B0FC68 = nullptr; // 0xB0FC68
RectangleStruct * TabClass::unknown_B0FC6C = nullptr; // 0xB0FC6C
int TabClass::unknown_B0F9E4 = 0;                     // 0xB0F9E4
bool TabClass::unknown_B0FC0C = false;                // 0xB0FC0C
ColorStruct TabClass::unknown_B0FA1C{};               // 0xB0FA1C
// gamemd 0x6D0E50 TabClass::LastMouse exit routine (?)
// Draw registers it (atexit) on its first call: a lone ret (a Point2D has
// no destructor).
Point2D TabClass::LastMouse{};                        // 0xB0CBF8
bool TabClass::MouseInBottomStrip = false;            // 0xB0CD40
unsigned TabClass::SurfaceCount = 0;                  // 0xB0CD44
Surface * TabClass::SurfaceHistory[4] = {};           // 0xB0CC00

namespace {

// One piece of the tab or command bar: frame 0 of `shape` at `where` on
// `surface`, cut to `bounds`, through SIDEBAR_PAL with flags 0 and
// brightness 1000 (CC_Draw_Shape 0x4AED70).
void DrawBarPiece(Surface * surface, void * shape, Point2D const & where, RectangleStruct const & bounds)
{
	CC_Draw_Shape(surface, FileSystem::SIDEBAR_PAL, static_cast<SHPStruct *>(shape), 0, &where, &bounds, 0, // 0x87F6CC
		nullptr, 0, 0, 1000, 0, nullptr, 0, 0, 0);
}

// swprintf (0x7CA564) into `out`, unbounded in the original and cut at
// the buffer's end here.
template <std::size_t N>
void FormatCounter(WideChar (&out)[N], WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, N, format, args);
	va_end(args);
}

// The counter's text colour packed for the display (Drawing::RGB_To_Int,
// inlined in the original).
unsigned CounterColor()
{
	ColorStruct const & color = TabClass::unknown_B0FA1C; // 0xB0FA1C
	return Drawing::RGB_To_Int(color.R, color.G, color.B);
}

} // namespace

// gamemd 0x4A2350 TabDataClass::Clear() (?)
void TabDataClass::Clear()
{
	TargetValue = 0;
	LastValue = 0;
	NeedsRedraw = false;
	ValueIncreased = false;
	ValueChanged = false;
	ValueDelta = 0;
}

// gamemd 0x6D0E60 TabClass::DrawBarBackground() (?)
void TabClass::DrawBarBackground()
{
	RectangleStruct bounds;
	DSurface::Sidebar->GetRect(&bounds); // 0x887300; slot 30
	DrawBarPiece(DSurface::Sidebar, unknown_B0FB08, Point2D{0, 0}, bounds); // 0xB0FB08
	SidebarClass::ActiveStripChanged = true; // 0xB0B518
}

// gamemd 0x4A2370 TabDataClass::Draw(bool) (?)
void TabDataClass::Draw(bool full)
{
	if (!full && !NeedsRedraw) { // +0x08
		return;
	}
	int const x = DSurface::Sidebar->GetWidth() / 2; // slot 31
	Point2D where;
	RectangleStruct bounds;
	if (HouseClass::CurrentPlayer == HouseClass::Observer) { // 0xA83D4C, 0xAC1198
		TabClass::DrawBarBackground(); // 0x6D0E60
		Point2D const position{x, 2};
		unsigned const color = CounterColor();
		int seconds = LastValue; // +0x04
		if (seconds / 3600 > 99) {
			seconds = 359999;
		}
		int const hours = seconds / 3600;
		int const minutes = (seconds - hours * 3600) / 60;
		int const rest = seconds - hours * 3600 - minutes * 60;
		// swprintf (0x7CA564) into the 512-character buffer at 0x89F860.
		static WideChar text[512];
		FormatCounter(text, StringTable::LoadString("TXT_TIME_FORMAT_HOURS", nullptr, // 0x81B2EC; 0x734E60
			"D:\\ra2mdpost\\Credits.CPP", 0x6B), hours, minutes, rest); // 0x81FBBC
		Fancy_Text_Print_Wide(&where, text, DSurface::Sidebar, DSurface::Sidebar->GetRect(&bounds), &position, // 0x4A60E0
			color, 0, 0x4108);
		NeedsRedraw = false;
		ValueChanged = false; // +0x0A
		return;
	}
	if (ValueChanged && RulesClass::Instance->CreditTicks.Count >= 2) { // +0x6CC
		int const sound = ValueIncreased ? RulesClass::Instance->CreditTicks.Items[0] // +0x09
						 : RulesClass::Instance->CreditTicks.Items[1];
		VocClass::PlayGlobal(sound, 0x2000, 0.5f, nullptr); // 0x750920
	}
	TabClass::DrawBarBackground();
	Point2D const position{x, 2};
	unsigned const color = CounterColor();
	Fancy_Text_Print_Wide(&where, u"%ld", DSurface::Sidebar, DSurface::Sidebar->GetRect(&bounds), &position, // 0x81FBB4
		color, 0, 0x4108, LastValue);
	if constexpr (Library::Points) {
		// LIBRARY Delta2 harvester counter (Phobos 0.2.2): beside the
		// credits.
		Library::Delta2::Draw_Harvester_Counter(color);
		// LIBRARY Delta3 power delta counter (Phobos 0.3).
		Library::Delta3::Draw_Power_Delta();
		// LIBRARY Delta4 weeds counter (Phobos 0.4).
		Library::Delta4::Draw_Weeds_Counter(color);
	}
	NeedsRedraw = false;
	ValueChanged = false;
}

// gamemd 0x6D0A20 TabClass::Draw(bool)
// From the disassembly (the pseudocode loses the rectangles on the stack).
void TabClass::Draw(bool full)
{
	bool redraw = false;
	if (full || MissionTimerPinged) { // +0x5545
		redraw = true;
		SurfaceCount = 0; // 0xB0CD44
	} else {
		bool drawn = false;
		for (int const slot : ShapeButtonClass::ButtonSlots) { // 0xB0CB78 .. 0xB0CBDC
			if (slot >= 0 && slot < ShapeButtonClass::SlotCount && ShapeButtonClass::Buttons[slot].IsDrawn) { // 0xB0C1C0; +0x54
				drawn = true;
				break;
			}
		}
		if (drawn) {
			redraw = true;
			SurfaceCount = 0;
		} else {
			Point2D at;
			WWMouseClass::Instance->GetCoords(&at); // 0x887640; slot 13
			RectangleStruct const & strip = *DisplayClass::BottomStripRect; // 0xB0FC58
			if (at.X >= strip.X && at.X < strip.X + strip.Width && at.Y >= strip.Y && at.Y < strip.Y + strip.Height) {
				MouseInBottomStrip = true; // 0xB0CD40
				if (at.X != LastMouse.X || at.Y != LastMouse.Y) { // 0xB0CBF8, 0xB0CBFC
					redraw = true;
				}
			} else {
				if (MouseInBottomStrip) {
					redraw = true;
				}
				MouseInBottomStrip = false;
			}
			LastMouse = at;
			if (redraw) {
				SurfaceCount = 0;
			} else {
				redraw = true;
				for (unsigned i = 0; static_cast<int>(i) < static_cast<int>(SurfaceCount); ++i) {
					if (SurfaceHistory[i] == DSurface::Temp) { // 0xB0CC00; 0x887314
						redraw = false;
						break;
					}
				}
			}
		}
	}
	if (!Unsorted::ArmageddonMode) { // 0xA8ED6B
		RectangleStruct sidebarRect;
		DSurface::Sidebar->GetRect(&sidebarRect); // slot 30
		DrawBarPiece(DSurface::Sidebar, unknown_B0FB08, Point2D{0, 0}, sidebarRect); // 0xB0FB08
		SidebarClass::ActiveStripChanged = true; // 0xB0B518
		TabData.Draw(true); // +0x551C; 0x4A2370
		if (redraw) {
			Surface * const temp = DSurface::Temp; // 0x887314
			RectangleStruct whole;
			temp->GetRect(&whole);
			RectangleStruct const & strip = *DisplayClass::BottomStripRect; // 0xB0FC58
			RectangleStruct const stripBounds{whole.X, whole.Y, strip.Width, whole.Height};
			Point2D where{strip.X, strip.Y};
			DrawBarPiece(temp, unknown_B0FA3C, where, stripBounds); // 0xB0FA3C
			RectangleStruct const & thumb = ThumbActive ? *unknown_B0FC60 : *unknown_B0FC64; // +0x5544
			where = Point2D{thumb.X, thumb.Y};
			DrawBarPiece(temp, unknown_B0FA90, where, whole); // 0xB0FA90
			if (ThumbActive) {
				where = Point2D{unknown_B0FC68->X, DisplayClass::BottomStripRect->Y};
				for (int i = 0; i < unknown_B0F9E4; ++i) { // 0xB0F9E4
					DrawBarPiece(temp, unknown_B0FAA8, where, whole); // 0xB0FAA8
					where.X += unknown_B0FC68->Width;
				}
				for (int const slot : ShapeButtonClass::ButtonSlots) {
					if (slot >= 0 && slot < ShapeButtonClass::SlotCount) {
						ShapeButtonClass & button = ShapeButtonClass::Buttons[slot];
						if (button.ShapeData != nullptr) { // +0x58
							GadgetClass & gadget = button;
							gadget.Draw(true); // slot 27
							button.IsDrawn = false;
						}
					}
				}
			}
			// The Y stays what the last piece had.
			where.X = unknown_B0FC6C->X; // 0xB0FC6C
			DrawBarPiece(temp, unknown_B0FABC, where, whole); // 0xB0FABC
			(ThumbActive ? InitialValues::g_b0ccb0 : InitialValues::g_b0cc40).ShapeButtonClass::Draw(true); // 0x69DEB0
			unknown_byte_5546 = true;
			MissionTimerPinged = false;
			if (SurfaceCount < 4) {
				++SurfaceCount;
			}
			for (int i = static_cast<int>(SurfaceCount) - 1; i > 0; --i) {
				SurfaceHistory[i] = SurfaceHistory[i - 1];
			}
			SurfaceHistory[0] = temp;
		} else {
			unknown_byte_5546 = false;
		}
	}
	SidebarClass::Draw(full); // 0x6A6C30
}

#include "runtime/systemtimer.h"

int TabDataClass::LastUpdateFrame = 0; // 0x89F95C

// gamemd 0x4E7E90 Unsorted::SpareTabData initializer (?)
TabDataClass Unsorted::SpareTabData = [] {
	TabDataClass data;
	data.Clear(); // 0x4A2350
	return data;
}();

// gamemd 0x4A2600 TabDataClass::Update(bool) (?)
void TabDataClass::Update(bool force)
{
	LastUpdateFrame = Unsorted::CurrentFrame; // 0xA8ED84
	ScenarioClass * const scenario = ScenarioClass::Instance; // 0xA8B230
	if (HouseClass::CurrentPlayer == HouseClass::Observer) { // 0xA83D4C, 0xAC1198
		CDTimerClass const & elapsed = scenario->ElapsedTimer; // +0x614
		int ticks = elapsed.TimeLeft; // +0x61C
		if (elapsed.StartTime != -1) {
			ticks += static_cast<int>(SystemTimer::GetTime()) - elapsed.StartTime; // 0x6C8C40
		}
		int const seconds = ticks / 60;
		TargetValue = seconds;
		if (seconds == LastValue && !force) {
			return;
		}
		LastValue = seconds;
	} else {
		int const money = static_cast<int>(HouseClass::CurrentPlayer->Available_Money()); // IHouse slot 6 (+0x24 +0x18)
		TargetValue = money < 1 ? 0 : money;
		// GetTimeLeft's test in line: a timer that runs, or one stopped
		// with time on it.
		CDTimerClass const & timer = scenario->MissionTimer; // +0x11E8
		if (timer.StartTime != -1 || timer.TimeLeft != 0) {
			NeedsRedraw = true;
			MapClass::Instance.RedrawSidebar(0); // 0x87F7E8; 0x4F42F0
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta2 producing progress and harvester counter
			// (Phobos 0.2.2): redrawn when they change.
			if (Library::Delta2::Progress_Changed()) {
				MapClass::Instance.RedrawSidebar(0);
			}
			if (Library::Delta2::Counter_Changed() || Library::Delta3::Power_Changed()
				|| Library::Delta4::Weeds_Changed()) {
				NeedsRedraw = true;
				MapClass::Instance.RedrawSidebar(0);
			}
		}
		if (LastValue == TargetValue) {
			return;
		}
		if (force) {
			ValueChanged = false;
			LastValue = TargetValue;
		} else {
			if (ValueDelta != 0) {
				--ValueDelta; // overwritten next
			}
			int const gap = TargetValue - LastValue;
			ValueDelta = gap <= 0 ? 3 : 1;
			int step = (gap < 0 ? -gap : gap) >> 3;
			if (step < 1) {
				step = 1;
			} else if (step > 0x8F) {
				step = 0x8F;
			}
			if constexpr (Library::Points) {
				// LIBRARY Delta6 CreditsIndicator.MaxStep=, .Smooth= (Phobos
				// 0.5).
				step = Library::Delta6::Credits_Step(gap, step);
			}
			if (LastValue > TargetValue) {
				step = -step;
			}
			int const before = LastValue;
			LastValue = before + step;
			if (LastValue - step != LastValue) { // always: the step is never 0
				ValueChanged = true;
				ValueIncreased = step > 0;
			}
		}
	}
	NeedsRedraw = true;
	MapClass::Instance.RedrawSidebar(0); // 0x4F42F0
	TabClass::Instance.unknown_bool_53A8 = true; // 0x884B90: the map object's +0x53A8 by its address
}

// gamemd 0x6D0EC0 TabClass::StartFundsBlink() (?)
void TabClass::StartFundsBlink()
{
	MissionTimerPinged = true; // +0x5545
	MapClass::Instance.RedrawSidebar(0); // slot 14 (+0x38)
	// The timer's clock word gets a stack word in the original; Start
	// leaves it alone.
	InsufficientFundsBlinkTimer.Start(7); // +0x5538, +0x5540
}

// gamemd 0x6D04D0 TabClass::RemoveCommandButtons() (?)
void TabClass::RemoveCommandButtons()
{
	(void)this;
	for (ShapeButtonClass & button : ShapeButtonClass::Buttons) { // 0xB0C1C0 .. 0xB0CB20
		DisplayClass::Instance.RemoveButton(&button); // slot 13 (+0x34)
	}
}

// gamemd 0x6D04A0 TabClass::AddCommandButtonsOnly() (?)
void TabClass::AddCommandButtonsOnly()
{
	(void)this;
	for (ShapeButtonClass & button : ShapeButtonClass::Buttons) { // 0xB0C1C0 .. 0xB0CB20
		button.Zap();                              // slot 8
		DisplayClass::Instance.AddButton(&button); // slot 12 (+0x30)
	}
}

// gamemd 0x6D14F0 TabClass::RemoveCommandButtonsAndTips() (?)
void TabClass::RemoveCommandButtonsAndTips()
{
	(void)this;
	for (ShapeButtonClass & button : ShapeButtonClass::Buttons) { // 0xB0C1C0 .. 0xB0CB20
		DisplayClass::Instance.RemoveButton(&button); // slot 13 (+0x34)
	}
	DisplayClass::Instance.RemoveButton(&InitialValues::g_b0ccb0); // 0xB0CCB0
	for (int const slot : ShapeButtonClass::ButtonSlots) { // 0xB0CB78 .. 0xB0CBDC
		if (slot >= 0 && slot < 25) {
			ToolTipManager::GameInstance->Remove(ShapeButtonClass::Buttons[slot].ID); // 0x887368; +0x24; 0x724730
		}
	}
	ToolTipManager::GameInstance->Remove(0xF0);
}

// gamemd 0x6D1610 TabClass::OpenThumb() (?)
void TabClass::OpenThumb()
{
	if (ThumbActive) { // +0x5544
		return;
	}
	DisplayClass::Instance.RemoveButton(&InitialValues::g_b0cc40); // slot 13 (+0x34); 0xB0CC40
	ToolTipManager::GameInstance->Remove(0xF1); // 0x887368; 0x724730
	ThumbActive = true;
	AddCommandButtons(); // 0x6D1200
	MissionTimerPinged = true; // +0x5545
	MapClass::Instance.RedrawSidebar(0); // slot 14 (+0x38)
}

// gamemd 0x6D1660 TabClass::CloseThumb() (?)
void TabClass::CloseThumb()
{
	if (!ThumbActive) { // +0x5544
		return;
	}
	for (ShapeButtonClass & button : ShapeButtonClass::Buttons) { // 0xB0C1C0 .. 0xB0CB20
		DisplayClass::Instance.RemoveButton(&button); // slot 13 (+0x34)
	}
	DisplayClass::Instance.RemoveButton(&InitialValues::g_b0ccb0); // 0xB0CCB0
	for (int const slot : ShapeButtonClass::ButtonSlots) { // 0xB0CB78 .. 0xB0CBDC
		// (The button's address is also tested for null.)
		if (slot >= 0 && slot < 25) {
			ToolTipManager::GameInstance->Remove(ShapeButtonClass::Buttons[slot].ID); // 0x724730; +0x24
		}
	}
	ToolTipManager::GameInstance->Remove(0xF0);
	ThumbActive = false;
	DisplayClass::Instance.AddButton(&InitialValues::g_b0cc40); // slot 12 (+0x30)
	// The tip by hand, as Activate puts it (the button's address tested
	// for null first); its last byte cleared.
	ToolTip tip;
	tip.GadgetID = InitialValues::g_b0cc40.ID; // 0xB0CC64
	tip.Bounds = RectangleStruct{InitialValues::g_b0cc40.X, InitialValues::g_b0cc40.Y, InitialValues::g_b0cc40.Width,
		InitialValues::g_b0cc40.Height}; // 0xB0CC4C..0xB0CC58
	tip.Text = "Tip:ThumbClosed"; // 0x842838
	tip.Unknown_18 = false;
	ToolTipManager::GameInstance->Remove(tip.GadgetID);
	ToolTipManager::GameInstance->Add(tip); // 0x724580
	MissionTimerPinged = true; // +0x5545
	MapClass::Instance.RedrawSidebar(0); // slot 14 (+0x38)
}

// gamemd 0x6A81B0 StripClass::Init_Clear() (?)
void StripClass::Init_Clear()
{
	unknown_3E = 0; // +0x3E
	unknown_3F = 0; // +0x3F
	unknown_3D = 0; // +0x3D
	unknown_40 = 0xFFFFFFFFu; // +0x40
	TopRowIndex = 0; // +0x44
	unknown_4C = 0;  // +0x4C
	CameoCount = 0;  // +0x54
	if constexpr (Library::Points) {
		Library::Gamma3::Clear_Extra_Cameos(*this); // LIBRARY Gamma3 Whiteboy fix (Ares 0.3)
	}
	for (BuildType & cameo : Cameos) { // +0x58, 75 of 0x34 bytes
		cameo.ItemIndex = 0;                         // +0x00
		cameo.ItemType = AbstractType::None;         // +0x04
		cameo.IsAlt = 0;                             // +0x08 (the dword)
		cameo.CurrentFactory = nullptr;              // +0x0C
		cameo.unknown_10 = 0;                        // +0x10
		cameo.Progress.Rate = 0;                     // +0x28
		cameo.Progress.Timer.StartTime = Unsorted::CurrentFrame; // +0x1C
		// +0x20 (Timer.Clock) gets an uninitialized stack word; left alone.
		cameo.Progress.Timer.TimeLeft = 0;           // +0x24
		cameo.Progress.Value = 0;                    // +0x14
		cameo.FlashEndFrame = 0;                     // +0x30
	}
}

// gamemd 0x6A8220 StripClass::Init_IO(int) (?)
void StripClass::Init_IO(int index)
{
	Index = index; // +0x38
	// VisibleCameoSlots' rows in line.
	int const top = ScenarioClass::Instance->PlayerSideIndex != 0 ? 0x12 : 0x1A; // 0xA8B230; +0x34B8
	int const rows = (DSurface::SidebarBounds.Height - SidebarClass::StripTop - top - 7 + DSurface::SidebarBounds.Y) / 0x32; // 0x886F9C, 0xB0B4F8, 0x886F94
	for (int row = 0; row < rows; ++row) {
		for (int column = 0; column < 2; ++column) {
			int const slot = row * 2 + column;
			int const which = slot + Index * 60;
			// A strip taller than 30 rows runs into the next strip's
			// buttons, as in the original. Modelling: past the 240 the
			// executable writes over its globals after 0xB0B300, which
			// the host does not lay out as the executable does (no write
			// here could have the executable's effect); those writes are
			// left out.
			if (which < 0 || which >= 240) {
				continue;
			}
			SelectClass & button = SelectClass::Buttons[which]; // 0xB07E80
			StripClass const & tab = TabClass::Instance.Tabs[Index]; // 0x880D4C: the map object's Tabs by their address
			button.ID = 0xCA;                                                   // +0x24
			button.X = tab.Location.X + SidebarClass::CameoColumnSpacing * column; // +0x0C; 0xB0B4FC
			button.Slot = slot;                                                 // +0x30
			button.Y = tab.Location.Y + 1 + SidebarClass::CameoRowSpacing * row;   // +0x10; 0xB0B500
			button.Width = 0x3C;                                                // +0x14
			button.Height = 0x30;                                               // +0x18
			button.Strip = this;                                                // +0x2C
		}
	}
}

// gamemd 0x6A83E0 StripClass::RemoveButtons() (?)
void StripClass::RemoveButtons()
{
	for (int slot = 0; slot < 60; ++slot) {
		DisplayClass::Instance.RemoveButton(&SelectClass::Buttons[slot + Index * 60]); // 0x87F7E8; 0x4F4450; +0x38
	}
}

#include "file/filesystem.h"
#include "mix/mixfileclass.h"

// gamemd 0x6A6220 SidebarClass::Toggle_unknown_5515(int) (?)
bool SidebarClass::Toggle_unknown_5515(int mode)
{
	bool const old = unknown_bool_5515; // +0x5515
	if (mode == -1) {
		mode = old ? 0 : 1;
	}
	unknown_bool_5515 = mode == 1;
	if (old != unknown_bool_5515) {
		MapClass::Instance.RedrawSidebar(0); // slot 14 (+0x38) of `this`
		SidebarNeedsRedraw = true;           // +0x53A6
		if (!unknown_bool_5515) {
			SetCursor(0, false); // slot 18 (+0x48) of `this`
		}
	}
	return old;
}

// gamemd 0x6A6290 SidebarClass::Toggle_unknown_5514(int) (?)
bool SidebarClass::Toggle_unknown_5514(int mode)
{
	bool const old = unknown_bool_5514; // +0x5514
	if (mode == -1) {
		mode = old ? 0 : 1;
	}
	unknown_bool_5514 = mode == 1;
	if (old != unknown_bool_5514) {
		MapClass::Instance.RedrawSidebar(0); // slot 14 (+0x38) of `this`
		SidebarNeedsRedraw = true;           // +0x53A6
		if (!unknown_bool_5514) {
			SetCursor(0, false); // slot 18 (+0x48) of `this`
		}
	}
	return old;
}

// gamemd 0x6A67A0 SidebarClass::Tab_Gained_Cameos(int) (?)
void SidebarClass::Tab_Gained_Cameos(int tab)
{
	if (FirstTabWithCameos(*this) == -1 && unknown_B0B478 != nullptr) { // 0xB0B478
		unknown_5398 = 1; // +0x5398
		unknown_5394 = 0; // +0x5394
	}
	EnableButton(TabButtons[tab]); // 0xB07C48 + tab * 0x60; 0x4E1470, 0x4E1450
	if (tab == ActiveTabIndex) { // +0x539C
		UpdateScrollButtons(); // 0x6A6610
	}
}

// gamemd 0x6A6820 SidebarClass::Tab_Lost_Cameos(int) (?)
void SidebarClass::Tab_Lost_Cameos(int tab)
{
	if (Tabs[tab].CameoCount > 0) { // +0x1598 + tab * 0xF94
		UpdateScrollButtons(); // 0x6A6610
		return;
	}
	TabButtons[tab].GadgetClass::Disable(); // 0x4E1460, not through the vtable
	int const first = FirstTabWithCameos(*this);
	if (first != -1) {
		if (first == ActiveTabIndex) { // +0x539C
			return;
		}
		// SetTab (0x6A7590) in line, without its equality test.
		TabButtons[ActiveTabIndex].TurnOff(); // 0x723EB0
		StripClass & old = Tabs[ActiveTabIndex];
		old.AllowedToDraw = false; // +0x1C
		for (int i = 0; i < 60; ++i) {
			DisplayClass::Instance.RemoveButton(&SelectClass::Buttons[old.Index * 60 + i]); // 0x4F4450; +0x38
		}
		ActiveTabIndex = first;
		TabButtons[first].TurnOn(); // 0x723EA0
		StripClass & shown = Tabs[ActiveTabIndex];
		shown.AllowedToDraw = true;
		int const slots = VisibleCameoSlots(); // inlined
		for (int i = 0; i < slots; ++i) {
			SelectClass & button = SelectClass::Buttons[shown.Index * 60 + i];
			button.LinkClass::Zap(); // 0x5565F0
			DisplayClass::Instance.AddButton(&button); // 0x4F4410
		}
		CameosChanged = true; // 0x884B8F
		UpdateScrollButtons(); // 0x6A6610
		SidebarBackgroundNeedsRedraw = true; // +0x53A7
		return;
	}
	UpdateScrollButtons(); // 0x6A6610
	if (unknown_B0B478 == nullptr) { // 0xB0B478
		return;
	}
	unknown_5398 = -1; // +0x5398
	unknown_5394 = static_cast<SHPStruct const *>(unknown_B0B478)->Frames; // +0x5394; the shape's +0x06, a short widened
}

// gamemd 0x6A74A0 SidebarClass::Show_Tab(int) (?)
void SidebarClass::Show_Tab(int tab)
{
	ActiveTabIndex = tab; // +0x539C
	TabButtons[tab].TurnOn(); // 0x723EA0
	StripClass & shown = Tabs[ActiveTabIndex];
	shown.AllowedToDraw = true; // +0x1C
	int const slots = VisibleCameoSlots(); // inlined
	for (int i = 0; i < slots; ++i) {
		SelectClass & button = SelectClass::Buttons[shown.Index * 60 + i]; // +0x38
		button.LinkClass::Zap(); // 0x5565F0
		DisplayClass::Instance.AddButton(&button); // 0x4F4410
	}
	CameosChanged = true; // 0x884B8F
	UpdateScrollButtons(); // 0x6A6610
}

// gamemd 0x6A76F0 SidebarClass::Flash_Tab(int) (?)
void SidebarClass::Flash_Tab(int tab)
{
	int const frame = Unsorted::CurrentFrame; // 0xA8ED84
	int const first = 10 - frame % 10; // idiv: the remainder takes the frame's sign
	bool const even = (frame + first) / 10 % 2 == 0;
	TabButtons[tab].StartFlashing(10, first, even); // 0xB07C48 + tab * 0x60; 0x69DFC0
	CameosChanged = true; // 0x884B8F
	MapClass::Instance.RedrawSidebar(0); // 0x4F42F0 on 0x87F7E8
}

// gamemd 0x6A7760 SidebarClass::Stop_Flash_Tab(int) (?)
void SidebarClass::Stop_Flash_Tab(int tab)
{
	TabButtons[tab].StopFlashing(); // 0x69DFF0
}

// gamemd 0x6A8080 SidebarClass::Column_Offset(int) (?)
int SidebarClass::Column_Offset(int column)
{
	return CameoColumnSpacing * column; // 0xB0B4FC
}

// gamemd 0x6A8090 SidebarClass::Row_Offset(int) (?)
int SidebarClass::Row_Offset(int row)
{
	return CameoRowSpacing * row + 1; // 0xB0B500
}

// gamemd 0x6ABD10 SidebarClass::First_Tab_With_Cameos() const (?)
int SidebarClass::First_Tab_With_Cameos() const
{
	for (int tab = 0; tab < 4; ++tab) {
		if (Tabs[tab].CameoCount > 0) { // +0x1598 + tab * 0xF94
			return tab;
		}
	}
	return -1;
}

// gamemd 0x6AC3E0 SidebarClass::Visible_Rows() (?)
int SidebarClass::Visible_Rows()
{
	int const top = ScenarioClass::Instance->PlayerSideIndex != 0 ? 0x12 : 0x1A; // 0xA8B230; +0x34B8
	return (DSurface::SidebarBounds.Height - StripTop - top - 7 + DSurface::SidebarBounds.Y) / 50; // 0x886F9C, 0xB0B4F8, 0x886F94
}

// gamemd 0x6A8160 StripClass::One_Time(int) (?)
void StripClass::One_Time(int id)
{
	static_cast<void>(id);
	FileSystem::DARKEN_SHP = static_cast<SHPStruct *>(MixFileClass::Retrieve("DARKEN.SHP", false)); // 0x83F92C; 0x5B40B0; 0xB07BC0
}

// gamemd 0x6A8180 StripClass::Super_Cameo(unsigned int) (?)
SHPStruct * StripClass::Super_Cameo(unsigned index)
{
	if (index < static_cast<unsigned>(SuperWeaponTypeClass::ArrayCount)) { // 0xA8E340
		return SuperWeaponTypeClass::ArrayItems[index]->SidebarImage; // 0xA8E334; +0xB8
	}
	return nullptr;
}

namespace {

// The rows below the top of `strip` hold cameos (the strip part of
// SidebarClass::Scroll, in line in the three StripClass scrolls).
bool Rows_Below(StripClass const & strip)
{
	int const rows = SidebarClass::Visible_Rows(); // inlined
	if (HouseClass::CurrentPlayer == HouseClass::Observer) { // 0xA83D4C, 0xAC1198
		return rows / 2 + strip.TopRowIndex < SidebarClass::ObserverRowCount; // 0x884CF8; +0x44
	}
	return (strip.TopRowIndex + rows) * 2 < strip.CameoCount; // +0x54
}

} // namespace

// gamemd 0x6A8860 StripClass::Scroll_Rows(bool, int) (?)
bool StripClass::Scroll_Rows(bool up, int rows)
{
	if (!up) {
		if (!Rows_Below(*this)) {
			return false;
		}
		unknown_48 += static_cast<unsigned>(rows); // +0x48
		return true;
	}
	if (TopRowIndex == 0) { // +0x44
		return false;
	}
	unknown_48 -= static_cast<unsigned>(rows);
	return true;
}

// gamemd 0x6A8920 StripClass::Scroll(bool) (?)
// gamemd 0x6A89B0 StripClass::Scroll(bool) (?) (no function starts there: part of 0x6A8920)
bool StripClass::Scroll(bool up)
{
	if (!up) {
		if (!Rows_Below(*this)) {
			return false;
		}
		++unknown_48; // +0x48
		return true;
	}
	if (TopRowIndex == 0) { // +0x44
		return false;
	}
	--unknown_48;
	return true;
}

// gamemd 0x6A89E0 StripClass::Scroll_Page(bool) (?)
bool StripClass::Scroll_Page(bool up)
{
	int page = SidebarClass::Visible_Rows(); // inlined
	if (HouseClass::CurrentPlayer == HouseClass::Observer) { // 0xA83D4C, 0xAC1198
		page = 1;
	}
	if (!up) {
		if (!Rows_Below(*this)) { // the rows worked out again
			return false;
		}
		unknown_48 += static_cast<unsigned>(page); // +0x48
		return true;
	}
	if (TopRowIndex != 0) { // +0x44
		unknown_48 -= static_cast<unsigned>(page);
		return true;
	}
	return false;
}

// gamemd 0x6A8B10 StripClass::Flag_To_Redraw() (?)
void StripClass::Flag_To_Redraw()
{
	NeedsRedraw = true; // +0x3C
	MapClass::Instance.RedrawSidebar(0); // 0x4F42F0 on 0x87F7E8
}

// gamemd 0x6A94F0 StripClass::Cameo_Progress(int) const (?)
int StripClass::Cameo_Progress(int slot) const
{
	BuildType const * at = &Cameos[slot]; // +0x58, 0x34 each
	if constexpr (Library::Points) {
		at = Library::Gamma3::Slot(*this, slot, at); // LIBRARY Gamma3 Whiteboy fix (Ares 0.3)
	}
	BuildType const & cameo = *at;
	int progress = 0;
	if (cameo.CurrentFactory != nullptr) { // +0x0C
		progress = cameo.CurrentFactory->GetProgress(); // 0x4CA120
	}
	if (cameo.unknown_10 == 1 && progress < cameo.Progress.Value) { // +0x10, +0x14
		progress = (progress + cameo.Progress.Value) / 2;
	}
	return progress;
}

// gamemd 0x6ABA60 StripClass::Set_Factory(FactoryClass *, AbstractType, int) (?)
bool StripClass::Set_Factory(FactoryClass * factory, AbstractType kind, int index)
{
	for (int i = 0; i < CameoCount; ++i) { // +0x54
		BuildType * at = &Cameos[i]; // +0x58, 0x34 each
		if constexpr (Library::Points) {
			at = Library::Gamma3::Slot(*this, i, at); // LIBRARY Gamma3 Whiteboy fix (Ares 0.3)
		}
		BuildType & cameo = *at;
		if (cameo.ItemType == kind && cameo.ItemIndex == index) {
			cameo.CurrentFactory = factory; // +0x0C
			unknown_3D = 1;      // +0x3D
			NeedsRedraw = true;  // +0x3C
			MapClass::Instance.RedrawSidebar(0); // 0x4F42F0
			return true;
		}
	}
	return false;
}

// gamemd 0x6AC740 StripClass::Flash_Cameo(int, int) (?)
void StripClass::Flash_Cameo(int index, int frames)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma3 Whiteboy fix (Ares 0.3): the same through the whole list.
		if (Library::Gamma3::Flash_Cameo(*this, index, frames)) {
			return;
		}
	}
	for (int i = 0; i < 75; ++i) { // 0x4B
		if (Cameos[i].ItemIndex == index) { // +0x58
			Cameos[i].FlashEndFrame = Unsorted::CurrentFrame + frames; // +0x30; 0xA8ED84
			return;
		}
	}
}

// gamemd 0x6AACE0 SelectClass::Set_Slot(StripClass *, int) (?)
void SelectClass::Set_Slot(StripClass * strip, int slot)
{
	Strip = strip; // +0x2C
	Slot = slot;   // +0x30
}

// gamemd 0x6ABA20 SelectClass::Is_Hovered() const (?)
bool SelectClass::Is_Hovered() const
{
	return IsMouseOver && !Unsorted::UserInputLocked; // +0x34; 0xA8ED9C
}
