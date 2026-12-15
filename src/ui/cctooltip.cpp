#include "ui/cctooltip.h"

#include "bitfont/bitfont.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "library/delta1.h"
#include "library/delta3.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "map/mouseclass.h"
#include "sidebar/sidebarclass.h"
#include "ui/wwmouseclass.h"

ColorStruct CCToolTip::ToolTipTextColor = {}; // 0xB0FA1C
bool & CCToolTip::SidebarDirty = MouseClass::Instance.SidebarNeedsRedraw; // 0x884B8E, +0x53A6

// gamemd 0x7784A0 CCToolTip::~CCToolTip() (deleting)
CCToolTip::~CCToolTip() = default;

// gamemd 0x478BA0 CCToolTip::Update(ToolTipManagerData&)
bool CCToolTip::Update(ToolTipManagerData & from)
{
	if (WWMouseClass::Instance->GetRefCount() < 0) { // slot 10; 0x887640 unchecked
		return false;
	}
	BitFont * const font = BitFont::Instance; // 0x89C4D0, unchecked as in the executable
	RectangleStruct const * area;
	// SidebarMode is compared with 1: the sidebar on the right.
	if (GameOptionsClass::Instance.SidebarMode) { // 0xA8EB7C
		if (from.Dimension.X > DSurface::ViewBounds.X + DSurface::ViewBounds.Width) {
			area = &DSurface::SidebarBounds;
			SidebarDirty = true;
		} else {
			area = &DSurface::ViewBounds;
		}
	} else if (from.Dimension.X > DSurface::SidebarBounds.X + DSurface::SidebarBounds.Width) {
		area = &DSurface::ViewBounds;
	} else {
		area = &DSurface::SidebarBounds;
		SidebarDirty = true;
	}
	// (The executable tests the area pointer for null; it never is.)
	// LIBRARY Delta1 [ToolTips] (Phobos 0.1): a sidebar tip may reach into
	// the view, the whole of a long text, MaxWidth=; here and below.
	if constexpr (Library::Points) {
		area = Library::Delta1::Tip_Area(area);
	}
	WideChar const * const helpText = Library::Points ? Library::Delta1::Tip_Text(from.HelpText) : from.HelpText;
	int width = 0;
	int height = 0;
	font->GetTextDimension(helpText, &width, &height, Library::Points ? Library::Delta1::Tip_Width(area->Width) : area->Width);
	width += 4;
	height += 3;
	if (width > from.Dimension.Width) {
		from.Dimension.Width = width;
	}
	if (height > from.Dimension.Height) {
		from.Dimension.Height = height;
	}
	if (from.Dimension.Width >= area->Width) {
		font->GetTextDimension(helpText, &width, &height,
			Library::Points ? Library::Delta1::Tip_Width(area->Width - 4) : area->Width - 4);
		width += 4;
		height += 3;
		if (width > from.Dimension.Width) {
			from.Dimension.Width = width;
		}
		if (height > from.Dimension.Height) {
			from.Dimension.Height = height;
		}
	}

	ToolTip const * const tip = CurrentToolTip; // +0x04
	if (tip != nullptr && tip->Unknown_18) {
		// Beside the gadget, on the side towards the area's middle (the
		// last measured size).
		RectangleStruct const & gadget = tip->Bounds;
		if (gadget.X < area->Width / 2 + area->X) {
			from.Dimension.X = gadget.Width - 5 + gadget.X;
		} else {
			from.Dimension.X = gadget.X - width + 5;
		}
		if (from.Dimension.X < area->X) {
			from.Dimension.X = area->X;
		}
		if (gadget.Y < area->Height / 2 + area->Y) {
			from.Dimension.Y = gadget.Height - 5 + gadget.Y;
		} else {
			from.Dimension.Y = gadget.Y - height + 5;
		}
		if (from.Dimension.Y < area->Y) {
			from.Dimension.Y = area->Y;
		}
		// LIBRARY Delta4 AnchoredToolTips= (Phobos 0.4); below too.
		return Library::Points ? Library::Delta1::Anchor_Tip(from, area) : true;
	}
	int const pastRight = from.Dimension.X - area->X - area->Width + from.Dimension.Width;
	if (pastRight > 0) {
		from.Dimension.X -= pastRight;
	}
	from.Dimension.Y += 16;
	int const pastBottom = from.Dimension.Y - area->Height - area->Y + from.Dimension.Height;
	if (pastBottom > 0) {
		from.Dimension.Y = from.Dimension.Y - from.Dimension.Height - 16;
	}
	return Library::Points ? Library::Delta1::Anchor_Tip(from, area) : true;
}

