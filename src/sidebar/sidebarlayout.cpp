// The sidebar's layout (wave 14b): where the sidebar, its buttons and its
// cameo buttons go, and their tips.
#include "sidebar/sidebarclass.h"

#include "display/displayclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "library/delta1.h"
#include "library/library.h"
#include "mix/mixfileclass.h"
#include "power/powerclass.h"
#include "radar/radarclass.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "ui/tooltipmanager.h"

int SidebarClass::RepairButtonX = 0;       // 0xB0B4DC
int SidebarClass::RepairButtonY = 0;       // 0xB0B4E0
int SidebarClass::SellButtonOffset = 0;    // 0xB0B4E4
int SidebarClass::TabButtonX = 0;          // 0xB0B4E8
int SidebarClass::TabButtonY = 0;          // 0xB0B4EC
int SidebarClass::TabButtonSpacing = 0;    // 0xB0B4F0
int SidebarClass::CameoX = 0;              // 0xB0B4F4
int SidebarClass::CameoColumnSpacing = 0;  // 0xB0B4FC
int SidebarClass::CameoRowSpacing = 0;     // 0xB0B500
int SidebarClass::StripHeight = 0;         // 0xB0B504
int SidebarClass::ScrollButtonX = 0;       // 0xB0B508
int SidebarClass::ScrollButtonY = 0;       // 0xB0B50C
int SidebarClass::ScrollButtonSpacing = 0; // 0xB0B510
int SidebarClass::unknown_B0B514 = 0;      // 0xB0B514
void * SidebarClass::GDIShapes[3] = {};    // 0xB0B468

namespace {

// The sidebar's width and the bottom strip's height: constants of the
// read-only data at 0x7F5BF8 and 0x7F5BFC (168 and 32).
constexpr int SidebarWidth = 0xA8;
constexpr int BottomStripHeight = 0x20;

// The rows of cameos a strip shows: VisibleCameoSlots' count before it is
// doubled (the callers here have it inlined).
int VisibleRows()
{
	int const top = (Library::Points ? !Library::Delta1::GDI_Positions(ScenarioClass::Instance->PlayerSideIndex == 0) // LIBRARY Delta1 (Phobos 0.1)
										   : ScenarioClass::Instance->PlayerSideIndex != 0) ? 0x12 : 0x1A; // 0xA8B230; +0x34B8
	return (DSurface::SidebarBounds.Height - SidebarClass::StripTop - top - 7 + DSurface::SidebarBounds.Y) / 50;
}

// A tip over `gadget`'s rectangle, the id's old tip removed first.
void AddTip(unsigned id, GadgetClass const & gadget, char const * text, bool last)
{
	ToolTip tip;
	tip.GadgetID = id;
	tip.Bounds = RectangleStruct{gadget.X, gadget.Y, gadget.Width, gadget.Height}; // +0x0C..+0x18
	tip.Text = text;
	tip.Unknown_18 = last;
	ToolTipManager::GameInstance->Remove(id); // 0x887368; 0x724730
	ToolTipManager::GameInstance->Add(tip);   // 0x724580
}

} // namespace

// gamemd 0x6A5090 SidebarClass::SetSideLayout() (?)
void SidebarClass::SetSideLayout()
{
	// LIBRARY Delta1 Sidebar.GDIPositions= (Phobos 0.1): 0 for the GDI
	// positions.
	int const side = Library::Points ? (Library::Delta1::GDI_Positions(ScenarioClass::Instance->PlayerSideIndex == 0) ? 0 : 1)
									  : ScenarioClass::Instance->PlayerSideIndex; // 0xA8B230; +0x34B8
	if (side == 0) {
		SellButtonOffset = 0x40;
		TabButtonSpacing = 0x1D;
		CameoColumnSpacing = 0x3F;
		RepairButtonY = DSurface::SidebarBounds.Y + 8; // 0x886F94
		TabButtonY = RepairButtonY + 0x1F;
		StripTop = TabButtonY + 0x1E; // 0xB0B4F8
		return;
	}
	// Sides 1 and 2 (and any other) alike; the original has two copies.
	RepairButtonY = DSurface::SidebarBounds.Y + 7;
	TabButtonY = RepairButtonY + 0x20;
	SellButtonOffset = 0x34;
	TabButtonSpacing = 0x20;
	StripTop = TabButtonY + 0x1E;
	CameoColumnSpacing = 0x40;
}

