// The tab layer's slots of the map object (wave 18g): One_Time, the art
// (slots 50 and 53), the command bar's slot count and the Tab key's
// dialog. The older TabClass members are in sidebarclass.cpp.
#include "sidebar/sidebarclass.h"
#include "sidebar/commandbuttonshape.h"

#include "audio/vocclass.h"
#include "display/displayclass.h"
#include "file/filesystem.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "game/mainloop.h"
#include "game/typeselecting.h"
#include "game/uicommands.h"
#include "graphics/shpstruct.h"
#include "graphics/sidebarpalette.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "planning/planningtokenclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "ui/tooltipmanager.h"

#include <cstdio>
#include <new>

// gamemd 0x6CFE20 TabClass::TabClass()
TabClass::TabClass()
	: SidebarClass() // 0x6A4E60
{
	// INoticeSink's vtable (0x7E1FBC) at +0x5518 first: the base part
	// built in line (it has no fields).
	TabData.Clear();                                                   // +0x551C; 0x4A2350
	unknown_timer_552C.StartTime = Unsorted::CurrentFrame;              // +0x552C; 0xA8ED84
	unknown_timer_552C.TimeLeft = 0;                                    // +0x5534
	InsufficientFundsBlinkTimer.TimeLeft = 0;                           // +0x5540
	InsufficientFundsBlinkTimer.StartTime = Unsorted::CurrentFrame;     // +0x5538
	// TabClass's notice vtable (0x7EDFAC) at +0x5518.
	ThumbActive = true;        // +0x5544
	MissionTimerPinged = true; // +0x5545
	unknown_byte_5546 = true;  // +0x5546
	// The map's vtable (0x7EDFB4). Then each index is ShapeButtonClass::
	// FindIndex of its name in line (a byte compare against each of the
	// table's eleven names, 0x8427D0 .. 0x8427FC; the global holds the
	// running index and ends as the index found or -1, the word at
	// 0x8427CC).
	AttackMoveIndex = ShapeButtonClass::FindIndex("AttackMove");     // 0xB0CD24; 0x842804
	BeaconIndex = ShapeButtonClass::FindIndex("Beacon");             // 0xB0CB3C; 0x8427FC
	CheerIndex = ShapeButtonClass::FindIndex("Cheer");               // 0xB0C1B8; 0x8256E4
	DeployIndex = ShapeButtonClass::FindIndex("Deploy");             // 0xB0CB20; 0x825724
	GuardIndex = ShapeButtonClass::FindIndex("Guard");               // 0xB0CB68; 0x816E44
	PlanningModeIndex = ShapeButtonClass::FindIndex("PlanningMode"); // 0xB0CC1C; 0x827278
	StopIndex = ShapeButtonClass::FindIndex("Stop");                 // 0xB0CB6C; 0x816E00
	Team01Index = ShapeButtonClass::FindIndex("Team01");             // 0xB0CC20; 0x842820
	Team02Index = ShapeButtonClass::FindIndex("Team02");             // 0xB0CC28; 0x842818
	Team03Index = ShapeButtonClass::FindIndex("Team03");             // 0xB0CD28; 0x842810
	TypeSelectIndex = ShapeButtonClass::FindIndex("TypeSelect");     // 0xB0CB38; 0x827304
	Planning::SetUnknown_AC4B80(this); // 0x637060, the notice part (+0x5518)
}

// gamemd 0x5BE9E0 TabClass::~TabClass() (deleting)
TabClass::~TabClass()
{
	// The deleting form destroys each strip's cameos, the last strip
	// first (Runtime::DestroyArray 0x40AFD0 with BuildType's destructor
	// 0x40D260, a bare `ret`), runs the radar layer's destructor
	// (0x652C00; the sidebar and power layers have no body) and frees the
	// object (0x7C8B3D) for bit 0 of its flag: `delete` of a TabClass
	// here. Neither vtable is stored again, and the planning mode keeps
	// the notice part (Planning::unknown_AC4B80 is not cleared). The
	// members' and bases' own (empty) destructors run after this body.
}

