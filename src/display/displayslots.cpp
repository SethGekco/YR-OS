// Four of DisplayClass's own slots (wave 17b, lower range): One_Time,
// Init_Clear, LeftMouseButtonDown and RightMouseButtonUp; and NextObject.
#include "display/displayclass.h"

#include "object/objectclass.h"

#include "graphics/surface.h"
#include "mix/mixfileclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "tactical/tacticalclass.h"

void * DisplayClass::PlaceShape = nullptr;  // 0x8A03FC
void * DisplayClass::ShadowShape = nullptr; // 0x8A072C

// gamemd 0x4A8850 DisplayClass::One_Time()
void DisplayClass::One_Time()
{
	MapClass::One_Time(); // 0x565800
	PlaceShape = MixFileClass::Retrieve("PLACE.SHP", false);   // 0x5B40B0; 0x820080
	ShadowShape = MixFileClass::Retrieve("SHADOW.SHP", false); // 0x820074
	RectangleStruct bounds;
	RectangleStruct view = *TacticalClass::ViewBounds(&bounds); // 0x72AD20, copied
	Set_View_Dimensions(&view); // slot 42
}

// gamemd 0x4A88C0 DisplayClass::Init_Clear()
void DisplayClass::Init_Clear()
{
	MapClass::Init_Clear(); // 0x5659F0
	CurrentBuilding = nullptr;           // +0x11A4
	CurrentBuildingType = nullptr;       // +0x11A8
	CurrentBuildingOwnerArrayIndex = -1; // +0x11AC
	CurrentFoundation_Data = nullptr;    // +0x117C
	CurrentSWTypeIndex = -1;             // +0x11B8
	RepairMode = false;                  // +0x11B0
	DraggingRectangle = false;           // +0x11CF
	unknown_bool_11D0 = false;           // +0x11D0
	SellMode = false;                    // +0x11B1
	PowerToggleMode = false;             // +0x11B2
	for (LayerClass & layer : LayerArray) { // 0x8A0360, five of 0x18 bytes
		layer.Clear(); // slot 3
	}
}

// gamemd 0x4AC380 DisplayClass::LeftMouseButtonDown(Point2D const &)
void DisplayClass::LeftMouseButtonDown(Point2D const & point)
{
	if (DraggingRectangle && !PlanningMode && !PlaceBeaconMode) { // +0x11CF, +0x11B3, +0x11B4
		RectangleStruct const & view = DSurface::ViewBounds; // 0x886FA0
		int x = point.X;
		int y = point.Y;
		if (x < 0) {
			x = 0;
		}
		if (x >= view.Width) {
			x = view.Width - 1;
		}
		if (y < 0) {
			y = 0;
		}
		if (y >= view.Height) {
			y = view.Height - 1;
		}
		if (x != unknown_11DC.X || y != unknown_11DC.Y) { // +0x11DC, +0x11E0
			Point2D const end{x, y};
			TacticalClass::Instance->Redrawing = true; // 0x887324; +0xD7D
			TacticalClass::Instance->SetBandEnd(&end); // 0x6D9FC0
		}
		return;
	}
	if (!unknown_bool_11D0) { // +0x11D0
		return;
	}
	// fild, fmul, faddp in the x87's registers, stored as a double: the
	// squares of screen distances are exact.
	double const dx = static_cast<double>(point.X - unknown_11D4.X); // +0x11D4
	double const dy = static_cast<double>(point.Y - unknown_11D4.Y);
	if (FPU::Ftol(Math::sqrt(dx * dx + dy * dy)) <= 4) { // 0x4CAC40; 0x7C5F00
		return;
	}
	DraggingRectangle = true;
	unknown_bool_11D0 = false;
	if (PlanningMode || PlaceBeaconMode) {
		return;
	}
	TacticalClass::Instance->Redrawing = true;
	TacticalClass::Instance->SetBandStart(&unknown_11D4); // 0x6D9F80
	DisplayClass::Instance.UpdateCursor(0, false); // 0x87F7E8; 0x5BDC80
}

// gamemd 0x4AAD30 DisplayClass::RightMouseButtonUp(DWORD)
void DisplayClass::RightMouseButtonUp(unsigned unused)
{
	(void)unused;
	// Each branch ends in the cursor call; its second argument is the byte
	// at 0x884D44, which nothing in the executable writes (0, false).
	if (CurrentBuilding != nullptr
		&& (CurrentBuilding->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) { // +0x11A4; +0x14
		CurrentBuilding = nullptr;
		CurrentBuildingType = nullptr;         // +0x11A8
		CurrentBuildingOwnerArrayIndex = -1;   // +0x11AC
		SetActiveFoundation(nullptr);          // 0x4A8BF0
	} else if (RepairMode) {                   // +0x11B0
		SetRepairMode(0);                      // 0x4AC8C0
	} else if (SellMode) {                     // +0x11B1
		SetSellMode(0);                        // 0x4AC660
	} else if (PowerToggleMode) {              // +0x11B2
		SetTogglePowerMode(0);                 // 0x4AC820
	} else if (CurrentSWTypeIndex != -1) {     // +0x11B8
		CurrentSWTypeIndex = -1;
	} else if (PlanningMode) {                 // +0x11B3
		SetWaypointMode(0, false);             // 0x4AC700
	} else if (PlaceBeaconMode) {              // +0x11B4
		SetPlaceBeaconMode(0);                 // 0x4AC960
	} else {
		MapClass::UnselectAll();               // 0x48DC90
	}
	SetCursor(0, false); // slot 18
}

// gamemd 0x4AA380 DisplayClass::NextObject(ObjectClass *) const (?)
ObjectClass * DisplayClass::NextObject(ObjectClass * object) const
{
	static int const order[3] = {4, 3, 2}; // 0x82003C: Top, Air, Ground
	ObjectClass * first = nullptr;
	bool found = object == nullptr;
	for (int const layer : order) {
		LayerClass const & objects = LayerArray[layer]; // 0x8A0360
		// The count is read once per layer, the list each step.
		for (int i = objects.Count - 1; i >= 0; --i) { // +0x10
			ObjectClass * const candidate = objects.Items[i]; // +0x04
			if (candidate == nullptr) {
				continue;
			}
			bool const techno = (candidate->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0; // +0x14
			if (!candidate->IsSelectable() || !techno || !candidate->CanBeSelectedNow()) { // slots 25 and 79
				continue;
			}
			if (first == nullptr) {
				first = candidate;
			}
			if (found) {
				return candidate;
			}
			if (candidate == object) {
				found = true;
			}
		}
	}
	return first;
}