// gamemd 0x6A5130 SidebarClass::PlaceSidebar(bool) (?)
void SidebarClass::PlaceSidebar(bool fromScreen)
{
	(void)this;
	RectangleStruct & bounds = DSurface::SidebarBounds; // 0x886F90
	if (fromScreen) {
		RectangleStruct view;
		TacticalClass::ScreenViewBounds(&view); // 0x72AD90
		bounds.Width = SidebarWidth; // 0x886F98
		bounds.X = view.Width + view.X;
		bounds.Y = 0x9E;
		bounds.Height = view.Height + BottomStripHeight + view.Y - 0x9E;
	} else if (GameOptionsClass::Instance.SidebarMode) { // 0xA8EB7C
		RectangleStruct const & view = DSurface::ViewBounds; // 0x886FA0
		bounds.Y = 0x9E;
		bounds.Width = SidebarWidth;
		bounds.X = view.Width + view.X;
		bounds.Height = view.Height + BottomStripHeight + view.Y - 0x9E;
	}
	// LIBRARY Delta1 Sidebar.GDIPositions= (Phobos 0.1): 0 for the GDI
	// positions.
	int const side = Library::Points ? (Library::Delta1::GDI_Positions(ScenarioClass::Instance->PlayerSideIndex == 0) ? 0 : 1)
									  : ScenarioClass::Instance->PlayerSideIndex; // 0xA8B230; +0x34B8
	CameoRowSpacing = 0x32;
	StripHeight = VisibleRows() * 50; // read anew: the side, StripTop, the bounds
	ScrollButtonY = StripTop + 7 + StripHeight;
	ScrollButtonSpacing = side == 0 ? 0x2E : 0x2D;
	unknown_B0B514 = 0x32;
	int const x = bounds.X;
	CameoX = x + 0x16;
	ScrollButtonX = x + 0x27;
	if (side == 0) {
		RepairButtonX = x + 0x14;
		TabButtonX = x + 0x1A;
		return;
	}
	// Sides 1 and 2 (and any other) alike; the original has two copies.
	RepairButtonX = x + 0x21;
	TabButtonX = x + 0x14;
}

