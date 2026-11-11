#include "sidebar/sidebarclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "platform/mouse.h"
#include "techno/technoclass.h"
#include "types/objecttypeclass.h"
#include "types/technotypeclass.h"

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
