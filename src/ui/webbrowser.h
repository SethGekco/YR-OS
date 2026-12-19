#pragma once

// The embedded web browser dialog of the online lobby (RTTI WebBrowser,
// vtable 0x7F743C, 18 slots; 0x414 bytes, made by 0x773E90). Wave 14a,
// dialog pass, named the fields IsWebBrowserVisible reads; wave 23w (WOL
// pass) converted the class: the COM object the game hands the browser
// component (WOLBrowser) as its event sink, its 18 slots
// (wol/webbrowser.cpp) and the component's interface as the game calls
// it. The methods are __stdcall COM methods in the executable, the
// HRESULTs 32-bit: `long` answers here (negative on failure as in the
// game).

#include "core/basicstructures.h"
#include "platform/systemcall.h"

#include <cstdint>

struct LTRBStruct;

// (?) The browser component's interface (CoCreateInstance of class
// {E6F33E57-C630-4EAF-AA4A-43F3A59EA608}, 0x7F7C60, interface
// {0315484A-DC04-47A5-8F50-CDB7402425C5}, 0x7F7C30). The component is
// the library's code, not the executable's: the slots the game calls are
// pure (the tests fill them), named by what the game does with them; the
// six between +0x20 and +0x3C are never called, their arguments are
// unknown (answering E_NOTIMPL here). Named by behavior. Every slot is
// __stdcall, as the component's are (OPENYR_SYSTEM_CALL).
struct IWOLBrowser
{
	virtual long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) = 0; // +0x00
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef() = 0;                                       // +0x04
	virtual unsigned long OPENYR_SYSTEM_CALL Release() = 0;                                      // +0x08
	// (?) The browser put into `window` over `rect` (the dialog's 800 x 600
	// centre).
	virtual long OPENYR_SYSTEM_CALL Startup(void * window, LTRBStruct const * rect) = 0;        // +0x0C
	// (?) The browser closed (before the sink is dropped, the release last).
	virtual long OPENYR_SYSTEM_CALL Shutdown() = 0;                                              // +0x10
	// (?) `sink` (the WebBrowser object) to be told what happens.
	virtual long OPENYR_SYSTEM_CALL Set_Event_Sink(void * sink) = 0;                             // +0x14
	// (?) `sink` no longer told.
	virtual long OPENYR_SYSTEM_CALL Remove_Event_Sink(void * sink) = 0;                          // +0x18
	// (?) The browser's window shown (after the first page was asked for).
	virtual long OPENYR_SYSTEM_CALL Show() = 0;                                                  // +0x1C
	// (?) The browser's window hidden (WebBrowser::Hide).
	virtual long OPENYR_SYSTEM_CALL Hide() = 0;                                                  // +0x20
	virtual long OPENYR_SYSTEM_CALL Unknown_24() { return static_cast<long>(0x80004001u); }      // +0x24
	virtual long OPENYR_SYSTEM_CALL Unknown_28() { return static_cast<long>(0x80004001u); }      // +0x28
	virtual long OPENYR_SYSTEM_CALL Unknown_2C() { return static_cast<long>(0x80004001u); }      // +0x2C
	virtual long OPENYR_SYSTEM_CALL Unknown_30() { return static_cast<long>(0x80004001u); }      // +0x30
	virtual long OPENYR_SYSTEM_CALL Unknown_34() { return static_cast<long>(0x80004001u); }      // +0x34
	virtual long OPENYR_SYSTEM_CALL Unknown_38() { return static_cast<long>(0x80004001u); }      // +0x38
	// (?) An option set (the game passes 1 right after Startup).
	virtual long OPENYR_SYSTEM_CALL Set_Option(int value) = 0;                                   // +0x3C
	// (?) `url` (wide) loaded into the frame `target` (null: the whole
	// browser; L"Main": the page frame); the second argument is always 0.
	virtual long OPENYR_SYSTEM_CALL Navigate(WideChar const * url, int unused, WideChar const * target) = 0; // +0x40

protected:
	~IWOLBrowser() = default;
};