// gamemd 0x6D1770 TabClass::INoticeSink_Unknown(int, int)
// INoticeSink slot 0 of the map object (the vtables 0x7EDFAC, 0x7E195C and
// 0x7F108C name it).
bool TabClass::INoticeSink_Unknown(int notice, int param)
{
	(void)param; // the second word, not read
	if (notice == PlanningModeStarted) {
		// GetButton in line: ButtonSlots[PlanningModeIndex] read unchecked,
		// the button for a slot in 0..24; the address is tested for null
		// too (never null).
		ShapeButtonClass * const button = ShapeButtonClass::GetButton(PlanningModeIndex); // 0xB0CC1C, 0xB0CB78
		if (button != nullptr && !button->IsOn) { // +0x2D
			button->TurnOn(); // 0x723EA0
		}
		return true;
	}
	if (notice == PlanningModeEnded) {
		ShapeButtonClass * const button = ShapeButtonClass::GetButton(PlanningModeIndex);
		if (button != nullptr && button->IsOn) {
			button->TurnOff(); // 0x723EB0
		}
		return true;
	}
	return false;
}

bool TabClass::CommandButtonShapeOwned[25] = {}; // 0xB0CBDC
int TabClass::CommandButtonWidth = 0;            // 0xB0CD38
int TabClass::CommandButtonHeight = 0;           // 0xB0CB50
int TabClass::CommandBarSlotCount = 0;           // 0xB0CB54
int TabClass::CommandBarStartX = 0;              // 0xB0CC2C
int TabClass::unknown_B0CD10 = 0;                // 0xB0CD10
void * TabClass::unknown_B0FA68 = nullptr;       // 0xB0FA68

// gamemd 0x6D0260 TabClass::One_Time()
void TabClass::One_Time()
{
	SidebarClass::One_Time(); // a jump to 0x6A5000
}

// gamemd 0x6D0270 TabClass::DisposeOfArt()
void TabClass::DisposeOfArt()
{
	SidebarClass::DisposeOfArt(); // 0x6A5BF0
	for (int i = 0; i < 25; ++i) {
		if (CommandButtonShapeOwned[i]) { // 0xB0CBDC + i
			::operator delete(CommandButtonShapes[i]); // 0xB0C148 + 4 i; 0x7C8B3D
			CommandButtonShapeOwned[i] = false;
		}
		CommandButtonShapes[i] = nullptr;
	}
}

// gamemd 0x6CFC80 Free_Command_Button_Shape(int) (?)
void Free_Command_Button_Shape(int index)
{
	if (TabClass::CommandButtonShapeOwned[index]) { // 0xB0CBDC + index
		::operator delete(TabClass::CommandButtonShapes[index]); // 0xB0C148 + 4 index; 0x7C8B3D
		TabClass::CommandButtonShapeOwned[index] = false;
	}
	TabClass::CommandButtonShapes[index] = nullptr;
}

// gamemd 0x6D02B0 TabClass::Load_Command_Bar()
void TabClass::Load_Command_Bar()
{
	SidebarClass::Init_For_House(); // 0x6A5840
	bool owned = false; // a stack byte, cleared once; each read sets it
	for (int i = 0; i < 25; ++i) {
		char name[0x100];
		std::snprintf(name, sizeof(name), "Button%02d.SHP", i); // 0x842828; 0x7C8EF4
		CommandButtonShapes[i] = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(name, owned)); // 0x4A38D0
		CommandButtonShapeOwned[i] = owned;
	}
	SHPStruct const * const first = CommandButtonShapes[0];
	if constexpr (Fixes::Enabled) {
		// FIX TabButtonShapeMissing: the executable reads the size of
		// Button00.SHP through null when the file is missing (a fault);
		// this takes 0 for both.
		CommandButtonWidth = first != nullptr ? first->Width : 0;
		CommandButtonHeight = first != nullptr ? first->Height : 0;
	} else {
		CommandButtonWidth = first->Width;   // 0xB0CD38; +0x02
		CommandButtonHeight = first->Height; // 0xB0CB50; +0x04
	}
	RectangleStruct const piece = *unknown_B0FC68; // a copy (0xB0FC68)
	CommandBarStartX = unknown_B0FC6C->X - CommandBarSlotCount * piece.Width; // 0xB0CC2C; 0xB0FC6C, 0xB0CB54
	// Quirk kept: the player's side is read (ScenarioClass +0x34B8) into
	// a local nothing uses.
	[[maybe_unused]] int const side = ScenarioClass::Instance->PlayerSideIndex; // 0xA8B230
	unknown_B0CD10 = piece.Width - CommandButtonWidth;        // 0xB0CD10
	CommandButtonY = DisplayClass::BottomStripRect->Y;        // 0xB0CC24; 0xB0FC58
	CommandButtonStep = unknown_B0CD10 + CommandButtonWidth;  // 0xB0CC38
	TabData.LastValue = 0; // +0x5520
}

