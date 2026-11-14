#include "sidebar/sidebarclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "platform/mouse.h"
#include "techno/technoclass.h"
#include "types/objecttypeclass.h"
#include "types/technotypeclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "audio/voxclass.h"
#include "graphics/surface.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "runtime/linkclass.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "super/superweapontypeclass.h"
#include "ui/tooltipmanager.h"
#include "unittype/unittypeclass.h"

#include "movie/movie.h"
#include "platform/wprintf.h"
#include "power/powerclass.h"
#include "radar/radarclass.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "text/stringtable.h"

#include <cstdarg>
#include <cstddef>

TabClass TabClass::Instance;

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
		return 1;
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

// pending 0x6D0A20 TabClass::Draw(bool)
void TabClass::Draw(bool full)
{
	Pending::Call<void>(0x6D0A20, this, full);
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

ScrollClass ScrollClass::Instance;

// gamemd 0x6938C0 ScrollClass::CancelBand() (?)
void ScrollClass::CancelBand()
{
	// MERGE: `this` in the executable (the Map object).
	DisplayClass::Instance.CancelBand(); // 0x4AEAD0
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
		tab = 1;
	} else {
		// Memory-unsafe in the original (the strip before the first is
		// read); here such a kind has no cameo.
		return false;
	}
	StripClass & strip = Tabs[tab]; // +0x1544, 0xF94 each
	for (int i = 0; i < strip.CameoCount; ++i) { // +0x54
		BuildType & cameo = strip.Cameos[i]; // +0x58, 0x34 each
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

ShapeButtonClass SidebarClass::TabButtons[4];      // 0xB07C48
int SidebarClass::StripTop = 0;                     // 0xB0B4F8
int SidebarClass::ObserverRowCount = 0;             // 0x884CF8
int Unsorted::WSDialogCount = 0;                    // 0xA8ED8C
int SidebarClass::unknown_B0B478 = 0;               // 0xB0B478
bool SidebarClass::CameosChanged = false;           // 0x884B8F
bool SidebarClass::ActiveStripChanged = false;      // 0xB0B518
WideChar SidebarClass::TooltipBuffer[0x42] = {};    // 0xB07BC4
WideChar SidebarClass::DisabledTipBuffer[0x100] = {}; // 0xB079B0
bool StripClass::HideName = false;                  // 0x884B8C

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
		return 1;
	default:
		return -1;
	}
}

// The first tab that lists a cameo, -1 for none.
int FirstTabWithCameos(SidebarClass const & sidebar)
{
	for (int tab = 0; tab < 4; ++tab) {
		if (sidebar.Tabs[tab].CameoCount > 0) { // +0x1598 + tab * 0xF94
			return tab;
		}
	}
	return -1;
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
	++CameoCount; // +0x54
	if (CameoCount <= 0) {
		return;
	}
	// The slot just past the old end is asked too (it holds what the
	// memory held: an empty slot sorts after everything).
	int slot = 0;
	while (!BuildType::SortsBefore(kind, index, Cameos[slot].ItemType, Cameos[slot].ItemIndex)) { // 0x6A8420
		++slot;
		if (slot >= CameoCount) {
			// No place found: the count stays up (kept).
			return;
		}
		if (slot >= 75) {
			// Memory-unsafe in the original (the slot past the 75th, in
			// the next strip or the sidebar's fields, is read); here the
			// cameo has no place.
			return;
		}
	}
	// The slots from `slot` move down one. Memory-unsafe in the original
	// when the strip held 75 already (the last one is written past the
	// array); here it is dropped.
	int const last = CameoCount - 1 < 75 ? CameoCount - 1 : 74;
	for (int i = last; i > slot; --i) {
		Cameos[i] = Cameos[i - 1]; // 0x34 bytes
	}
	BuildType & cameo = Cameos[slot]; // +0x58 + slot * 0x34
	cameo.ItemType = kind;   // +0x04
	cameo.ItemIndex = index; // +0x00
	if (kind == AbstractType::BuildingType) {
		// The int result is stored over IsAlt's word (+0x08..+0x0B).
		cameo.IsAlt = ObjectTypeClass::IsBuildCat5(kind, index) != 0; // 0x5004E0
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
	int const firstBefore = FirstTabWithCameos(*this);
	int const tab = TabOfKind(kind, index); // GetObjectTabIdx inlined
	if (tab < 0) {
		// Memory-unsafe in the original (the strip before the first is
		// read and, when its count allows, written); here such a kind has
		// no cameo.
		return false;
	}
	StripClass & strip = Tabs[tab]; // +0x1544 + tab * 0xF94
	if (strip.CameoCount > 75) { // 0x4B
		return false;
	}
	for (int i = 0; i < strip.CameoCount; ++i) {
		if (strip.Cameos[i].ItemType == kind && strip.Cameos[i].ItemIndex == index) {
			return false;
		}
	}
	if (Unsorted::ScenarioInit == 0 && kind != AbstractType::Super) { // 0xA8E7AC; 0x1F
		VoxClass::Play("EVA_NewConstructionOptions", -1, -1); // 0x83FA64; 0x752700
	}
	strip.AddCameo(kind, index); // 0x6A8710
	strip.NeedsRedraw = true; // +0x3C
	CameosChanged = true;     // 0x884B8F
	if (FirstTabWithCameos(*this) == -1 && unknown_B0B478 != 0) { // 0xB0B478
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
	for (int i = 0; i < 75; ++i) { // 0x4B, not CameoCount
		if (strip.Cameos[i].ItemIndex == index) { // the kind is not compared (kept)
			strip.Cameos[i].FlashEndFrame = Unsorted::CurrentFrame + frames; // +0x30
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
// (0x6CFD40) as the callers here have it inlined. The original reads
// ButtonSlots[index] unchecked; the constructor stores -1 for a name it
// does not find (none is missing from the table), which reads the word
// before the slots; here an index outside the slots names no button.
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

SelectClass::SelectClass()
	: ControlClass(0, 0, 0, 0x3C, 0x30, 0x19, false)
{
}

// gamemd 0x6A4C10 SBGadgetClass::Instance initializer (?)
SBGadgetClass SBGadgetClass::Instance; // 0xB07E58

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

// pending 0x6AAD00 SelectClass::Action(unsigned, unsigned *, KeyModifier)
bool SelectClass::Action(unsigned flags, unsigned * key, KeyModifier modifier)
{
	return Pending::Call<bool>(0x6AAD00, this, flags, key, modifier);
}

#include "factory/factoryclass.h"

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
			BuildType & cameo = Cameos[i]; // +0x58, 0x34 each
			if (cameo.CurrentFactory == factory) { // +0x0C
				// Deliberate: with a null factory every cameo without one
				// matches and the original calls AbandonProduction on null
				// (a fault); here the call is left out.
				if (factory != nullptr) {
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
	if (tab < 0) {
		return false;
	}
	return Tabs[tab].AbandonFactory(factory); // +0x1544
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
	if (index >= CameoCount || CameoCount >= 75) { // +0x54; the second compares the count, not the index
		return nullptr;
	}
	if (index < 0) {
		// Memory-unsafe in the original (a slot before the array is read);
		// no tip here.
		return nullptr;
	}
	BuildType const & cameo = Cameos[index]; // +0x58, 0x34 each
	if (cameo.ItemType == AbstractType::Special) { // +0x04; 0x1F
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
	WideChar const * tip = PowerClass::Instance.GetToolTip(id); // 0x640450 (MERGE: this object)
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
