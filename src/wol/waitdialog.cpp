// The online code's waiting dialog and the modal loop (wol/waitdialog.h),
// wave 22w.

#include "platform/systemcall.h"
#include "wol/waitdialog.h"

#include "convert/convertclass.h"
#include "file/filesystem.h"
#include "platform/com.h"
#include "platform/sleep.h"
#include "platform/window.h"
#include "platform/wintimer.h"
#include "platform/windowops.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/structures.h"
#include "session/wol.h"
#include "ui/dialogshims.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/titlepicture.h"
#include "ui/webbrowser.h"
#include "ui/ui.h"
#include "wol/eventsinks.h"

bool OwnerDraw::WaitCycloAllocated = false;          // 0xB0FC73
BytePalette * OwnerDraw::WaitCycloPalette = nullptr; // 0xB0FC74
bool OwnerDraw::WaitCycloLoaded = false;             // 0xB0FC7C

int WOL::WaitDialogDelay = 7000; // 0x84A248

// gamemd 0x72CBA0 OwnerDraw::Load_Wait_Cyclo() (?)
void OwnerDraw::Load_Wait_Cyclo()
{
	if (!WaitCycloLoaded) {
		WaitCycloShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("WAITCYLO.SHP", WaitCycloAllocated)); // 0x845540; 0x4A38D0
		ConvertClass::CreateFromFile("WAITCYLO.PAL", WaitCycloPalette, WaitCycloConvert); // 0x845530; 0x72ADE0
		WaitCycloLoaded = true;
	}
}

namespace {

bool On_Stack(void * dialog)
{
	for (int i = 0; i < UI::DialogCount; ++i) { // 0xB72F50
		if (UI::DialogStack[i].Window == dialog) { // 0xB72D28
			return true;
		}
	}
	return false;
}

} // namespace

// gamemd 0x7759E0 WOL::Run_Modal_Dialog(void *, bool (*)(), int, bool, bool) (?)
int WOL::Run_Modal_Dialog(void * dialog, bool (*service)(), int unused, bool foreground, bool show)
{
	(void)unused;
	if (foreground) {
		Platform::Set_Foreground_Window(dialog);
		Platform::Send_Message(dialog, 0x4A9, 0, 1);
	}
	if (show) {
		Platform::Show_Window(dialog, 1); // SW_SHOWNORMAL
	}
	while (On_Stack(dialog)) {
		if (service != nullptr && service()) { // `cmp al, 1`
			UI::CloseDialog(dialog, 2); // 0x7757E0
		}
		if (!ChatMuted) { // 0xB77DC1
			Refresh_Dialog_Frame(false); // 0x532100
		}
		++MessagePumpCount; // 0xAA0430
		Platform::Message message{};
		if (Peek_Message(&message, nullptr, 0, 0, 1) != 0) { // 0x53E770; PM_REMOVE
			for (;;) {
				Platform_TranslateMessage(&message); // 0x7E14BC
				Platform_DispatchMessage(&message);  // 0x7E14C0
				if (!On_Stack(dialog) || Peek_Message(&message, nullptr, 0, 0, 1) == 0) {
					break;
				}
			}
		}
		Platform::Sleep_For(0); // 0x7E11F0
	}
	if (foreground) {
		Platform::Send_Message(dialog, 0x4A9, 0, 0);
	}
	return UI::DialogResult; // 0xB72F4C
}

// The waiting dialog's procedure (in the ledger since wave 25b).
// gamemd 0x792CF0 WOL::Wait_Dialog_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK WOL::Wait_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	switch (message) {
	case 0x2: // WM_DESTROY
		Platform::Timer_Kill(dialog, 0x45); // 0x7E148C
		return 0;
	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);             // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog); // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 0;
	case 0x14: // WM_ERASEBKGND
		return 1;
	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;
	case 0x111: // WM_COMMAND
		switch (wParam & 0xFFFF) {
		case 0x58D:
			Platform::Set_Event(Events[EventAbort]); // 0x7E1234; 0xB73684
			UI::CloseDialog(dialog, 1);              // 0x7757E0
			return 0;
		case 0x58E:
			Open_Browser_Dialog("NetStatus"); // 0x84BBF8; 0x773E90
			return 0;
		default:
			return 0;
		}
	case 0x113: // WM_TIMER
		if (wParam == 0x45) {
			Platform::Show_Window(dialog, 5); // SW_SHOW; 0x7E1498
			Platform::Timer_Kill(dialog, 0x45);
		}
		return 0;
	case 0x497:
		Platform::Send_Message(dialog, 0x4A9, 0, 1);
		Platform::Timer_Set(dialog, 0x45, static_cast<unsigned>(WaitDialogDelay)); // 0x7E1494; 0x84A248
		OwnerDraw::MarkDialog(dialog); // 0x608440
		{
			void * const control = Platform::Get_Dialog_Item(dialog, 0x7A9); // 0x7E14A8
			Platform_PostMessage(control, 0x4D5, 0, 0); // 0x7E14AC
			Platform_PostMessage(control, 0x4D3, 0, 0);
		}
		return 0;
	default: // WM_INITDIALOG included
		return 0;
	}
}