// gamemd 0x6ABC40 TabClass::Special_Dialog() (?)
void TabClass::Special_Dialog()
{
	if (SessionClass::Instance.GameMode != 0) { // 0xA8B238
		Game::SpecialDialog = 8; // 0xA8EDA0
	}
}

// gamemd 0x6CFDB0 TabClass::SetCommandBarSlotCount(int) (?)
void TabClass::SetCommandBarSlotCount(int count)
{
	CommandBarSlotCount = count; // 0xB0CB54
	CommandBarStartX = unknown_B0FC6C->X - unknown_B0FC68->Width * count; // 0xB0CC2C; 0xB0FC6C, 0xB0FC68
	int const limit = unknown_B0FC60->Width + unknown_B0FC60->X; // 0xB0FC60
	if (CommandBarStartX <= limit) {
		CommandBarStartX = limit;
	}
}

// gamemd 0x6D0680 TabClass::Update(int const &, Point2D const &)
void TabClass::Update(int const & key, Point2D const & mouse)
{
	// The blink's time left on the frame clock (inlined).
	if (InsufficientFundsBlinkTimer.GetTimeLeft() == 1) { // +0x5538
		MissionTimerPinged = true;           // +0x5545
		MapClass::Instance.RedrawSidebar(0); // slot 14 (+0x38)
	}
	RectangleStruct const & strip = *DisplayClass::BottomStripRect; // 0xB0FC58
	if (mouse.X >= strip.X && mouse.X < strip.X + DSurface::ViewBounds.Width // 0x886FA8
		&& mouse.Y >= strip.Y && mouse.Y < strip.Y + 0x20 - 2) { // 0x7F5BFC: 32
		DisplayClass::Instance.UpdateCursor(0, false); // 0x5BDC80 on 0x87F7E8, called directly
	}
	int const code = key;
	if (code >= 0x80D6 && code < 0x80EF) {
		// A command button released (the release bit 0x8000 taken off).
		int const index = (code & ~0x8000) - 0xD6;
		if (index == AttackMoveIndex) {        // 0xB0CD24
			Game::BeginAttackMove();           // 0x731AF0
		} else if (index == BeaconIndex) {     // 0xB0CB3C
			Game::CancelBeaconMode();          // 0x731A30
		} else if (index == CheerIndex) {      // 0xB0C1B8
			Game::Cheer();                     // 0x730F30
		} else if (index == DeployIndex) {     // 0xB0CB20
			Game::DeploySelected();            // 0x730AF0
		} else if (index == GuardIndex) {      // 0xB0CB68
			Game::GuardSelected();             // 0x730D60
		} else if (index == PlanningModeIndex) { // 0xB0CC1C
			int const slot = ShapeButtonClass::ButtonSlots[PlanningModeIndex]; // 0xB0CB78
			ShapeButtonClass const * const button
				= slot >= 0 && slot < 25 ? &ShapeButtonClass::Buttons[slot] : nullptr; // 0xB0C1C0, 0x60 each
			// The original reads IsOn (+0x2D) of a null button (an access
			// violation); without a button the toggle counts as off here.
			if (button != nullptr && button->IsOn) {
				Game::EnterPlanningMode(true);  // 0x731A50
			} else {
				Game::LeavePlanningMode(true);  // 0x731A70
			}
		} else if (index == StopIndex) {       // 0xB0CB6C
			Game::StopSelected();              // 0x730EA0
		} else if (index >= Team01Index && index <= Team03Index) { // 0xB0CC20, 0xB0CD28
			int const team = index - Team01Index + 1;
			if (Game::TeamSize(team) == 0) {          // 0x730A10
				Game::CreateTeam(team);                // 0x731060
			} else if (Game::IsTeamSelected(team)) {  // 0x730990
				Game::CenterOnTeam(team);              // 0x7313A0
			} else {
				Game::SelectTeam(team);                // 0x7311C0
			}
		} else if (index == TypeSelectIndex) { // 0xB0CB38
			Game::TypeSelect();                // 0x732950
		}
	} else if (code == 0x80F0) {
		// The open thumb released: the command bar closes.
		VocClass::PlayGlobal(RulesClass::Instance->GUICloseSound, 0x2000, 1.0f, nullptr); // +0x198; 0x750920
		if (ThumbActive) { // +0x5544
			RemoveCommandButtons(); // 0x6D04D0
			RemoveButton(&InitialValues::g_b0ccb0); // slot 13 (+0x34) of `this`
			for (int i = 0; i < 25; ++i) {
				if (ShapeButtonClass * const button = ShapeButtonClass::GetButton(i)) { // 0x6CFD40
					ToolTipManager::GameInstance->Remove(button->ID); // 0x887368; 0x724730; +0x24
				}
			}
			ToolTipManager::GameInstance->Remove(0xF0);
			ThumbActive = false;
			AddButton(&InitialValues::g_b0cc40); // slot 12 (+0x30) of `this`
			ShapeButtonClass::SetToolTip(&InitialValues::g_b0cc40, "Tip:ThumbClosed"); // 0x6D09C0; 0x842838
			MissionTimerPinged = true;
			MapClass::Instance.RedrawSidebar(0);
		}
	} else if (code == 0x80F1) {
		// The closed thumb released: the command bar opens (not for an
		// observer).
		if (SessionClass::Instance.MultiplayerObserver == 0) { // 0xA8B538
			VocClass::PlayGlobal(RulesClass::Instance->GUIOpenSound, 0x2000, 1.0f, nullptr); // +0x194
			if (!ThumbActive) {
				RemoveButton(&InitialValues::g_b0cc40); // slot 13 of `this`
				ToolTipManager::GameInstance->Remove(0xF1);
				ThumbActive = true;
				AddCommandButtons(); // 0x6D1200
				MissionTimerPinged = true;
				MapClass::Instance.RedrawSidebar(0);
			}
		}
	} else if (code >= 0xC0D6 && code < 0xC0EF) {
		// A team button released with Ctrl (bits 0x4000 and 0x8000 taken
		// off): the team is cleared.
		int const index = (code & ~0xC000) - 0xD6;
		if (index >= Team01Index && index <= Team03Index) {
			Game::ClearTeam(index - Team01Index + 1); // 0x7310D0
		}
	}
	TabData.Update(false); // 0x4A2600 on +0x551C
	SidebarClass::Update(key, mouse); // 0x6A7780
}

