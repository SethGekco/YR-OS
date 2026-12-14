// The sidebar layer's update and each strip's (wave 18g).
#include "sidebar/sidebarclass.h"

#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "building/buildingclass.h"
#include "convert/colorscheme.h"
#include "display/displayclass.h"
#include "event/eventclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "game/typeselecting.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "library/beta2.h"
#include "library/delta1.h"
#include "library/gamma3.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "power/powerclass.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "runtime/linkclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "super/superclass.h"
#include "types/technotypeclass.h"

#include <new>

namespace {

// The rows of cameos a strip shows: VisibleCameoSlots' rows, inlined
// (the sidebar's height below StripTop and the side's 0x12 or 0x1A
// pixels, less 7, over 50).
int VisibleRows()
{
	int const top = (Library::Points ? !Library::Delta1::GDI_Positions(ScenarioClass::Instance->PlayerSideIndex == 0) // LIBRARY Delta1 (Phobos 0.1)
										   : ScenarioClass::Instance->PlayerSideIndex != 0) ? 0x12 : 0x1A; // 0xA8B230; +0x34B8
	return (DSurface::SidebarBounds.Height - top - SidebarClass::StripTop - 7 + DSurface::SidebarBounds.Y) / 50; // 0x886F9C, 0xB0B4F8, 0x886F94
}

// A sound of the rules' played as the sidebar's (VocClass::PlayGlobal with
// panning 0x2000, full volume).
void PlaySound(int index)
{
	VocClass::PlayGlobal(index, 0x2000, 1.0f, nullptr); // 0x750920
}

// A house's kills as the diplomacy and observer rows count them: the
// units and the buildings it destroyed of every house (the sum wraps).
int KillsOf(HouseClass const * house)
{
	unsigned kills = 0;
	for (int k = 0; k < 20; ++k) {
		kills += static_cast<unsigned>(house->KilledUnitsOfHouses[k]); // +0x53E4
	}
	for (int k = 0; k < 20; ++k) {
		kills += static_cast<unsigned>(house->KilledBuildingsOfHouses[k]); // +0x5438
	}
	return static_cast<int>(kills);
}

// What a house owns, as those rows count it.
int OwnedBy(HouseClass const * house)
{
	return static_cast<int>(static_cast<unsigned>(house->OwnedAircraft) + static_cast<unsigned>(house->OwnedInfantry)
		+ static_cast<unsigned>(house->OwnedBuildings) + static_cast<unsigned>(house->OwnedUnits)); // +0x2F8, +0x2F4, +0x2F0, +0x2E8
}

// Its credits, 0 when negative.
int CreditsOf(HouseClass const * house)
{
	long const money = house->Available_Money(); // IHouse slot 6 (+0x18) on +0x24
	return money < 0 ? 0 : static_cast<int>(money);
}

// Its row's colour: LightGrey for the observer, Grey once defeated, its
// own scheme otherwise.
ColorScheme * ColorOf(HouseClass const * house)
{
	if (house == HouseClass::Observer) { // 0xAC1198
		return ColorScheme::Find("LightGrey", 1); // 0x836ECC; 0x68CA50
	}
	if (house->Defeated) { // +0x1F5
		return ColorScheme::Find("Grey", 1); // 0x822728
	}
	return ColorScheme::Array.Items[house->ColorSchemeIndex]; // 0xB054D4; +0x16054
}

} // namespace