// (?) The component's events, as the WebBrowser object answers them (the
// interface {28CC9F2D-1F5F-4D3F-A8C6-0C8C2172D68D}, 0x7F7C20). Slot
// numbers are the vtable's; the event names are by behavior (the
// executable keeps no names), the argument counts are the `ret`
// immediates of WebBrowser's bodies, which are __stdcall
// (OPENYR_SYSTEM_CALL), `this` on the stack.
struct IWOLBrowserEvent
{
	virtual long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) = 0; // slot 0
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef() = 0;                                       // slot 1
	virtual unsigned long OPENYR_SYSTEM_CALL Release() = 0;                                      // slot 2
	virtual long OPENYR_SYSTEM_CALL On_Quit() = 0;                                               // slot 3
	virtual long OPENYR_SYSTEM_CALL On_Event_4(int first, int second) = 0;                       // slot 4
	virtual long OPENYR_SYSTEM_CALL On_Frame_Ready(int first, int ready) = 0;                    // slot 5
	virtual long OPENYR_SYSTEM_CALL On_Event_6() = 0;                                            // slot 6
	virtual long OPENYR_SYSTEM_CALL On_Event_7(int first, int second) = 0;                       // slot 7
	virtual long OPENYR_SYSTEM_CALL On_Event_8() = 0;                                            // slot 8
	virtual long OPENYR_SYSTEM_CALL On_Event_9(int value) = 0;                                   // slot 9
	virtual long OPENYR_SYSTEM_CALL On_Event_10(int value) = 0;                                  // slot 10
	virtual long OPENYR_SYSTEM_CALL On_Event_11(int value) = 0;                                  // slot 11
	virtual long OPENYR_SYSTEM_CALL On_Event_12() = 0;                                           // slot 12
	virtual long OPENYR_SYSTEM_CALL On_Event_13(int first, int second, int third, int fourth) = 0; // slot 13
	virtual long OPENYR_SYSTEM_CALL On_Page_Failed_Certification() = 0;                          // slot 14
	virtual long OPENYR_SYSTEM_CALL On_Error_Message(WideChar const * message) = 0;              // slot 15
	virtual long OPENYR_SYSTEM_CALL On_Login(WideChar const * login, WideChar const * password) = 0; // slot 16

protected:
	~IWOLBrowserEvent() = default;
};

class WebBrowser final : public IWOLBrowserEvent
{
public:
	// The constructor (0x773500; inline in 0x773E90): "Instantiating
	// embedded WebBrowser" logged; one reference, no component, not shown,
	// no window. The executable leaves the URL (+0x0C) unwritten (see FIX
	// WebBrowserUrlUnset).
	WebBrowser();
	// The destructor (0x773540): the component let go as Destroy says
	// (the body Destroy runs). Without a component nothing is called.
	~WebBrowser();
	// (?) A browser for `window` over `rect` (0x773450, a __fastcall
	// static with `window` in ECX and `rect` in EDX; no caller in the
	// executable): the object made (operator new of 0x414 bytes, the
	// constructor in line; null when the allocation fails), the window
	// kept, "Creating WOLBrowser component." logged and the component made
	// (CoCreateInstance, in process); when that succeeds "Starting up
	// WOLBrowser" logged, this object made its event sink (+0x14), the
	// component started in `window` over `rect` (+0x0C) and its option 1
	// set (+0x3C), the answers dropped. The object answered, with or
	// without a component. Named by behavior (Open_Browser_Dialog,
	// 0x773E90, holds the same steps in line).
	static WebBrowser * Create(void * window, LTRBStruct const * rect);
	// (?) The component shown (+0x1C, its answer dropped) and IsShown set,
	// when there is a component (0x773860; no caller in the executable,
	// Show_Topic holds it in line). Named by behavior.
	void Show();
	// (?) The component hidden (+0x20, its answer dropped) and IsShown
	// cleared, when there is a component (0x773880; no caller in the
	// executable). Named by behavior.
	void Hide();
	WebBrowser(WebBrowser const &) = delete;
	WebBrowser & operator=(WebBrowser const &) = delete;

