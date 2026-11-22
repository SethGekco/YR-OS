// The online lobby's embedded web browser (ui/webbrowser.h), wave 23w
// (WOL pass, fork D): the WebBrowser COM object's 18 slots and the page
// it shows. WebBrowser::Instance is defined with its first reader
// (ui/ownerdrawime.cpp); WOL::Open_Browser_Dialog (0x773E90), which makes
// the object, is in wol/waitdialog.cpp.

#include "ui/webbrowser.h"

#include "game/initialvalues.h"
#include "pending/seams_wol.h"
#include "platform/com.h"
#include "platform/registry.h"
#include "platform/windowops.h"
#include "runtime/debuglog.h"
#include "runtime/refcountptr.h"
#include "runtime/wstring.h"
#include "session/playerprofile.h"
#include "session/sessionclass.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "ui/wolapioptions.h"
#include "wol/flowcommon.h"

#include <cstddef>
#include <cstring>
#include <string>

namespace {

char const UrlKey[] = "Software\\Westwood\\Yuri's Revenge\\URL"; // 0x849690
char const GameKey[] = "Software\\Westwood\\Yuri's Revenge";     // 0x84964C
char const HtmlPathValue[] = "HTMLPath";                          // 0x849640
WideChar const FrameFile[] = u"frame.htm";                        // 0x84962C
WideChar const BadPageFile[] = u"BadPage.htm";                    // 0x8496C4
WideChar const MainFrame[] = u"Main";                             // 0x8496B8
unsigned const KeyRead = 0x20019;                                 // KEY_READ

// mbstowcs (0x7CC2AC) in the C locale: each byte becomes one unit, at
// most `count` of them, the terminator among them when it fits.
void Widen(WideChar * to, char const * from, std::size_t count)
{
	for (std::size_t i = 0; i < count; ++i) {
		to[i] = static_cast<unsigned char>(from[i]);
		if (from[i] == 0) {
			return;
		}
	}
}

// wcstombs (0x7CC447) in the C locale: each unit becomes one byte, at most
// `count` of them, the terminator among them when it fits; a unit above
// 0xFF stops the conversion there (the C runtime's EILSEQ answer).
void Narrow(char * to, WideChar const * from, std::size_t count)
{
	for (std::size_t i = 0; i < count; ++i) {
		if (from[i] > 0xFF) {
			return;
		}
		to[i] = static_cast<char>(from[i]);
		if (from[i] == 0) {
			return;
		}
	}
}

// wcscat (0x7CA45F).
void Append(WideChar * to, WideChar const * text)
{
	while (*to != 0) {
		++to;
	}
	while ((*to++ = *text++) != 0) {
	}
}

// RegOpenKeyExA (0x7E100C) of HKEY_LOCAL_MACHINE\`path` with KEY_READ,
// RegQueryValueExA (0x7E1008) of `name` into `data` (`size` bytes; the
// type is not looked at), RegCloseKey (0x7E1004): whether both answered
// ERROR_SUCCESS (the key is closed either way once it opened).
bool Read_Value(char const * path, char const * name, char * data, unsigned size)
{
	void * key = nullptr;
	if (Platform::Registry_Open_Key(Platform::RegistryLocalMachine, path, KeyRead, &key) != 0) {
		return false;
	}
	unsigned type = 0;
	long const result = Platform::Registry_Query_Value(key, name, &type, data, &size);
	Platform::Registry_Close_Key(key);
	return result == 0;
}

// The HTMLPath value (260 bytes, 0x104) with a backslash at its end: one
// added (strcat of 0x815E74) unless the last backslash (strrchr 0x7C8DF0)
// is its last character. Deliberate change: `path` has room for the added
// backslash and a terminator (262 bytes, zeroed; the executable's 260-byte
// buffer overflows for a full-length value). False when the key or the
// value cannot be read.
bool Html_Path(char (&path)[0x104 + 2])
{
	std::memset(path, 0, sizeof(path));
	if (!Read_Value(GameKey, HtmlPathValue, path, 0x104)) {
		return false;
	}
	char const * const slash = std::strrchr(path, '\\');
	// `cmp ecx, edx; jbe`: the length against the slash's index plus one.
	if (slash == nullptr || std::strlen(path) > static_cast<std::size_t>(slash - path) + 1) {
		std::strcat(path, "\\");
	}
	return true;
}

// The path widened (0x104 units) with `file` after it. Deliberate change:
// `out` holds 0x104 + 12 units and is terminated at 0x104 before the file
// name goes on (the executable's 260-unit buffer, or the 0x200 of the URL,
// is not terminated when the path fills the 0x104 units).
template<std::size_t N>
void Path_With(WideChar (&out)[N], char const * path, WideChar const * file)
{
	static_assert(N >= 0x104 + 12);
	std::memset(out, 0, sizeof(out));
	Widen(out, path, 0x104);
	out[0x104] = 0;
	Append(out, file);
}

// A COM answer's sign (`long` is 64-bit on the host: the HRESULT's 32
// bits).
bool Failed(long result)
{
	return static_cast<int>(result) < 0;
}

} // namespace