// gamemd 0x6A7780 SidebarClass::Update(int const &, Point2D const &)
void SidebarClass::Update(int const & key, Point2D const & mouse)
{
	// The mouse in the sidebar's frame.
	Point2D const local{mouse.X - DSurface::SidebarBounds.X, mouse.Y}; // 0x886F90
	if (!Unsorted::ArmageddonMode) { // 0xA8ED6B
		// Slot 54 (+0xD8) of `this`: TabClass's entry, reached through the
		// tab layer's Instance, the one map object (map/mouseclass.h).
		TabClass::Instance.Activate(1);
		for (StripClass & strip : Tabs) { // +0x1544, 0xF94 each
			strip.AI(key, local); // 0x6A8B30; its answer not looked at
		}
	}
	if (IsSidebarActive) { // +0x53A5
		// The animation over the strips (unknown_B0B478's frames).
		if (unknown_5398 == 1) { // +0x5398
			++unknown_5394; // +0x5394
			if (unknown_5394 > static_cast<SHPStruct const *>(unknown_B0B478)->Frames) { // 0xB0B478; +0x06
				unknown_5398 = 0;
				unknown_5394 = 0;
			}
		} else if (unknown_5398 == -1) {
			if (--unknown_5394 < 0) {
				unknown_5398 = 0;
				unknown_5394 = 0;
			}
		}
		// Whether the player has buildings (+0x2F0). Quirk kept (as a
		// comment): the compare's answer is tested against -1, which it
		// never is, for a branch that would toggle the byte.
		bool const had = unknown_bool_5514; // +0x5514
		unknown_bool_5514 = HouseClass::CurrentPlayer->OwnedBuildings > 0; // 0xA83D4C, not checked for null
		if (had != unknown_bool_5514) {
			MapClass::Instance.RedrawSidebar(0); // slot 14 (+0x38)
			SidebarNeedsRedraw = true; // +0x53A6
			if (!unknown_bool_5514) {
				SetCursor(0, false); // slot 18 (+0x48) of `this`
			}
		}
		int const code = key;
		if (code == 0x8066) {
			// The sell button released.
			PlaySound(RulesClass::Instance->GUIMainButtonSound); // +0x188
			SetSellMode(-1); // 0x4AC660 on `this`
		} else if (code == 0x8065) {
			// The repair button released.
			PlaySound(RulesClass::Instance->GUIMainButtonSound);
			bool toggles = false;
			if constexpr (Library::Points) {
				// LIBRARY Beta2 NoRepairButToggle (NPatch SE): the button
				// toggles the power mode.
				toggles = Library::Beta2::Repair_Button_Toggles();
			}
			if (toggles) {
				DisplayClass::Instance.SetTogglePowerMode(-1);
			} else {
				DisplayClass::Instance.SetRepairMode(-1); // 0x4AC8C0
			}
		} else if (code >= 0x80CB && code < 0x80CF) {
			// A tab button released: that strip shows.
			int const tab = code - 0x80CB;
			if (tab != ActiveTabIndex) { // +0x539C
				TabButtons[ActiveTabIndex].TurnOff(); // 0x723EB0
				StripClass & old = Tabs[ActiveTabIndex];
				old.AllowedToDraw = false; // +0x1C
				for (int i = 0; i < 60; ++i) {
					DisplayClass::Instance.RemoveButton(&SelectClass::Buttons[old.Index * 60 + i]); // 0x4F4450 on 0x87F7E8; +0x38
				}
				ActiveTabIndex = tab;
				TabButtons[tab].TurnOn(); // 0x723EA0
				StripClass & shown = Tabs[tab];
				shown.AllowedToDraw = true;
				int const slots = VisibleRows() * 2;
				for (int i = 0; i < slots; ++i) {
					SelectClass & button = SelectClass::Buttons[shown.Index * 60 + i];
					button.LinkClass::Zap(); // 0x5565F0
					DisplayClass::Instance.AddButton(&button); // 0x4F4410 on 0x87F7E8
				}
				SidebarBackgroundNeedsRedraw = true; // 0x884B8F (+0x53A7 by its address)
				UpdateScrollButtons(); // 0x6A6610
				SidebarBackgroundNeedsRedraw = true; // +0x53A7
			}
			PlaySound(RulesClass::Instance->GUITabSound); // +0x190
		} else if ((code & ~0x4000) == static_cast<int>(InitialValues::g_b0b328.ID | 0x8000)) { // 0xB0B34C
			// The scroll-down button released (Shift or not): the strip
			// scrolls a page (one row for the observer) while the rows
			// below hold something.
			InitialValues::g_b0b328.IsPressed = false; // 0xB0B354
			StripClass & strip = Tabs[ActiveTabIndex];
			bool const observer = HouseClass::CurrentPlayer == HouseClass::Observer; // 0xA83D4C, 0xAC1198
			int const step = observer ? 1 : VisibleRows();
			int const rows = VisibleRows(); // worked out again
			bool more;
			if (observer) {
				more = rows / 2 + strip.TopRowIndex < ObserverRowCount; // +0x44; 0x884CF8
			} else {
				more = (strip.TopRowIndex + rows) * 2 < strip.CameoCount; // +0x54
			}
			if (more) {
				strip.unknown_48 += step; // +0x48
				PlaySound(RulesClass::Instance->GUITabSound);
			} else {
				PlaySound(RulesClass::Instance->ScoldSound); // +0x700
			}
		} else if ((code & ~0x4000) == static_cast<int>(InitialValues::g_b0b408.ID | 0x8000)) { // 0xB0B42C
			// The scroll-up button released: a page up (a row for the
			// observer) unless at the top.
			InitialValues::g_b0b408.IsPressed = false; // 0xB0B434
			StripClass & strip = Tabs[ActiveTabIndex];
			int const step = HouseClass::CurrentPlayer == HouseClass::Observer ? 1 : VisibleRows();
			if (strip.TopRowIndex != 0) {
				strip.unknown_48 -= step;
				PlaySound(RulesClass::Instance->GUITabSound);
			} else {
				PlaySound(RulesClass::Instance->ScoldSound);
			}
		}
		// The tab buttons' flashing.
		bool flashed = false;
		for (ShapeButtonClass & button : TabButtons) { // 0xB07C48 .. 0xB07DC8
			if (button.AI()) { // 0x69E010
				flashed = true;
			}
		}
		if (flashed) {
			SidebarNeedsRedraw = true;          // +0x53A6
			ActiveStripChanged = true;          // 0xB0B518
			SidebarBackgroundNeedsRedraw = true; // 0x884B8F
			MapClass::Instance.RedrawSidebar(0); // slot 14
		}
	}
	// The sell and repair buttons follow the display's modes.
	if (!DisplayClass::Instance.SellMode && InitialValues::g_b07df8.IsOn) { // +0x11B1 (MERGE); 0xB07E25
		InitialValues::g_b07df8.TurnOff(); // 0x723EB0
	}
	if (!DisplayClass::Instance.RepairMode && InitialValues::SidebarClass_ToggleRepairButton.IsOn) { // +0x11B0; 0xB0B3CD
		InitialValues::SidebarClass_ToggleRepairButton.TurnOff();
	}
	PowerClass::Update(key, mouse); // 0x63FEA0 on `this`
}

