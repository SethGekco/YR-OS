// The owner-draw procedures by the executable's addresses
// (platform/windowprocedures.h). Kept apart from windowprocedures.cpp, which
// includes <windows.h>: the game's headers here never see its macros.
#include "platform/windowprocedures.h"
#include "ui/ownerdraw.h"
#include "ui/ownerdrawhandlers2.h"

Platform::WindowProcedure Platform::Converted_Procedure_At(std::uintptr_t address)
{
	switch (address) {
	case OwnerDraw::DefaultHandler: return &OwnerDraw::DefaultHandlerProc;
	case OwnerDraw::ScrollBarHandler: return &OwnerDraw::ScrollBarHandlerProc;
	case OwnerDraw::ListBoxHandler: return &OwnerDraw::ListBoxHandlerProc;
	case OwnerDraw::ComboBoxHandler: return &OwnerDraw::ComboBoxHandlerProc;
	case OwnerDraw::TrackBarHandler: return &OwnerDraw::TrackBarHandlerProc;
	case OwnerDraw::ProgressHandler: return &OwnerDraw::ProgressHandlerProc;
	case OwnerDraw::NewEditHandler: return &OwnerDraw::NewEditHandlerProc;
	case OwnerDraw::EditHandler: return &OwnerDraw::EditHandlerProc;
	case OwnerDraw::StaticHandler: return &OwnerDraw::StaticHandlerProc;
	case OwnerDraw::SysTabHandler: return &OwnerDraw::SysTabHandlerProc;
	case OwnerDraw::GroupBoxButtonHandler: return &OwnerDraw::GroupBoxButtonHandlerProc;
	case OwnerDraw::OwnerDrawButtonHandler: return &OwnerDraw::OwnerDrawButtonHandlerProc;
	case OwnerDraw::CheckBoxButtonHandler: return &OwnerDraw::CheckBoxButtonHandlerProc;
	case OwnerDraw::AutoRadioButtonHandler: return &OwnerDraw::AutoRadioButtonHandlerProc;
	case OwnerDraw::HotkeyHandler: return &OwnerDraw::HotkeyHandlerProc;
	case OwnerDraw::SysListViewHandler: return &OwnerDraw::SysListViewHandlerProc;
	case OwnerDraw::ComboDropWindowHandler: return &OwnerDraw::ComboDropWindowHandlerProc;
	case OwnerDraw::NewEditDefaultHandler: return &OwnerDraw::NewEditDefaultHandlerProc;
	default: return nullptr;
	}
}
