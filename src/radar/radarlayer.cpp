// The radar layer's slots of the map object (wave 18g): One_Time,
// Init_Clear, the art (slots 50 and 53) and the view's centring slot.
#include "radar/radarclass.h"

#include "audio/voxclass.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "file/filesystem.h"
#include "graphics/shpstruct.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "sidebar/sidebarclass.h"
#include "tactical/tacticalclass.h"

#include <new>

bool RadarClass::DiplomacyButtonShapeOwned = false; // 0xB048F9
bool RadarClass::OptionsButtonShapeOwned = false;   // 0xB048F8
Point2D RadarClass::DiplomacyButtonSize{};          // 0xB04A08
Point2D RadarClass::OptionsButtonSize{};            // 0xB048D0
void * RadarClass::AnimationShape = nullptr;        // 0xB04A38

namespace {

// The sidebar's width: read-only data at 0x7F5BF8.
constexpr int SidebarWidth = 0xA8;

// A shape's size, read unchecked as in the original (a fault without a
// shape).
Point2D ShapeSize(SHPStruct const * shape)
{
	if constexpr (Fixes::Enabled) {
		// FIX RadarButtonNoShape: the executable reads the size of a
		// button shape whose file is missing (null): a fault; this gives
		// 0 x 0.
		if (shape == nullptr) {
			return Point2D{0, 0};
		}
	}
	return Point2D{shape->Width, shape->Height}; // +0x02, +0x04
}

// Frees `shape` when it is a block of its own (the flag then cleared);
// the pointer is forgotten either way.
void FreeOwned(SHPStruct *& shape, bool & owned)
{
	if (owned) {
		::operator delete(shape); // 0x7C8B3D
		owned = false;
	}
	shape = nullptr;
}

} // namespace

// gamemd 0x652CF0 RadarClass::One_Time()
void RadarClass::One_Time()
{
	// The debug-log line (0x4068E0) is not kept.
	unknown_1200 = 0x8C; // +0x1200
	unknown_11F8 = 0x8C; // +0x11F8
	unknown_11E4 = 0;    // +0x11E4
	unknown_11E8 = 0x10; // +0x11E8
	unknown_11EC = 0x30; // +0x11EC
	unknown_1204 = 0x6C; // +0x1204
	unknown_11FC = 0x6C; // +0x11FC
	unknown_11F4 = 0x31; // +0x11F4
	DisplayClass::One_Time(); // 0x4A8850 on `this`
	RTacticalClass::Instance.Y = unknown_11F4;      // 0xB04A20
	RTacticalClass::Instance.Width = unknown_1200;  // 0xB04A24
	RTacticalClass::Instance.Height = unknown_1204; // 0xB04A28
	RTacticalClass::Instance.Flags = 0xDF;          // 0xB04A30
	unknown_int_14D4 = VoxClass::FindIndex("EVA_IncomingTransmission"); // 0x8392C0; 0x753250
}

// gamemd 0x652DE0 RadarClass::Init_Clear()
void RadarClass::Init_Clear()
{
	DisplayClass::Init_Clear(); // 0x4A88C0 on `this`
	// The two debug-log lines (0x4068E0) are not kept.
	unknown_14AC = 0;            // +0x14AC
	unknown_14B0 = 0;            // +0x14B0
	unknown_bool_14BD = false;   // +0x14BD
	unknown_bool_14BC = false;   // +0x14BC
	unknown_14FC = 0;            // +0x14FC
	IsAvailableNow = false;      // +0x14D8
	unknown_bool_14D9 = true;    // +0x14D9
	unknown_cells_1224.Clear();  // slot 3 (+0x0C)
	unknown_points_125C.Clear(); // slot 3
}

// gamemd 0x652D90 RadarClass::DisposeOfArt()
void RadarClass::DisposeOfArt()
{
	FreeOwned(DiplomacyButtonShape, DiplomacyButtonShapeOwned); // 0xB048E0, 0xB048F9
	FreeOwned(OptionsButtonShape, OptionsButtonShapeOwned);     // 0xB048AC, 0xB048F8
}

// gamemd 0x652E90 RadarClass::Init_For_House()
void RadarClass::Init_For_House()
{
	// The debug-log line (0x4068E0) is not kept.
	// Slot 50 (+0xC8) of `this`: TabClass's entry (0x6D0270), reached
	// through the tab layer's Instance, the one map object (no virtuals in
	// this tree; map/mouseclass.h).
	TabClass::Instance.DisposeOfArt();
	// Quirk kept: the side is compared with 1 as well, and the answer is
	// not used: every side but 0 takes the second layout.
	if (ScenarioClass::Instance->PlayerSideIndex == 0) { // 0xA8B230; +0x34B8
		unknown_11F0 = (SidebarWidth - 0x90) / 2 + 4; // the division toward zero (cdq, sar)
		DiplomacyButtonPlace.X = unknown_11E4 + 0xB;  // 0xB04A00
		DiplomacyButtonPlace.Y = unknown_11E8 + 4;    // 0xB04A04
		OptionsButtonPlace.X = unknown_11E4 + 0x53;   // 0xB048C8
	} else {
		unknown_11F0 = (SidebarWidth - 0x91) / 2 + 5;
		DiplomacyButtonPlace.X = unknown_11E4 + 0xE;
		DiplomacyButtonPlace.Y = unknown_11E8 + 5;
		OptionsButtonPlace.X = unknown_11E4 + 0x56;
	}
	OptionsButtonPlace.Y = DiplomacyButtonPlace.Y; // 0xB048CC
	RTacticalClass::Instance.X = unknown_11F0;     // 0xB04A1C
	DiplomacyButtonShape = static_cast<SHPStruct *>(
		FileSystem::LoadWholeFileEx("DIPLOBTN.SHP", DiplomacyButtonShapeOwned)); // 0x8391F4; 0x4A38D0
	OptionsButtonShape = static_cast<SHPStruct *>(
		FileSystem::LoadWholeFileEx("OPTBTN.SHP", OptionsButtonShapeOwned)); // 0x8391F8
	DiplomacyButtonSize = ShapeSize(DiplomacyButtonShape); // 0xB04A08, 0xB04A0C
	OptionsButtonSize = ShapeSize(OptionsButtonShape);     // 0xB048D0, 0xB048D4
	AnimationShape = TabClass::unknown_B0FA68;             // 0xB0FA68
	ColorStruct const color = TabClass::unknown_B0FA1C;    // 0xB0FA1C
	unknown_1208 = Drawing::RGB_To_Int(color.R, color.G, color.B); // +0x1208; the shifts inlined
}

// gamemd 0x653F70 RadarClass::CenterView(CoordStruct const *) (?)
void RadarClass::CenterView(CoordStruct const * coords)
{
	// The tactical view is not checked for null in the original.
	TacticalClass::Instance->SetTacticalPosition(coords); // 0x887324; 0x6D6070
}