// gamemd 0x773A40 WebBrowser::QueryInterface(IID const &, void **)
long WebBrowser::QueryInterface(ClassID const & interfaceId, void ** out)
{
	*out = nullptr;
	if (!Platform_SameId(interfaceId, WebBrowserIds::Unknown) && !Platform_SameId(interfaceId, WebBrowserIds::Events)) { // 0x7F7C90, 0x7F7C20: repe cmpsd
		return static_cast<long>(0x80004002u); // E_NOINTERFACE
	}
	*out = static_cast<IWOLBrowserEvent *>(this);
	AddRef(); // slot 1
	return 0;
}

// gamemd 0x773AA0 WebBrowser::AddRef()
unsigned long WebBrowser::AddRef()
{
	return static_cast<unsigned long>(++RefCount); // +0x04
}

// gamemd 0x773AB0 WebBrowser::Release()
unsigned long WebBrowser::Release()
{
	int const count = --RefCount; // +0x04
	if (count != 0) {
		return static_cast<unsigned long>(count);
	}
	// The executable tests `this` for null first.
	Destroy(1); // slot 17
	return 0;
}

// gamemd 0x773AD0 WebBrowser::On_Quit() (?)
long WebBrowser::On_Quit()
{
	if (Window != nullptr) { // +0x410
		int * const quit = reinterpret_cast<int *>(Platform::Get_Window_Long(Window, 8)); // 0x7E1474; DWL_USER
		// Deliberate guard: no value (a window Open_Browser_Dialog did not
		// set up) is skipped where the executable writes through null.
		if (quit != nullptr) {
			*quit = 1;
		}
	}
	return 0;
}

// gamemd 0x773B00 WebBrowser::On_Event_4(int, int) (?)
long WebBrowser::On_Event_4(int first, int second)
{
	(void)first;
	(void)second;
	return 0;
}

// gamemd 0x773B10 WebBrowser::On_Frame_Ready(int, int) (?)
long WebBrowser::On_Frame_Ready(int first, int ready)
{
	(void)first;
	// Deliberate guard: without a component nothing is asked (the
	// executable calls through +0x08 as it is; only the component calls
	// this slot).
	if (ready != 0 && Browser != nullptr) {
		Component()->Navigate(Url, 0, MainFrame); // +0x40; +0x0C; 0x8496B8
	}
	return 0;
}

// gamemd 0x773B40 WebBrowser::On_Event_6() (?)
long WebBrowser::On_Event_6()
{
	return 0;
}

// gamemd 0x773B50 WebBrowser::On_Event_7(int, int) (?)
long WebBrowser::On_Event_7(int first, int second)
{
	(void)first;
	(void)second;
	return 0;
}

// gamemd 0x773B60 WebBrowser::On_Event_8() (?)
long WebBrowser::On_Event_8()
{
	return 0;
}

// gamemd 0x773B70 WebBrowser::On_Event_9(int) (?)
long WebBrowser::On_Event_9(int value)
{
	(void)value;
	return 0;
}

// gamemd 0x773B80 WebBrowser::On_Event_10(int) (?)
long WebBrowser::On_Event_10(int value)
{
	(void)value;
	return 0;
}

// gamemd 0x773B90 WebBrowser::On_Event_11(int) (?)
long WebBrowser::On_Event_11(int value)
{
	(void)value;
	return 0;
}

// gamemd 0x773BA0 WebBrowser::On_Event_12() (?)
long WebBrowser::On_Event_12()
{
	return static_cast<long>(0x80004005u); // E_FAIL
}

// gamemd 0x773BB0 WebBrowser::On_Event_13(int, int, int, int) (?)
long WebBrowser::On_Event_13(int first, int second, int third, int fourth)
{
	(void)first;
	(void)second;
	(void)third;
	(void)fourth;
	return 0;
}

// gamemd 0x773BC0 WebBrowser::On_Page_Failed_Certification() (?)
long WebBrowser::On_Page_Failed_Certification()
{
	Debug::Log("!!!!! PAGE FAILED CERTIFICATION !!!!!\n"); // 0x8496DC
	char path[0x104 + 2];
	if (!Html_Path(path)) {
		return 0;
	}
	Path_With(Url, path, BadPageFile); // 0x7CC2AC, 0x7CA45F; +0x0C
	WideChar frame[0x104 + 12];
	Path_With(frame, path, FrameFile);
	// Deliberate guard: without a component E_POINTER (the executable
	// calls through +0x08 as it is; only the component calls this slot).
	if (Browser == nullptr) {
		return static_cast<long>(0x80004003u);
	}
	return Component()->Navigate(frame, 0, nullptr); // +0x40
}

// gamemd 0x773D20 WebBrowser::On_Error_Message(WideChar const *) (?)
long WebBrowser::On_Error_Message(WideChar const * message)
{
	Debug::Log("OnErrorMsg- %S\n", message); // 0x849704
	return 0;
}

