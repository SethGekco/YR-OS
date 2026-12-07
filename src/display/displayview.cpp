// The battlefield's rectangle on the screen (wave 15b, lower range):
// DisplayClass::Set_View_Dimensions.
#include "display/displayclass.h"

#include "display/displaytacticalclass.h"
#include "graphics/abuffer.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "messagelist/messagelistclass.h"
#include "runtime/fixes.h"
#include "sidebar/sidebarclass.h"
#include "tactical/tacticalclass.h"
#include "ui/tooltipmanager.h"
#include "ui/wwmouseclass.h"

#include <new>

// gamemd 0x4A8960 DisplayClass::Set_View_Dimensions(RectangleStruct *) (?)
void DisplayClass::Set_View_Dimensions(RectangleStruct * view)
{
	RectangleStruct & bounds = DSurface::ViewBounds; // 0x886FA0
	bounds = *view;
	if (TacticalClass::Instance != nullptr) { // 0x887324
		TacticalClass::Instance->SetViewBound(&bounds); // 0x6D5F60
		WWMouseClass::Instance->HideCursor(); // 0x887640, slot 3
		if (ZBuffer::Instance != nullptr) { // 0x887644
			ZBuffer * const old = ZBuffer::Instance;
			old->ReleaseSurface(); // 0x7BCAE0, then the free
			delete old;
			ZBuffer::Instance = nullptr;
		}
		// operator new(0x30) and the constructor (0x7BC970). A failed
		// allocation (null) is stored and written through below (a fault).
		ZBuffer::Instance = new (std::nothrow) ZBuffer(bounds);
		if constexpr (Fixes::Enabled) {
			// FIX ViewZBufferNoMemory: the executable stores the null
			// answer of a failed depth buffer allocation and writes
			// through it (a fault); this leaves the depth buffer unmade.
			if (ZBuffer::Instance != nullptr) {
				ZBuffer::Instance->Unknown24 = 0x8000; // +0x24
			}
		} else {
			ZBuffer::Instance->Unknown24 = 0x8000; // +0x24
		}
		if (ABuffer::Instance != nullptr) { // 0x87E8A4
			ABuffer * const old = ABuffer::Instance;
			old->ReleaseSurface(); // 0x410E50, then the free
			delete old;
			ABuffer::Instance = nullptr;
		}
		// A failed allocation is stored (null) as it is.
		ABuffer::Instance = new (std::nothrow) ABuffer(bounds); // operator new(0x30), 0x410CE0
		WWMouseClass::Instance->ShowCursor(); // slot 4
	}
	TabClass::Instance.SidebarClass::InitGUI(); // 0x6ABD30 on the map object (0x87F7E8)
	// The battlefield gadget's rectangle (GadgetClass +0x0C..+0x18 of
	// DisplayTacticalClass::Instance, 0x8A06F8): one 16-byte copy to
	// 0x8A0704.
	GadgetClass & tactical = DisplayTacticalClass::Instance;
	tactical.X = bounds.X;
	tactical.Y = bounds.Y;
	tactical.Width = bounds.Width;
	tactical.Height = bounds.Height;
	if (ToolTipManager::GameInstance != nullptr) { // 0x887368
		ToolTip tip;
		tip.GadgetID = 500;    // +0x00
		tip.Bounds = bounds;   // +0x04
		tip.Text = nullptr;    // +0x14
		tip.Unknown_18 = false; // +0x18
		ToolTipManager::GameInstance->Remove(500); // 0x724730
		ToolTipManager::GameInstance->Add(tip);    // 0x724580
	}
	MessageListClass & messages = MessageListClass::Instance; // 0xA8BC60
	messages.Init(bounds.X + 3, bounds.Y, 6, 0x62, 0xE, -1, -1, 0, 0x14, 0x62, bounds.Width - 6); // 0x5D3A60
	messages.SetWidth(bounds.Width); // 0x5D4AD0
}