// gamemd 0x792E90 WOL::Set_Wait_Text(WideChar const *) (?)
void WOL::Set_Wait_Text(WideChar const * text)
{
	if (void * const dialog = UI::FindDialog(0xC4)) { // 0x775940
		Platform::Send_Dialog_Item_Message(dialog, 0x5B2, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text)); // 0x7E1490
	}
}

// gamemd 0x792EC0 WOL::Answer_Arrived(unsigned) (?)
void WOL::Answer_Arrived(unsigned bit)
{
	if (void * const dialog = UI::FindDialog(0xC4)) { // 0x775940
		AwaitedAnswers &= ~bit; // 0xB77DC8
		if (AwaitedAnswers == 0) {
			UI::CloseDialog(dialog, 0); // 0x7757E0
		}
	}
	if (void * const field = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x540)) { // 0x775B10; 0x7E14A8
		Platform::Set_Focus(field); // 0x7E13CC
	}
}

// gamemd 0x773E90 WOL::Open_Browser_Dialog(char const *) (?)
void WOL::Open_Browser_Dialog(char const * topic)
{
	if (topic == nullptr || topic[0] == 0) {
		Debug::Log("DoWebPageDialog: Invalid parameter.\n"); // 0x849738
		return;
	}
	Debug::Log("Creating WebBrowser Dialog for %s.\n", topic); // 0x849760
	void * const dialog = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0x131)),
		&WebBrowser::Dialog_Proc, 0); // 0x622650; the procedure at 0x773E30
	if (dialog == nullptr) {
		return;
	}
	// The dialog's own value (DWL_USER) points at the flag the browser's
	// slot 3 sets to end the wait.
	int quit = 0;
	Platform::Set_Window_Long(dialog, 8, reinterpret_cast<std::intptr_t>(&quit)); // 0x7E1470
	OwnerDraw::SetWindowSkipDraw(dialog, true); // 0x606740
	UI::FocusOnWindow(dialog);                  // 0x622800
	LTRBStruct client;
	if constexpr (Fixes::Enabled) {
		// FIX WOLBrowserDialogClientRect: when GetClientRect fails the
		// executable reads the rectangle's uninitialized stack words
		// (garbage C++ cannot reproduce); this reads zeros then.
		client = LTRBStruct{0, 0, 0, 0};
	}
	Platform::Get_Client_Rect(dialog, &client); // 0x7E14C4
	// The 800 x 600 rectangle in the middle (`cdq; sub; sar`: halves
	// rounded toward zero).
	LTRBStruct area;
	area.Left = (client.Right - client.Left - 800) / 2 + client.Left;
	area.Right = area.Left + 800;
	area.Top = (client.Bottom - client.Top - 600) / 2 + client.Top;
	area.Bottom = area.Top + 600;
	// The object (operator new of 0x414 bytes, the constructor 0x773500
	// inline: one reference, no component, not shown, "Instantiating
	// embedded WebBrowser" logged; `new` throws where the executable tests
	// for null).
	WebBrowser * const browser = new WebBrowser; // 0x7C8E17
	browser->Window = dialog; // +0x410
	Debug::Log("Creating WOLBrowser component.\n"); // 0x8495AC
	long const made = Platform_CoCreateInstance(WebBrowserIds::Class, nullptr, 1, WebBrowserIds::Interface,
		&browser->Browser); // 0x7E15FC; 0x7F7C60, CLSCTX_INPROC_SERVER, 0x7F7C30
	if (static_cast<int>(made) >= 0) {
		Debug::Log("Starting up WOLBrowser\n"); // 0x849594
		IWOLBrowser * const component = browser->Component();
		component->Set_Event_Sink(static_cast<IWOLBrowserEvent *>(browser)); // +0x14
		component->Startup(dialog, &area);                                    // +0x0C
		component->Set_Option(1);                                             // +0x3C
	}
	WebBrowser::Instance = browser; // 0xB72D0C
	if (browser->Show_Topic(topic)) { // 0x773600
		// Quirk kept: with no component (the external viewer shown) nothing
		// sets the flag, so the wait lasts until UI::Updated answers true.
		while (quit == 0 && !UI::Updated()) { // 0x623120
		}
	}
	WebBrowser::Instance->Release(); // slot 2, through the global
	WebBrowser::Instance = nullptr;
	UI::EndDialog(dialog); // 0x622720
}