// gamemd 0x6A8B30 StripClass::AI(int const &, Point2D const &) (?)
bool StripClass::AI(int const & key, Point2D const & mouse)
{
	(void)key;
	(void)mouse;
	bool changed = false;
	// The scroll: a row's slide (unknown_4C toward CameoRowSpacing or 0)
	// started for each pending row (unknown_48, its sign the way).
	bool sliding = unknown_3F != 0; // +0x3F
	if (!sliding) {
		int const pending = static_cast<int>(unknown_48); // +0x48
		if (pending != 0) {
			int rows = VisibleRows();
			int count = CameoCount; // +0x54
			int per = 2;
			int visible = rows * 2;
			if (HouseClass::CurrentPlayer == HouseClass::Observer) { // 0xA83D4C, 0xAC1198
				count = SidebarClass::ObserverRowCount; // 0x884CF8
				per = 1;
				rows /= 2;
				visible = rows;
			}
			if (count <= visible) {
				unknown_48 = 0;
			} else if (pending < 0) {
				if (TopRowIndex == 0) { // +0x44
					unknown_48 = 0;
				} else {
					unknown_48 = static_cast<unsigned>(pending + 1);
					unknown_3E = 0; // +0x3E: upward
					unknown_3F = 1;
					--TopRowIndex;
					unknown_4C = 0; // +0x4C
				}
			} else if ((TopRowIndex + rows) * per >= count) {
				unknown_48 = 0;
			} else {
				unknown_48 = static_cast<unsigned>(pending - 1);
				unknown_4C = static_cast<unsigned>(SidebarClass::CameoRowSpacing); // 0xB0B500
				unknown_3E = 1; // downward
				unknown_3F = 1;
			}
		}
		sliding = unknown_3F != 0;
	}
	if (sliding) {
		int offset = static_cast<int>(unknown_4C);
		if (unknown_3E != 0) {
			offset -= SidebarClass::unknown_B0B514; // 0xB0B514
			unknown_4C = static_cast<unsigned>(offset);
			if (offset <= 0) {
				unknown_3F = 0;
				unknown_4C = 0;
				++TopRowIndex;
			}
		} else {
			offset += SidebarClass::unknown_B0B514;
			unknown_4C = static_cast<unsigned>(offset);
			if (offset >= SidebarClass::CameoRowSpacing) {
				unknown_3F = 0;
				unknown_4C = 0;
			}
		}
		changed = true;
	}
	// The strip's own stage (running while unknown_40 is not -1): steps
	// up to 7, then stops. The timers' clock words take a stack word
	// nothing wrote: left as they were here.
	if (unknown_40 != 0xFFFFFFFFu) { // +0x40
		if (Progress.Timer.GetTimeLeft() == 0 && Progress.Rate != 0) { // 0x426630 on +0x08; +0x14
			Progress.Value += Progress.Step; // +0x00, +0x18
			Progress.HasChanged = true;      // +0x04
			changed = true;
			Progress.Timer.StartTime = Unsorted::CurrentFrame; // 0xA8ED84
			Progress.Timer.TimeLeft = Progress.Rate;
			if (Progress.Value >= 7) {
				Progress.Timer.StartTime = Unsorted::CurrentFrame;
				Progress.Timer.TimeLeft = 0;
				Progress.Rate = 0;
				Progress.Value = 0;
				unknown_40 = 0xFFFFFFFFu;
			}
		} else {
			Progress.HasChanged = false;
		}
	}
	if (TabClass::Instance.unknown_53A0 > Unsorted::CurrentFrame) { // 0x884B88: the map object's +0x53A0 by its address
		changed = true;
	}
	// The first two tabs flash while one of their superweapons is ready or
	// a building of theirs is done.
	if (Index == 0 || Index == 1) { // +0x38
		bool flash = false;
		for (int i = 0; i < CameoCount && !flash; ++i) {
			BuildType const * at = &Cameos[i]; // +0x58, 0x34 each
			if constexpr (Library::Points) {
				at = Library::Gamma3::Slot(*this, i, at); // LIBRARY Gamma3 Whiteboy fix (Ares 0.3)
			}
			BuildType const & cameo = *at;
			if (cameo.ItemType == AbstractType::Special) { // +0x04: 0x1F
				SuperClass * const super = HouseClass::CurrentPlayer->Supers.Items[cameo.ItemIndex]; // +0x258
				flash = super != nullptr && super->ShouldFlashTab(); // 0x6CE1A0
			} else if (FactoryClass * const factory = cameo.CurrentFactory) { // +0x0C
				if (factory->IsDone()) { // 0x4CA130
					ObjectClass * const object = factory->GetObject(); // 0x4CA160
					flash = object != nullptr && object->WhatAmI() == AbstractType::Building; // slot 11 (+0x2C): 6
				}
			}
		}
		if (flash) {
			int const frame = Unsorted::CurrentFrame;
			int const first = 10 - frame % 10;
			SidebarClass::TabButtons[Index].StartFlashing(10, first, (first + frame) / 10 % 2 == 0); // 0x69DFC0
			TabClass::Instance.SidebarBackgroundNeedsRedraw = true; // 0x884B8F, by its address
			MapClass::Instance.RedrawSidebar(0); // 0x4F42F0 on 0x87F7E8, called directly
		} else {
			SidebarClass::TabButtons[Index].StopFlashing(); // 0x69DFF0
		}
	}
	// What the factories finished.
	if (unknown_3D != 0) { // +0x3D
		for (int i = 0; i < CameoCount; ++i) {
			BuildType * at = &Cameos[i];
			if constexpr (Library::Points) {
				at = Library::Gamma3::Slot(*this, i, at); // LIBRARY Gamma3 Whiteboy fix (Ares 0.3)
			}
			BuildType & cameo = *at;
			FactoryClass * const factory = cameo.CurrentFactory;
			if (factory == nullptr || !factory->HasProgressChanged()) { // 0x4C9C60
				continue;
			}
			changed = true;
			if (!factory->IsDone()) {
				continue;
			}
			ObjectClass * const object = factory->GetObject();
			if (object == nullptr) {
				continue;
			}
			AbstractType const kind = object->WhatAmI();
			if (kind == AbstractType::Unit || kind == AbstractType::Aircraft || kind == AbstractType::Infantry) { // 1, 2, 0xF
				// Placed at once: a Place event for it (the zero cell).
				CellStruct const cell{InitialValues::g_b07dd8, InitialValues::g_b07dda}; // 0xB07DD8
				int const naval = object->GetTechnoType()->Naval ? 1 : 0; // slot 33 (+0x84); +0xCCE
				EventClass const event(object->GetOwningHouseIndex(), EventType::Place, kind, -1, naval, cell); // slot 14; 0x4C6AE0
				EventClass::OutList.Add(event); // QueueClass::Add inlined; its answer not looked at
				cameo.unknown_10 = 0; // +0x10
			} else if (kind == AbstractType::Building) { // 6
				VoxClass::Play("EVA_ConstructionComplete", -1, -1); // 0x83FA80; 0x752700
				// The building given to the seam is the object when it is a
				// building (always here), else none.
				Game::SetSidebarTabObject(
					object->WhatAmI() == AbstractType::Building ? static_cast<BuildingClass *>(object) : nullptr); // 0x734250
			}
		}
	}
	// The cameos being built (unknown_10 1) follow their factories.
	for (int i = 0; i < CameoCount; ++i) {
		BuildType * at = &Cameos[i];
		if constexpr (Library::Points) {
			at = Library::Gamma3::Slot(*this, i, at); // LIBRARY Gamma3 Whiteboy fix (Ares 0.3)
		}
		BuildType & cameo = *at;
		if (cameo.unknown_10 != 1) {
			continue;
		}
		FactoryClass * const factory = cameo.CurrentFactory;
		if (factory != nullptr && (factory->Production.Rate == 0 || factory->IsSuspended // +0x38, +0x70
			|| factory->IsOnHold())) { // 0x4C9C50
			// Stopped: the progress waits.
			cameo.Progress.Rate = 0;                                  // +0x28
			cameo.Progress.Timer.StartTime = Unsorted::CurrentFrame; // +0x1C
			cameo.Progress.Timer.TimeLeft = 0;                        // +0x24
			cameo.Progress.Value = 0;                                 // +0x14
		}
		if (cameo.Progress.Timer.GetTimeLeft() == 0 && cameo.Progress.Rate != 0) {
			cameo.Progress.HasChanged = true; // +0x18
			cameo.Progress.Value += cameo.Progress.Step; // +0x2C
			changed = true;
			cameo.Progress.Timer.StartTime = Unsorted::CurrentFrame;
			cameo.Progress.Timer.TimeLeft = cameo.Progress.Rate;
			if (cameo.Progress.Value > 0x34) {
				cameo.Progress.Timer.StartTime = Unsorted::CurrentFrame;
				cameo.Progress.Rate = 0;
				cameo.Progress.Timer.TimeLeft = 0;
			}
		} else {
			cameo.Progress.HasChanged = false;
		}
	}
	// The observer's table, while this strip is the one drawn.
	if (AllowedToDraw && HouseClass::CurrentPlayer == HouseClass::Observer) { // +0x1C
		SidebarClass & sidebar = TabClass::Instance; // the rows are the map object's, by their addresses (0x884B94 ..)
		for (int row = 0; row < SidebarClass::ObserverRowCount; ++row) { // 0x884CF8, read each step
			HouseClass * const house = sidebar.DiplomacyHouses[row]; // 0x884B94
			if (house == nullptr) {
				continue;
			}
			if (sidebar.unknown_550C != 0 && SessionClass::Instance.GameMode == 4) { // 0x884CF4; 0xA8B238
				if (WOL::TLadder * const ladder = WOL::FindLadder(house->UIName)) { // +0x1602A; 0x77DA50
					sidebar.unknown_544C[row] = static_cast<int>(ladder->rung); // 0x884C34; +0x1C
					sidebar.unknown_546C[row] = ladder->points;      // +0x10
					sidebar.unknown_548C[row] = ladder->wins;        // +0x08
					sidebar.unknown_54AC[row] = ladder->losses;      // +0x0C
					sidebar.unknown_54CC[row] = ladder->disconnects; // +0x20
					sidebar.unknown_54EC[row] = ladder->win_streak;  // +0x30
					delete ladder; // 0x7C8B3D
					changed = true;
				}
			}
			// The row is redone when any of it differs (each part read only
			// while the ones before match).
			bool same = sidebar.DiplomacyKills[row] == KillsOf(house)   // 0x884BB4
				&& sidebar.DiplomacyOwned[row] == OwnedBy(house)          // 0x884BD4
				&& sidebar.DiplomacyPowerDrain[row] == CreditsOf(house)   // 0x884BF4
				&& sidebar.DiplomacyColors[row] == ColorOf(house);        // 0x884C14
			if (same) {
				continue;
			}
			changed = true;
			sidebar.DiplomacyKills[row] = KillsOf(house);
			sidebar.DiplomacyOwned[row] = OwnedBy(house);
			sidebar.DiplomacyPowerDrain[row] = CreditsOf(house);
			sidebar.DiplomacyColors[row] = ColorOf(house);
		}
		sidebar.unknown_550C = 0;
	}
	if (changed) {
		SidebarClass & sidebar = TabClass::Instance; // by its addresses
		// Quirk kept (as a comment): the strip's index is compared with
		// itself (ActiveTabIndex against ActiveTabIndex), so this always runs.
		sidebar.SidebarNeedsRedraw = true;                      // 0x884B8E
		sidebar.Tabs[sidebar.ActiveTabIndex].NeedsRedraw = true; // 0x880D68 + 0xF94 * 0x884B84
		MapClass::Instance.RedrawSidebar(0);                    // 0x4F42F0, called directly
		NeedsRedraw = true;                                     // +0x3C
		MapClass::Instance.RedrawSidebar(0);
		sidebar.SidebarBackgroundNeedsRedraw = true;            // 0x884B8F
		SidebarClass::ActiveStripChanged = true;                // 0xB0B518
	}
	return changed;
}

// gamemd 0x6AC5D0 SidebarClass::Load(IStream *)
long SidebarClass::Load(IStream * stream)
{
	return RadarClass::Load(stream); // 0x6568A0 on `this`
}

// gamemd 0x6AC5E0 SidebarClass::Save(IStream *)
long SidebarClass::Save(IStream * stream)
{
	return RadarClass::Save(stream); // 0x656AC0 on `this`
}