// gamemd 0x6CFDF0 TabClass::Is_Team_Button(int) (?)
// (?) no caller in the executable.
bool TabClass::Is_Team_Button(int index)
{
	return Team01Index <= index && index <= Team03Index; // 0xB0CC20, 0xB0CD28
}

// gamemd 0x6CFE10 TabClass::Team_Number(int) (?)
// (?) no caller in the executable.
int TabClass::Team_Number(int index)
{
	return index - Team01Index + 1; // 0xB0CC20
}

// gamemd 0x6D0F10 TabClass::Load_Command_Button_Shapes() (?)
// (?) no caller in the executable: Load_Command_Bar holds the same loop in
// line.
void TabClass::Load_Command_Button_Shapes()
{
	bool owned = false; // a stack byte, cleared once; each read sets it
	for (int i = 0; i < 25; ++i) { // 0xB0C148 .. 0xB0C1AC
		char name[0x100];
		std::snprintf(name, sizeof(name), "Button%02d.SHP", i); // 0x842828; 0x7C8EF4
		CommandButtonShapes[i] = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(name, owned)); // 0x4A38D0
		CommandButtonShapeOwned[i] = owned; // 0xB0CBDC + i
	}
}

// gamemd 0x6D0F70 TabClass::Free_Command_Button_Shapes() (?)
// (?) no caller in the executable: DisposeOfArt holds the same loop in
// line.
void TabClass::Free_Command_Button_Shapes()
{
	for (int i = 0; i < 25; ++i) {
		if (CommandButtonShapeOwned[i]) { // 0xB0CBDC + i
			::operator delete(CommandButtonShapes[i]); // 0xB0C148 + 4 i; 0x7C8B3D
			CommandButtonShapeOwned[i] = false;
		}
		CommandButtonShapes[i] = nullptr;
	}
}