	// Slot 0 (0x773A40): `*out` cleared; IUnknown or the event interface
	// {28CC9F2D-...}: `*out` this object and one more reference (through
	// slot 1), 0 (S_OK); anything else 0x80004002 (E_NOINTERFACE). `out` is
	// not tested for null (written at once in the executable).
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) override;
	// Slot 1 (0x773AA0): one more reference, the new count (no interlock).
	unsigned long OPENYR_SYSTEM_CALL AddRef() override;
	// Slot 2 (0x773AB0): one reference less, the new count; at none the
	// object destroys itself (slot 17 with 1) and the answer is 0.
	unsigned long OPENYR_SYSTEM_CALL Release() override;
	// Slot 3 (0x773AD0): with a window, the int its DWL_USER value (8)
	// points at set to 1 (Open_Browser_Dialog's loop ends). 0.
	long OPENYR_SYSTEM_CALL On_Quit() override;
	// Slots 4, 6 to 11 and 13 (0x773B00, 0x773B40 .. 0x773B90, 0x773BB0):
	// nothing. 0.
	long OPENYR_SYSTEM_CALL On_Event_4(int first, int second) override;
	// Slot 5 (0x773B10): when `ready` is set, the URL (+0x0C) loaded into
	// the frame L"Main" (Navigate, its answer dropped). 0.
	long OPENYR_SYSTEM_CALL On_Frame_Ready(int first, int ready) override;
	long OPENYR_SYSTEM_CALL On_Event_6() override;
	long OPENYR_SYSTEM_CALL On_Event_7(int first, int second) override;
	long OPENYR_SYSTEM_CALL On_Event_8() override;
	long OPENYR_SYSTEM_CALL On_Event_9(int value) override;
	long OPENYR_SYSTEM_CALL On_Event_10(int value) override;
	long OPENYR_SYSTEM_CALL On_Event_11(int value) override;
	// Slot 12 (0x773BA0): nothing. 0x80004005 (E_FAIL).
	long OPENYR_SYSTEM_CALL On_Event_12() override;
	long OPENYR_SYSTEM_CALL On_Event_13(int first, int second, int third, int fourth) override;
	// Slot 14 (0x773BC0): "!!!!! PAGE FAILED CERTIFICATION !!!!!" logged;
	// the HTMLPath value of HKLM\Software\Westwood\Yuri's Revenge (260
	// bytes) read, a backslash added unless it ends in one, the URL (+0x0C)
	// made that path widened with L"BadPage.htm", and the path widened with
	// L"frame.htm" loaded into the whole browser (Navigate with no target):
	// its answer. 0 when the key or the value cannot be read.
	long OPENYR_SYSTEM_CALL On_Page_Failed_Certification() override;
	// Slot 15 (0x773D20): "OnErrorMsg- %S" logged with `message`. 0.
	long OPENYR_SYSTEM_CALL On_Error_Message(WideChar const * message) override;
	// Slot 16 (0x773D40): the WWOnline login the page registered: `login`
	// and `password` narrowed (wcstombs, 64 bytes each), "Register WWOnline
	// login: %s - %s" logged, the login's profile loaded
	// (PlayerProfile::Load); when the Westwood Online options (read from the
	// registry) have bit 1 clear, the nickname kept in the chat object's
	// first free or matching slot with the profile's locale (0x789500, 1 for
	// mangling) and the session's settings written (Write_Settings). Then
	// the player's nickname (0xB73E40) and password (0xB7778C) set. 0.
	long OPENYR_SYSTEM_CALL On_Login(WideChar const * login, WideChar const * password) override;

	// Slot 17 (0x7740A0, the scalar deleting destructor): "Destructing
	// embedded WebBrowser" logged; with a component, "Releasing WOLBrowser"
	// logged and the component told to drop this sink (+0x18) and shut down
	// (+0x10); the component released (+0x08) when there is one; the object
	// deleted when bit 0 of `flags` is set. This object answered.
	// Modelling: with bit 0 the steps are the destructor's (delete runs
	// it); without, they run on an object C++ still counts as alive.
	virtual WebBrowser * Destroy(unsigned flags);

	// (?) The page `topic` shown (0x773600, a thiscall): the value `topic`
	// (with "X" appended when there is no component: the external
	// browser's) of HKLM\Software\Westwood\Yuri's Revenge\URL read (0x200
	// bytes), "Showing webpage '%s' - %s" logged. With no component the
	// answer is the external HTML viewer's (0x551630, given the value).
	// Otherwise the URL (+0x0C) is the value widened, the HTMLPath value of
	// HKLM\Software\Westwood\Yuri's Revenge (260 bytes) read, a backslash
	// added unless it ends in one, and that path widened with L"frame.htm"
	// loaded into the whole browser (Navigate): on success the component
	// shown (+0x1C) and IsShown set, true. False when a key or value cannot
	// be read or the navigation failed. Named by behavior.
	bool Show_Topic(char const * topic);

	// (?) Create's body as a member (0x773590; no caller): Window set
	// (+0x410), "Creating WOLBrowser component." logged, the component
	// made (CoCreateInstance into Browser); when that succeeded "Starting
	// up WOLBrowser" logged and the component given this object as its
	// event sink, started on `window` and `rect`, option 1 set (the
	// answers dropped). Always true. Wave 26 (w26b11); named by behavior.
	bool Startup(void * window, LTRBStruct const * rect);

	// (?) The URL of `topic` (0x7738A0; no caller): Show_Topic's lookup,
	// the value named `topic` (with "X" when there is no component; see
	// FIX WebBrowserTopicBound) of the key
	// HKEY_LOCAL_MACHINE\Software\Westwood\Yuri's Revenge\URL read into
	// `value` (`size` bytes, not zeroed).
	// Whether the key opened and the value was read. Wave 26 (w26b11);
	// named by behavior.
	bool Topic_Url(char const * topic, char * value, unsigned size) const;

	// (?) The HTMLPath value of the key
	// HKEY_LOCAL_MACHINE\Software\Westwood\Yuri's Revenge read into `path`
	// (`size` bytes, not zeroed), with a
	// backslash added (strcat) unless its last backslash is its last
	// character (0x773970; Show_Topic's and Show's path). False when the
	// key or the value cannot be read. A value that fills `size` is not
	// terminated and the backslash goes past it (the callers' buffers: see
	// FIX WebBrowserHtmlPathBound). Wave 26 (w26b11); named by behavior.
	static bool Read_Html_Path(char * path, unsigned size);

	// The dialog's procedure (0x773E30, marked since wave 26):
	// UI::StandardWndProc's answer when it is not 0;
	// else on WM_INITDIALOG (0x110) the controls laid out for 800 x 600
	// (OwnerDraw::UpdateControlPosition); 0.
	static std::intptr_t OPENYR_CALLBACK Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

	// The component (the IWOLBrowser behind Browser).
	IWOLBrowser * Component() const { return static_cast<IWOLBrowser *>(Browser); }

	// The dialog while it is up (0x773E90 sets it and clears it again).
	static WebBrowser * Instance; // 0xB72D0C

	int RefCount = 1;                    // +0x004
	void * Browser = nullptr;            // +0x008  the WOLBrowser component (an IWOLBrowser; CoCreateInstance)
	WideChar Url[0x200];                 // +0x00C  (?) the page the frame L"Main" shows; unwritten until a page is asked for
	bool IsShown = false;                // +0x40C  (?) set once the first page was asked for and shown
	void * Window = nullptr;             // +0x410  HWND: the dialog
};

