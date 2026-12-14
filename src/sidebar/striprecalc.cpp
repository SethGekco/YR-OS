// A strip's cameo buttons on and off the map's list, a cameo added once,
// the cameo list rechecked against what the player can build, and the
// sidebar's calls of these (wave 18g).
#include "sidebar/sidebarclass.h"

#include "audio/voxclass.h"
#include "building/buildingclass.h"
#include "display/displayclass.h"
#include "event/eventclass.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "house/houseclass.h"
#include "library/gamma3.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "runtime/fixes.h"
#include "runtime/linkclass.h"
#include "super/superclass.h"
#include "types/technotypeclass.h"

#include <vector>

namespace {

// The 240 cameo buttons are 60 a strip; a strip taller than 30 rows runs
// into the next strip's buttons, as in the original. Modelling: past the
// 240 the executable reaches its globals after 0xB0B300, which the host
// does not lay out as the executable does (nothing here could have the
// executable's effect); those buttons are left out.
SelectClass * CameoButton(int index, int slot)
{
	int const which = slot + index * 60; // +0x38
	if (which < 0 || which >= 240) {
		return nullptr;
	}
	return &SelectClass::Buttons[which]; // 0xB07E80, 0x38 each
}

// Takes `button` out of its list and puts it on the map's (0x87F7E8).
void PutOn(SelectClass * button)
{
	if (button == nullptr) {
		return;
	}
	button->LinkClass::Zap();                 // 0x5565F0
	DisplayClass::Instance.AddButton(button); // 0x4F4410
}

// The words a dropped slot of the "before" copy and the freed last slot
// get: kind None, index 0 (the scan for a slot that showed skips these).
bool IsEmptySlot(BuildType const & slot)
{
	return slot.ItemIndex == 0 && slot.ItemType == AbstractType::None;
}

} // namespace

// gamemd 0x6AC870 StageClass::StageClass() (?)
void ConstructStage(StageClass & stage)
{
	stage.Value = 0;                                // +0x00
	stage.HasChanged = false;                       // +0x04
	stage.Timer.StartTime = Unsorted::CurrentFrame; // +0x08; 0xA8ED84
	stage.Timer.TimeLeft = 0;                       // +0x10
	stage.Rate = 0;                                 // +0x14
	stage.Step = 1;                                 // +0x18
}

// gamemd 0x6A8330 StripClass::AddButtons() (?)
void StripClass::AddButtons()
{
	int const slots = SidebarClass::VisibleCameoSlots(); // inlined
	for (int slot = 0; slot < slots; ++slot) {
		PutOn(CameoButton(Index, slot));
	}
	SidebarClass::CameosChanged = true; // 0x884B8F
}

// gamemd 0x6A93F0 StripClass::Activate() (?)
void StripClass::Activate()
{
	AllowedToDraw = true; // +0x1C
	int const slots = SidebarClass::VisibleCameoSlots(); // inlined
	for (int slot = 0; slot < slots; ++slot) {
		PutOn(CameoButton(Index, slot));
	}
	SidebarClass::CameosChanged = true; // 0x884B8F
}

// gamemd 0x6A94B0 StripClass::Deactivate() (?)
void StripClass::Deactivate()
{
	AllowedToDraw = false; // +0x1C
	for (int slot = 0; slot < 60; ++slot) {
		if (SelectClass * const button = CameoButton(Index, slot)) {
			DisplayClass::Instance.RemoveButton(button); // 0x4F4450 on 0x87F7E8
		}
	}
}