// gamemd 0x6D0FB0 TabClass::Set_Command_Button(ShapeButtonClass *, int, int) (?)
// (?) no caller in the executable: LayoutCommandButtons and Init_IO hold
// the same stores in line.
void TabClass::Set_Command_Button(ShapeButtonClass * button, int id, int flags)
{
	button->ID = id;                          // +0x24
	button->Drawer = FileSystem::SIDEBAR_PAL; // +0x50; 0x87F6CC
	button->Flags = flags;                    // +0x20
	button->IsOn = false;                     // +0x2D
	button->ToggleType = 0;                   // +0x30
}

// gamemd 0x6D1130 TabClass::Setup_Thumbs() (?)
// (?) no caller in the executable: Init_IO holds the same code in line.
void TabClass::Setup_Thumbs()
{
	SHPStruct * const shape = static_cast<SHPStruct *>(unknown_B0FA90); // 0xB0FA90, read once for both
	ShapeButtonClass & open = InitialValues::g_b0ccb0; // 0xB0CCB0
	open.ID = 0xF0;                           // +0x24
	open.Drawer = FileSystem::SIDEBAR_PAL;    // +0x50; 0x87F6CC
	open.IsOn = false;                        // +0x2D
	open.ToggleType = 0;                      // +0x30
	open.Flags = 5;                           // +0x20
	open.GadgetClass::SetPosition(unknown_B0FC60->X, unknown_B0FC60->Y); // 0x4E1A20, called directly; 0xB0FC60
	open.ShapeButtonClass::SetShape(shape, 0, 0);                        // 0x69DE00, called directly
	ShapeButtonClass & closed = InitialValues::g_b0cc40; // 0xB0CC40
	closed.ID = 0xF1;
	closed.Drawer = FileSystem::SIDEBAR_PAL;
	closed.IsOn = false;
	closed.ToggleType = 0;
	closed.Flags = 5;
	closed.GadgetClass::SetPosition(unknown_B0FC64->X, unknown_B0FC64->Y); // 0xB0FC64
	closed.ShapeButtonClass::SetShape(shape, 0, 0);
}

// gamemd 0x6D1570 TabClass::Add_Closed_Thumb() (?)
// (?) no caller in the executable: CloseThumb and Activate hold the same
// code in line.
void TabClass::Add_Closed_Thumb()
{
	AddButton(&InitialValues::g_b0cc40); // slot 12 (+0x30); 0xB0CC40
	// The tip by hand (the button's address tested for null first, never
	// null); its last byte cleared.
	ToolTip tip;
	tip.GadgetID = InitialValues::g_b0cc40.ID; // 0xB0CC64
	tip.Bounds = RectangleStruct{InitialValues::g_b0cc40.X, InitialValues::g_b0cc40.Y, InitialValues::g_b0cc40.Width,
		InitialValues::g_b0cc40.Height}; // 0xB0CC4C..0xB0CC58
	tip.Text = "Tip:ThumbClosed"; // 0x842838
	tip.Unknown_18 = false;
	ToolTipManager::GameInstance->Remove(tip.GadgetID); // 0x887368; 0x724730
	ToolTipManager::GameInstance->Add(tip);             // 0x724580
}

// gamemd 0x6D15F0 TabClass::Remove_Closed_Thumb() (?)
// (?) no caller in the executable: OpenThumb and Activate hold the same
// code in line.
void TabClass::Remove_Closed_Thumb()
{
	RemoveButton(&InitialValues::g_b0cc40); // slot 13 (+0x34); 0xB0CC40
	ToolTipManager::GameInstance->Remove(0xF1); // 0x887368; 0x724730
}
