#include "library/gamma3.h"

#include "building/buildingclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "map/mouseclass.h"
#include "sidebar/sidebarclass.h"
#include "super/superclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <deque>

// Not game functions: library Gamma 3, Ares 0.3, the Whiteboy fix
// (bugfixes/type2/whiteboybug): a sidebar tab lists any number of cameos,
// not 75; gamma3.h.

namespace Library {
namespace Gamma3 {

namespace {

// The cameos past a strip's 75th, by strip (the tab's index, 0 to 3). A
// deque: a slot keeps its address while more are added.
std::deque<BuildType> Extra[4];

BuildType Empty_Cameo()
{
	BuildType cameo;
	cameo.Construct();
	cameo.ItemIndex = 0;
	cameo.ItemType = AbstractType::None;
	return cameo;
}

std::deque<BuildType> & Extra_Of(StripClass const & strip)
{
	return Extra[strip.Index & 3];
}

} // namespace

bool Cameos_Unbounded()
{
	return In_Series();
}

BuildType & Cameo(StripClass & strip, int slot)
{
	if (slot < 75) {
		return strip.Cameos[slot < 0 ? 0 : slot];
	}
	std::deque<BuildType> & list = Extra_Of(strip);
	std::size_t const at = static_cast<std::size_t>(slot - 75);
	while (list.size() <= at) {
		list.push_back(Empty_Cameo());
	}
	return list[at];
}

BuildType const & Cameo_Read(StripClass const & strip, int slot)
{
	static BuildType const empty = Empty_Cameo();
	if (slot >= 0 && slot < 75) {
		return strip.Cameos[slot];
	}
	std::deque<BuildType> const & list = Extra_Of(strip);
	if (slot < 0 || static_cast<std::size_t>(slot - 75) >= list.size()) {
		return empty;
	}
	return list[static_cast<std::size_t>(slot - 75)];
}

BuildType * Slot(StripClass & strip, int slot, BuildType * own)
{
	return Cameos_Unbounded() ? &Cameo(strip, slot) : own;
}

BuildType const * Slot(StripClass const & strip, int slot, BuildType const * own)
{
	return Cameos_Unbounded() ? &Cameo_Read(strip, slot) : own;
}

bool Add_Cameo(StripClass & strip, AbstractType kind, int index)
{
	if (!Cameos_Unbounded()) {
		return false;
	}
	// StripClass::AddCameo through the list: the place found from the
	// first slot on (the one just past the old end is asked too, an empty
	// one that nothing goes after), the slots from there move down one.
	++strip.CameoCount;
	if (strip.CameoCount <= 0) {
		return true;
	}
	int slot = 0;
	while (!BuildType::SortsBefore(kind, index, Cameo(strip, slot).ItemType, Cameo(strip, slot).ItemIndex)) {
		++slot;
		if (slot >= strip.CameoCount) {
			return true; // no place: the count stays up, as gamemd's
		}
	}
	for (int i = strip.CameoCount - 1; i > slot; --i) {
		Cameo(strip, i) = Cameo(strip, i - 1);
	}
	BuildType & cameo = Cameo(strip, slot);
	cameo.ItemType = kind;
	cameo.ItemIndex = index;
	if (kind == AbstractType::BuildingType) {
		cameo.IsAlt = ObjectTypeClass::IsBuildCat5(kind, index) != 0;
	}
	cameo.CurrentFactory = nullptr;
	cameo.unknown_10 = 0;
	cameo.Progress.Value = 0;
	cameo.Progress.Rate = 0;
	cameo.Progress.Timer.StartTime = Unsorted::CurrentFrame;
	cameo.Progress.Timer.TimeLeft = 0;
	cameo.FlashEndFrame = 0;
	return true;
}

bool Shift_Cameos_Up(StripClass & strip, int slot)
{
	if (!Cameos_Unbounded()) {
		return false;
	}
	for (int k = slot; k < strip.CameoCount - 1; ++k) {
		Cameo(strip, k) = Cameo(strip, k + 1);
	}
	return true;
}

int Flash_Bound(StripClass const & strip)
{
	if (Cameos_Unbounded() && strip.CameoCount > 75) {
		return strip.CameoCount;
	}
	return 75;
}

bool Flash_Cameo(StripClass & strip, int index, int frames)
{
	if (!Cameos_Unbounded()) {
		return false;
	}
	int const bound = Flash_Bound(strip);
	for (int i = 0; i < bound; ++i) {
		BuildType & cameo = Cameo(strip, i);
		if (cameo.ItemIndex == index) { // the kind is not compared, as gamemd's
			cameo.FlashEndFrame = Unsorted::CurrentFrame + frames;
			return true;
		}
	}
	return true;
}

void Clear_Extra_Cameos(StripClass const & strip)
{
	Extra_Of(strip).clear();
}

void Cameos_After_Load()
{
	for (std::deque<BuildType> & list : Extra) {
		list.clear();
	}
	if (!Cameos_Unbounded()) {
		return;
	}
	// A saved game holds a tab's first 75 cameos (gamemd's image of the
	// map object); the rest are listed again, without the speech: what
	// the player's factory buildings offer and the player's superweapons,
	// then the factories producing an item are shown on its cameo.
	bool cut = false;
	for (StripClass & strip : TabClass::Instance.Tabs) {
		if (strip.CameoCount > 75) {
			strip.CameoCount = 75;
			cut = true;
		}
	}
	HouseClass * const player = HouseClass::CurrentPlayer;
	if (!cut || player == nullptr) {
		return;
	}
	++Unsorted::ScenarioInit;
	for (int i = 0; i < BuildingClass::Array.Count; ++i) {
		BuildingClass * const building = BuildingClass::Array.Items[i];
		if (building != nullptr && building->Owner == player) {
			building->UpdateConstructionOptions();
		}
	}
	for (int i = 0; i < player->Supers.Count; ++i) {
		SuperClass const * const super = player->Supers.Items[i];
		if (super != nullptr && super->IsPresent) {
			TabClass::Instance.AddCameo(AbstractType::Special, i);
		}
	}
	--Unsorted::ScenarioInit;
	for (int i = 0; i < FactoryClass::Array.Count; ++i) {
		FactoryClass * const factory = FactoryClass::Array.Items[i];
		if (factory == nullptr || factory->Owner != player || factory->Object == nullptr) {
			continue;
		}
		TechnoTypeClass const * const type = factory->Object->GetTechnoType();
		if (type != nullptr) {
			TabClass::Instance.SetCameoFactory(factory, type->WhatAmI(), type->GetArrayIndex());
		}
	}
}

void Reset_Sidebar()
{
	for (std::deque<BuildType> & list : Extra) {
		list.clear();
	}
}

} // namespace Gamma3
} // namespace Library