// gamemd 0x773D40 WebBrowser::On_Login(WideChar const *, WideChar const *) (?)
long WebBrowser::On_Login(WideChar const * login, WideChar const * password)
{
	// wcstombs into 64 bytes each. Deliberate change: one byte more,
	// zeroed, so a 64-character name stays terminated (the executable's
	// buffers then run into the next stack bytes).
	char name[0x40 + 1] = {};
	char word[0x40 + 1] = {};
	Narrow(name, login, 0x40);    // 0x7CC447
	Narrow(word, password, 0x40);
	Wstring const key(name); // 0x7B4630
	Debug::Log("Register WWOnline login: %s - %s\n", name, word); // 0x849714
	RefCountPtr profile; // the executable's slot, which 0x778A20 constructs in place
	PlayerProfile::Load(profile, key); // 0x778A20
	WOLAPIOptions options; // Options 0, IsRead false
	options.Read();        // 0x5175F0
	if (options.IsBit1Clear()) { // 0x5176B0
		PlayerProfile const * const loaded = static_cast<PlayerProfile const *>(profile.Pointer);
		WOL::Store_Nick(name, word, true, loaded->Locale); // 0x789500; +0x10
		SessionClass::Instance.Write_Settings(); // 0x6990A0
	}
	InitialValues::g_b73e40 = name; // 0x7B48D0; 0xB73E40: the nickname
	InitialValues::g_b7778c = word; // 0xB7778C: its password
	return 0;
} // profile (the vtable 0x7F3F44, 0x65D460), then key (0x7B46F0)

// gamemd 0x7740A0 WebBrowser::Destroy(unsigned) (?)
WebBrowser * WebBrowser::Destroy(unsigned flags)
{
	// The vtable 0x7F743C stored first.
	Debug::Log("Destructing embedded WebBrowser\n"); // 0x849608
	if (Browser != nullptr) { // +0x08
		Debug::Log("Releasing WOLBrowser\n"); // 0x8495F0
		Component()->Remove_Event_Sink(static_cast<IWOLBrowserEvent *>(this)); // +0x18
		Component()->Shutdown();                                                // +0x10
	}
	if (Browser != nullptr) {
		Component()->Release(); // +0x08
	}
	if ((flags & 1) != 0) {
		delete this; // 0x7C8B3D
	}
	return this; // the pointer's value only
}

// gamemd 0x773600 WebBrowser::Show_Topic(char const *) (?)
bool WebBrowser::Show_Topic(char const * topic)
{
	void * key = nullptr;
	if (Platform::Registry_Open_Key(Platform::RegistryLocalMachine, UrlKey, KeyRead, &key) != 0) { // 0x7E100C
		return false;
	}
	// The value's name: `topic` (strcpy into 64 bytes), with "X"
	// (0x84968C) when there is no component. Deliberate change: the topic
	// is cut at 63 characters (the executable's copy is unbounded).
	std::string name;
	for (std::size_t i = 0; i < 63 && topic[i] != 0; ++i) {
		name += topic[i];
	}
	if (Browser == nullptr) {
		name += "X";
	}
	// Deliberate change: one byte more than the 0x200 asked for, zeroed, so
	// a value stored without a terminator ends inside the buffer.
	char value[0x200 + 1] = {};
	unsigned type = 0;
	unsigned size = 0x200;
	long const result = Platform::Registry_Query_Value(key, name.c_str(), &type, value, &size); // 0x7E1008
	Platform::Registry_Close_Key(key); // 0x7E1004
	if (result != 0) {
		return false;
	}
	Debug::Log("Showing webpage '%s' - %s\n", topic, value); // 0x849670
	if (Browser == nullptr) {
		return Seam::View_Html_External(value); // 0x551630
	}
	Widen(Url, value, 0x200); // 0x7CC2AC; +0x0C
	char path[0x104 + 2];
	if (!Html_Path(path)) {
		return false;
	}
	WideChar frame[0x104 + 12];
	Path_With(frame, path, FrameFile); // 0x7CC2AC, 0x7CA45F; 0x84962C
	if (Failed(Component()->Navigate(frame, 0, nullptr))) { // +0x40
		return false;
	}
	if (Browser != nullptr) { // tested again
		Component()->Show(); // +0x1C
		IsShown = true;      // +0x40C
	}
	return true;
}

// The executable's 0x773E30 (not in the ledger, no marker).
std::intptr_t WebBrowser::Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	std::intptr_t const answer = UI::StandardWndProc(dialog, message, wParam, lParam); // 0x622B50
	if (answer != 0) {
		return answer;
	}
	if (message == 0x110) { // WM_INITDIALOG
		OwnerDrawLayoutSize size;
		size.Width = 800;
		size.Height = 600;
		OwnerDraw::UpdateControlPosition(dialog, &size); // 0x60C4A0
	}
	return 0;
}