// gamemd 0x478DB0 CCToolTip::MarkToRedraw(ToolTipManagerData&)
void CCToolTip::MarkToRedraw(ToolTipManagerData & from)
{
	bool overSidebar;
	if (GameOptionsClass::Instance.SidebarMode) {
		overSidebar = !(from.Dimension.X < DSurface::ViewBounds.X + DSurface::ViewBounds.Width);
	} else {
		overSidebar = !(from.Dimension.X > DSurface::SidebarBounds.X + DSurface::SidebarBounds.Width);
	}
	if (overSidebar) {
		SidebarDirty = true;
		SidebarClass::CameosChanged = true; // 0x884B8F
	}
	MapClass::Instance.RedrawSidebar(0); // 0x87F7E8
	ToolTipManager::MarkToRedraw(from);
}

// gamemd 0x478E10 CCToolTip::Draw(bool)
void CCToolTip::Draw(bool onSidebar)
{
	FullRedraw = onSidebar;
	ToolTipManager::Draw(!onSidebar);
}

// gamemd 0x478E30 CCToolTip::DrawText(ToolTipManagerData&)
void CCToolTip::DrawText(ToolTipManagerData & from)
{
	if constexpr (Library::Points) {
		// LIBRARY Delta1 (Phobos 0.1): a tip across the sidebar's edge.
		if (Library::Delta1::Draw_Straddling(from, FullRedraw)) {
			return;
		}
	}
	int x = from.Dimension.X;
	int const y = from.Dimension.Y;
	Surface * surface;
	if (GameOptionsClass::Instance.SidebarMode) {
		int const viewRight = DSurface::ViewBounds.X + DSurface::ViewBounds.Width;
		if (x + from.Dimension.Width <= viewRight) {
			surface = DSurface::Composite; // 0x88731C
		} else {
			if (!FullRedraw || x < viewRight) {
				return;
			}
			surface = DSurface::Sidebar; // 0x887300
			x -= viewRight;
			SidebarClass::ActiveStripChanged = true; // 0xB0B518
		}
	} else {
		int const sidebarRight = DSurface::SidebarBounds.X + DSurface::SidebarBounds.Width;
		if (x >= sidebarRight) {
			surface = DSurface::Composite;
			x -= sidebarRight;
		} else {
			if (!FullRedraw || x + from.Dimension.Width >= sidebarRight) {
				return;
			}
			surface = DSurface::Sidebar;
			SidebarClass::ActiveStripChanged = true;
		}
	}
	if (surface == nullptr) {
		return;
	}

	BitFont * const font = BitFont::Instance;
	WideChar const * const text = Library::Points ? Library::Delta1::Tip_Text(from.HelpText) : from.HelpText;
	int width = 0;
	int height = 0;
	font->GetTextDimension(text, &width, &height,
		Library::Points ? Library::Delta1::Tip_Width(surface->GetWidth()) : surface->GetWidth()); // slot 31
	int const boxWidth = width + 8;
	int const boxHeight = height + 4;
	if (x + boxWidth > surface->GetWidth()) {
		x = surface->GetWidth() - boxWidth;
	}
	int const right = x + boxWidth;
	int const bottom = y + boxHeight;

	// ToolTipTextColor packed with the Drawing shifts (0x8A0DD0 ..).
	unsigned const color = (static_cast<unsigned>(ToolTipTextColor.B) >> Drawing::BlueShiftRight << Drawing::BlueShiftLeft)
		| (static_cast<unsigned>(ToolTipTextColor.G) >> Drawing::GreenShiftRight << Drawing::GreenShiftLeft)
		| (static_cast<unsigned>(ToolTipTextColor.R) >> Drawing::RedShiftRight << Drawing::RedShiftLeft);

	RectangleStruct const box = {x, y, boxWidth, boxHeight};
	if constexpr (Library::Points) {
		// LIBRARY Delta3 ToolTip.Background.* (Phobos 0.3).
		Library::Delta3::Tip_Background(surface, box);
	} else {
		surface->FillRect(box, 0); // slot 5
	}
	surface->DrawRect(&box, color); // slot 22
	font->SetField41(true);
	LTRBStruct const bounds = {x, y, right, bottom};
	font->SetBounds(&bounds);
	font->SetColor(static_cast<unsigned short>(color));
	// LIBRARY Delta3 (Phobos 0.3): wrapped as measured (MaxWidth=).
	BitText::Instance.DrawText(font, surface, text, x + 4, y + 2,
		Library::Points ? Library::Delta3::Tip_Wrap(right - x) : right - x, bottom - y, 0, 0, 0); // 0x434CD0
}

// gamemd 0x479050 CCToolTip::GetToolTipText(unsigned int)
WideChar const * CCToolTip::GetToolTipText(unsigned id)
{
	if (WWMouseClass::Instance->GetRefCount() < 0) { // slot 10
		return nullptr;
	}
	return DisplayClass::Instance.GetToolTip(id); // 0x87F7E8; 0x6D1800
}