// (?) The ids the class and the dialog use (read from the executable's
// data). Named by behavior.
namespace WebBrowserIds {
// The component's class {E6F33E57-C630-4EAF-AA4A-43F3A59EA608} (0x7F7C60).
inline constexpr ClassID Class{0xE6F33E57u, 0xC630, 0x4EAF, {0xAA, 0x4A, 0x43, 0xF3, 0xA5, 0x9E, 0xA6, 0x08}}; // 0x7F7C60
// Its interface {0315484A-DC04-47A5-8F50-CDB7402425C5} (0x7F7C30).
inline constexpr ClassID Interface{0x0315484Au, 0xDC04, 0x47A5, {0x8F, 0x50, 0xCD, 0xB7, 0x40, 0x24, 0x25, 0xC5}}; // 0x7F7C30
// The event interface {28CC9F2D-1F5F-4D3F-A8C6-0C8C2172D68D} (0x7F7C20).
inline constexpr ClassID Events{0x28CC9F2Du, 0x1F5F, 0x4D3F, {0xA8, 0xC6, 0x0C, 0x8C, 0x21, 0x72, 0xD6, 0x8D}}; // 0x7F7C20
// IUnknown {00000000-0000-0000-C000-000000000046} (0x7F7C90).
inline constexpr ClassID Unknown{0x00000000u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}}; // 0x7F7C90
} // namespace WebBrowserIds