// gamemd 0x6A87F0 StripClass::AddUnique(AbstractType, int) (?)
bool StripClass::AddUnique(AbstractType kind, int index)
{
	bool full = CameoCount > 75; // +0x54
	if constexpr (Library::Points) {
		full = full && !Library::Gamma3::Cameos_Unbounded(); // LIBRARY Gamma3 Whiteboy fix (Ares 0.3)
	}
	if (full) {
		return false;
	}
	for (int i = 0; i < CameoCount; ++i) {
		BuildType * at = &Cameos[i];
		if constexpr (Library::Points) {
			at = Library::Gamma3::Slot(*this, i, at); // LIBRARY Gamma3 Whiteboy fix (Ares 0.3)
		}
		if (at->ItemType == kind && at->ItemIndex == index) { // +0x5C, +0x58
			return false;
		}
	}
	if (Unsorted::ScenarioInit == 0 && kind != AbstractType::Special) { // 0xA8E7AC; 0x1F
		VoxClass::Play("EVA_NewConstructionOptions", -1, -1); // 0x83FA64; 0x752700
	}
	AddCameo(kind, index); // 0x6A8710
	NeedsRedraw = true;    // +0x3C
	SidebarClass::CameosChanged = true; // 0x884B8F
	return true;
}

// gamemd 0x6AA600 StripClass::Recalc() (?)
bool StripClass::Recalc()
{
	if (Unsorted::ArmageddonMode || CameoCount == 0) { // 0xA8ED6B; +0x54
		return false;
	}
	bool removed = false;
	int const shown = SidebarClass::VisibleCameoSlots(); // inlined

	// The cameos showing, copied into an array the original allocates
	// (operator new, the count in front) with each slot's stage built
	// (0x6AC870, at +0x14 of each). Modelling: a slot past the list keeps
	// what the heap held there in the executable, which cannot be had;
	// here it is kind None and index 0 (an empty slot).
	std::vector<BuildType> before(static_cast<std::size_t>(shown > 0 ? shown : 0));
	for (BuildType & slot : before) {
		slot.ItemIndex = 0;
		slot.ItemType = AbstractType::None;
		slot.IsAlt = false;
		slot.CurrentFactory = nullptr;
		slot.unknown_10 = 0;
		ConstructStage(slot.Progress);
		slot.FlashEndFrame = 0;
	}
	for (int i = 0; i < shown; ++i) {
		int const listed = i + TopRowIndex * 2; // +0x44
		if (listed >= 0 && listed < CameoCount) {
			BuildType const * at = &Cameos[listed];
			if constexpr (Library::Points) {
				at = Library::Gamma3::Slot(*this, listed, at); // LIBRARY Gamma3 Whiteboy fix (Ares 0.3)
			}
			before[static_cast<std::size_t>(i)] = *at; // 0x34 bytes
		}
	}

	for (int i = 0; i < CameoCount; ++i) {
		BuildType * at = &Cameos[i]; // +0x58 + i * 0x34
		if constexpr (Library::Points) {
			at = Library::Gamma3::Slot(*this, i, at); // LIBRARY Gamma3 Whiteboy fix (Ares 0.3)
		}
		BuildType & cameo = *at;
		TechnoTypeClass * const type = TechnoTypeClass::GetByTypeAndIndex(cameo.ItemType, cameo.ItemIndex); // 0x48DCD0
		HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
		bool keep;
		if (type != nullptr) {
			BuildingClass * const factory = type->FindFactory(true, false, false, player); // slot 37
			keep = factory != nullptr
				&& factory->Owner->CanBuild(type, false, true) != CanBuildResult::Unbuildable; // +0x21C; 0x4F7870
		} else {
			// A superweapon: the player's (Supers) still present.
			keep = static_cast<unsigned>(cameo.ItemIndex) < static_cast<unsigned>(player->Supers.Count) // +0x264
				&& player->Supers.Items[cameo.ItemIndex]->IsPresent; // +0x258; +0x6D
		}
		if (keep) {
			continue;
		}
		if (cameo.CurrentFactory != nullptr) { // +0x0C
			// The type's Naval (+0xCCE) is read without a type too (an
			// access violation for a superweapon cameo with a factory), as
			// in the original.
			bool naval;
			if constexpr (Fixes::Enabled) {
				// FIX RecalcSuperNoType: the executable reads Naval through
				// the null type of a superweapon cameo with a factory (a
				// fault); this counts it as not naval.
				naval = type != nullptr && type->Naval;
			} else {
				naval = type->Naval; // +0xCCE, unchecked
			}
			EventClass const abandon(player->ArrayIndex, EventType::Abandon, static_cast<int>(cameo.ItemType),
				cameo.ItemIndex, naval); // +0x30; 0x4C6970
			EventClass::OutList.Add(abandon); // QueueClass::Add inlined
			if (cameo.ItemType == AbstractType::BuildingType || cameo.ItemType == AbstractType::Building) {
				DisplayClass & display = DisplayClass::Instance; // 0x87F7E8
				display.CurrentBuilding = nullptr;               // +0x11A4 (0x88098C)
				display.CurrentBuildingType = nullptr;           // +0x11A8
				display.CurrentBuildingOwnerArrayIndex = -1;     // +0x11AC
				display.SetActiveFoundation(nullptr);            // 0x4A8BF0
			}
		}
		if (type != nullptr) {
			bool const naval = type->Naval; // +0xCCE
			if (player->GetPrimaryFactory(type->WhatAmI(), naval, 0) != nullptr) { // slot 11; 0x500510
				EventClass const all(player->ArrayIndex, EventType::AbandonAll, static_cast<int>(cameo.ItemType),
					cameo.ItemIndex, naval);
				EventClass::OutList.Add(all);
			}
		}
		// The copy's slots of this cameo emptied (a fresh slot: the
		// original leaves unknown_10, the timer's Clock word and
		// FlashEndFrame to its stack; zero here).
		for (BuildType & slot : before) {
			if (slot.ItemIndex == cameo.ItemIndex && slot.ItemType == cameo.ItemType) {
				slot.ItemIndex = 0;
				slot.ItemType = AbstractType::None;
				slot.IsAlt = false;
				slot.CurrentFactory = nullptr;
				slot.unknown_10 = 0;
				slot.Progress.Value = 0;
				slot.Progress.HasChanged = false;
				slot.Progress.Timer.StartTime = Unsorted::CurrentFrame;
				slot.Progress.Timer.TimeLeft = 0;
				slot.Progress.Rate = 0;
				slot.Progress.Step = 1;
				slot.FlashEndFrame = 0;
			}
		}
		// The rest move up (memcpy 0x7CA090, which copies forward here).
		bool shifted = false;
		if constexpr (Library::Points) {
			shifted = Library::Gamma3::Shift_Cameos_Up(*this, i); // LIBRARY Gamma3 Whiteboy fix (Ares 0.3)
		}
		if (shifted) {
		} else if (CameoCount > 1 && i < CameoCount - 1) {
			for (int k = i; k < CameoCount - 1; ++k) {
				Cameos[k] = Cameos[k + 1];
			}
		}
		removed = true;
		BuildType * end = &Cameos[CameoCount - 1];
		if constexpr (Library::Points) {
			end = Library::Gamma3::Slot(*this, CameoCount - 1, end); // LIBRARY Gamma3 Whiteboy fix (Ares 0.3)
		}
		BuildType & last = *end;
		last.ItemIndex = 0;                    // +0x58
		last.ItemType = AbstractType::None;    // +0x5C
		last.IsAlt = false;                    // +0x60 (the word)
		last.CurrentFactory = nullptr;         // +0x64
		last.unknown_10 = 0;                   // +0x68
		last.Progress.Value = 0;               // +0x6C
		last.Progress.Timer.StartTime = Unsorted::CurrentFrame; // +0x74
		// The Clock word (+0x78) gets a stack word; it carries no data and
		// is left. HasChanged (+0x70) and Step (+0x84) are not written.
		last.Progress.Timer.TimeLeft = 0;      // +0x7C
		last.Progress.Rate = 0;                // +0x80
		last.FlashEndFrame = 0;                // +0x88
		--CameoCount;
		NeedsRedraw = true; // +0x3C
		--i; // the slot is looked at again
	}

	SidebarClass & map = TabClass::Instance; // 0x87F7E8, by its address
	if (map.Tabs[Index].CameoCount > 0) { // 0x880D80 + Index * 0xF94
		map.UpdateScrollButtons(); // 0x6A6610
	} else {
		SidebarClass::TabButtons[Index].GadgetClass::Disable(); // 0xB07C48 + Index * 0x60; 0x4E1460
		int tab = -1;
		for (int t = 0; t < 4; ++t) {
			if (map.Tabs[t].CameoCount > 0) {
				tab = t;
				break;
			}
		}
		if (tab == -1) {
			map.UpdateScrollButtons();
			if (SidebarClass::unknown_B0B478 != nullptr) { // 0xB0B478
				map.unknown_5398 = -1; // 0x884B80
				map.unknown_5394 = static_cast<SHPStruct *>(SidebarClass::unknown_B0B478)->Frames; // 0x884B7C; +0x06
			}
		} else if (tab != map.ActiveTabIndex) { // 0x884B84
			SidebarClass::TabButtons[map.ActiveTabIndex].TurnOff(); // 0x723EB0
			map.Tabs[map.ActiveTabIndex].AllowedToDraw = false;     // 0x880D2C + 0x1C
			map.Tabs[map.ActiveTabIndex].RemoveButtons();           // 0x6A83E0
			map.ActiveTabIndex = tab;
			SidebarClass::TabButtons[tab].TurnOn(); // 0x723EA0
			map.Tabs[tab].AllowedToDraw = true;
			map.Tabs[tab].AddButtons();             // 0x6A8330
			map.UpdateScrollButtons();
			SidebarClass::CameosChanged = true;     // 0x884B8F
		}
	}

	if (removed) {
		int first = -1;
		for (int j = 0; j < shown; ++j) {
			if (!IsEmptySlot(before[static_cast<std::size_t>(j)])) {
				first = j;
				break;
			}
		}
		bool placed = false;
		if (first != -1 && CameoCount != 0) {
			BuildType const & showed = before[static_cast<std::size_t>(first)];
			for (int k = 0; k < CameoCount; ++k) {
				BuildType const * at = &Cameos[k];
				if constexpr (Library::Points) {
					at = Library::Gamma3::Slot(*this, k, at); // LIBRARY Gamma3 Whiteboy fix (Ares 0.3)
				}
				if (at->ItemIndex == showed.ItemIndex && at->ItemType == showed.ItemType) {
					// Quirk kept: `first` counts from the top row shown and
					// `k` from the list's start, so a cameo that did not
					// move still moves the row by TopRowIndex.
					int const row = TopRowIndex - (first - k) / 2;
					int const limit = (CameoCount - shown) / 2;
					TopRowIndex = row;
					int const lower = row < limit ? row : limit;
					TopRowIndex = lower < 0 ? 0 : lower;
					placed = true;
					break;
				}
			}
		}
		if (!placed) {
			TopRowIndex = 0;
		}
		SidebarClass::CameosChanged = true; // 0x884B8F
	}
	return removed;
}

// gamemd 0x6A7D20 SidebarClass::Recalc() (?)
void SidebarClass::Recalc()
{
	bool redraw = false;
	for (int tab = 0; tab < 4; ++tab) {
		if (Tabs[tab].Recalc() && tab == ActiveTabIndex) { // 0x6AA600; +0x539C
			Tabs[tab].NeedsRedraw = true; // +0x1580 + tab * 0xF94
			redraw = true;
		}
	}
	if (redraw) {
		SidebarNeedsRedraw = true; // +0x53A6
		RedrawSidebar(0); // slot 14 (+0x38) of `this`
	}
}

// gamemd 0x6A5ED0 SidebarClass::RepaintActiveSoon() (?)
void SidebarClass::RepaintActiveSoon()
{
	SidebarNeedsRedraw = true;             // +0x53A6
	Tabs[ActiveTabIndex].NeedsRedraw = true; // +0x1580 + ActiveTabIndex * 0xF94
	RedrawSidebar(0);                      // 0x4F42F0 on `this`
	if (unknown_53A0 <= Unsorted::CurrentFrame) { // 0xA8ED84
		unknown_53A0 = Unsorted::CurrentFrame + 2;
	}
}
