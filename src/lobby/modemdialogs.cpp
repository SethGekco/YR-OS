// The multiplayer layer's small dialogs (lobby/modemdialogs.h), wave 22a.

#include "platform/systemcall.h"
#include "lobby/modemdialogs.h"

#include "platform/windowops.h"
#include "text/stringtable.h"
#include "ui/ui.h"
#include "ui/wwmessagebox.h"

namespace {

char const SourceFile[] = "D:\\ra2mdpost\\MPLayer.CPP"; // 0x82E134

} // namespace

// gamemd 0x5C6080 MPLayer::Command_Dialog_Proc(HWND, unsigned, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK MPLayer::Command_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return handled;
	}
	if (message == 0x111) { // WM_COMMAND
		*reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)) = static_cast<int>(wParam & 0xFFFF); // 0x7E1474
	}
	return 0;
}

// gamemd 0x5C60D0 MPLayer::OK_Cancel_Box(WideChar const *) (?)
bool MPLayer::OK_Cancel_Box(WideChar const * message)
{
	WWMessageBox box(u" "); // the caption at 0x82083C
	WideChar const * const cancel = StringTable::LoadString("TXT_CANCEL", nullptr, SourceFile, 0x6C); // 0x825FD0; 0x734E60
	WideChar const * const ok = StringTable::LoadString("TXT_OK", nullptr, SourceFile, 0x6C);         // 0x825FB0
	return box.Process(message, ok, cancel, nullptr, false) == 0; // 0x5D3490
}