// gamemd 0x6ABD30 SidebarClass::InitGUI()
void SidebarClass::InitGUI()
{
	PowerClass::Instance.InitGUI(); // 0x6403A0 on the map object
	PlaceSidebar(false); // 0x6A5130
	if (GDIShapes[0] == nullptr) { // 0xB0B468
		GDIShapes[0] = MixFileClass::Retrieve("SIDEGDI1.SHP", false); // 0x83FBBC; 0x5B40B0
		GDIShapes[1] = MixFileClass::Retrieve("SIDEGDI2.SHP", false); // 0x83FBAC
		GDIShapes[2] = MixFileClass::Retrieve("SIDEGDI3.SHP", false); // 0x83FB9C
	}
	// The background gadget: first 16 pixels into the sidebar on the
	// view's top, then below the radar gadget, sized to the sidebar
	// surface under it (GadgetClass's SetPosition, MarkRedraw and
	// SetDimension, called directly).
	SBGadgetClass & background = SBGadgetClass::Instance; // 0xB07E58
	background.GadgetClass::SetPosition(DSurface::SidebarBounds.X + 0x10, DSurface::ViewBounds.Y); // 0x886F90, 0x886FA4
	background.GadgetClass::MarkRedraw();
	int const radarBottom = RTacticalClass::Instance.Y + RTacticalClass::Instance.Height; // 0xB04A20, 0xB04A28
	int const left = GameOptionsClass::Instance.SidebarMode ? DSurface::ViewBounds.X + DSurface::ViewBounds.Width : 0;
	background.GadgetClass::SetPosition(left, radarBottom);
	int const height = DSurface::Sidebar->GetHeight() - radarBottom; // 0x887300; slot 32
	background.GadgetClass::SetDimension(DSurface::Sidebar->GetWidth(), height); // slot 31; 0x4E1A40

	// The buttons, drawn on the sidebar surface: their draw position's X
	// is the sidebar's X negated (read anew each time).
	ShapeButtonClass & repair = InitialValues::SidebarClass_ToggleRepairButton; // 0xB0B3A0
	repair.GadgetClass::SetPosition(RepairButtonX, RepairButtonY);
	repair.GadgetClass::MarkRedraw();
	repair.DrawPosition.X = -DSurface::SidebarBounds.X; // 0xB0B3E4
	ShapeButtonClass & sell = InitialValues::g_b07df8; // 0xB07DF8
	sell.GadgetClass::SetPosition(SellButtonOffset + repair.X, repair.Y);
	sell.GadgetClass::MarkRedraw();
	sell.DrawPosition.X = -DSurface::SidebarBounds.X; // 0xB07E3C
	for (int i = 0; i < 4; ++i) {
		ShapeButtonClass & tab = TabButtons[i]; // 0xB07C48
		tab.GadgetClass::SetPosition(TabButtonSpacing * i + TabButtonX, TabButtonY);
		tab.GadgetClass::MarkRedraw();
		tab.DrawPosition.X = -DSurface::SidebarBounds.X;
	}
	ShapeButtonClass & down = InitialValues::g_b0b328; // 0xB0B328
	down.GadgetClass::SetPosition(ScrollButtonX, ScrollButtonY);
	down.GadgetClass::MarkRedraw();
	down.DrawPosition.X = -DSurface::SidebarBounds.X; // 0xB0B36C
	ShapeButtonClass & up = InitialValues::g_b0b408; // 0xB0B408
	up.GadgetClass::SetPosition(ScrollButtonSpacing + ScrollButtonX, ScrollButtonY);
	up.GadgetClass::MarkRedraw();
	up.DrawPosition.X = -DSurface::SidebarBounds.X; // 0xB0B44C

	// The select buttons of each strip's visible rows, two a row (slots
	// 25 and 18 through the vtable).
	int const rows = VisibleRows();
	for (int strip = 0; strip < 4; ++strip) {
		SelectClass * button = &SelectClass::Buttons[strip * 60]; // 0xB07E80, 0xD20 bytes a strip
		for (int row = 0; row < rows; ++row) {
			for (int column = 0; column < 2; ++column, ++button) {
				button->SetPosition(CameoColumnSpacing * column + CameoX, CameoRowSpacing * row + 1 + StripTop);
				button->MarkRedraw();
			}
		}
	}

	if (ToolTipManager::GameInstance == nullptr) { // 0x887368
		return;
	}
	for (int i = 0; i < 4; ++i) {
		AddTip(0xCB + i, TabButtons[i], nullptr, false);
	}
	for (int i = 0; i < 60; ++i) {
		ToolTipManager::GameInstance->Remove(1000 + i);
	}
	// The first strip's buttons, whatever strip shows; added without a
	// removal (the loop above did it), their last byte set.
	for (int i = 0; i < rows * 2; ++i) {
		SelectClass const & button = SelectClass::Buttons[i];
		ToolTip tip;
		tip.GadgetID = 1000 + i;
		tip.Bounds = RectangleStruct{button.X, button.Y, button.Width, button.Height};
		tip.Text = nullptr;
		tip.Unknown_18 = true;
		ToolTipManager::GameInstance->Add(tip);
	}
	AddTip(0x66, sell, "TXT_SELL_MODE", false);     // 0x8275C0
	AddTip(0x65, repair, "TXT_REPAIR_MODE", false); // 0x82758C
	AddTip(0xC8, up, nullptr, false);
	AddTip(0xC9, down, nullptr, false);
}
