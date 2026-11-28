// The online login's flow (wol/flowlogin.h), wave 23w (WOL pass, fork C1).

#include "wol/flowlogin.h"

#include "file/cdfileclass.h"
#include "ini/iniclass.h"
#include "pending/seams_wol.h"
#include "runtime/fixes.h"
#include "session/playerprofile.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "session/wol.h"
#include "text/stringtable.h"
#include "ui/ui.h"
#include "wol/channellist.h"
#include "wol/eventsinks.h"
#include "wol/gamestart.h"
#include "wol/ladders.h"
#include "wol/lists.h"
#include "wol/shell.h"

#include <cstdio>

bool WOL::AwaitingConnection = false;  // 0xB77DC0
int WOL::ConnectError = 0;             // 0xB77DE8
int WOL::LoginResult = 0;              // 0xB77DF8
int WOL::ServerIndex = 0;              // 0xB76468
int WOL::ServerIndex2 = 0;             // 0xB779CC
bool WOL::SaveNick = false;            // 0xB77E68
unsigned char WOL::MangleNick = 1;     // 0x84A238 (1 in the image)

namespace {

char const ProfileFile[] = "wolinfoMD.ini";              // 0x849F8C
char const WonlineFile[] = "D:\\ra2mdpost\\wonline.cpp"; // 0x84A430

// [DefaultPersona] `key` of the file (0x779B50 and 0x779DD0, the same
// code but for the key): a null Wstring without the file.
Wstring Read_Persona(char const * keyName)
{
	CDFileClass file(ProfileFile); // 0x47A9D0
	if (!file.BufferIOFileClass::Exists(false)) { // 0x431F10
		return Wstring(static_cast<char const *>(nullptr)); // 0x7B4630
	}
	INIClass ini;
	ini.Load(file, false);           // 0x525A10
	file.BufferIOFileClass::Close(); // 0x4325C0
	Wstring value;                   // 0x7B4620
	Wstring key(keyName);            // 0x84A120 "AutoLogin" / 0x84A14C "LastValid"
	Wstring section("DefaultPersona"); // 0x84A13C
	ini.ReadString(section, key, value, value); // 0x528C00
	return value; // 0x7B4690 into the caller's
}

// The top dialog's input field (0x540) given the focus, after the
// waiting dialog (0xC4) closed with every awaited answer dropped (inline
// in the executable at each way out).
void Close_Waiting(bool focusAlways)
{
	if (void * const dialog = UI::FindDialog(0xC4)) { // 0x775940
		WOL::AwaitedAnswers = 0; // 0xB77DC8
		UI::CloseDialog(dialog, 0); // 0x7757E0
	}
	void * const field = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x540); // 0x775B10; 0x7E14A8
	if (field != nullptr || focusAlways) {
		Platform::Set_Focus(field); // 0x7E13CC
	}
}

} // namespace

// gamemd 0x779730 WOL::Ask_Auto_Login() (?)
bool WOL::Ask_Auto_Login()
{
	CDFileClass file(ProfileFile); // 0x47A9D0
	if (!file.BufferIOFileClass::Exists(false)) { // 0x431F10
		return false;
	}
	INIClass ini;
	ini.Load(file, false);           // 0x525A10
	file.BufferIOFileClass::Close(); // 0x4325C0
	return ini.ReadBool("Ask", "AutoLogin", true); // 0x5295F0; 0x84A11C, 0x84A120
}

// gamemd 0x779B50 WOL::Auto_Login_Persona() (?)
Wstring WOL::Auto_Login_Persona()
{
	return Read_Persona("AutoLogin");
}

// gamemd 0x779C90 WOL::Set_Auto_Login_Persona(Wstring &) (?)
void WOL::Set_Auto_Login_Persona(Wstring & persona)
{
	CDFileClass file(ProfileFile); // 0x47A9D0
	if (!file.BufferIOFileClass::Exists(false)) { // 0x431F10
		file.RawFileClass::CreateFile();                // 0x65D150
		file.BufferIOFileClass::Close();                // 0x4325C0
		file.OpenEx(ProfileFile, FileAccessMode::Read); // 0x47AF10
	}
	INIClass ini;
	if (file.BufferIOFileClass::Exists(false)) {
		// Not closed after the load. Quirk kept (as in PlayerProfile::
		// Save): a file just made is still open for reading, so the save
		// writes through that handle and nothing reaches the file.
		ini.Load(file, false); // 0x525A10
		Wstring key("AutoLogin");          // 0x84A120
		Wstring section("DefaultPersona"); // 0x84A13C
		ini.WriteString(section, key, persona); // 0x5289E0
		ini.Save(file); // 0x526420
	}
}

// gamemd 0x779F10 WOL::Set_Last_Valid_Persona(Wstring &) (?)
void WOL::Set_Last_Valid_Persona(Wstring & persona)
{
	CDFileClass file(ProfileFile); // 0x47A9D0
	if (!file.BufferIOFileClass::Exists(false)) { // 0x431F10
		file.RawFileClass::CreateFile();                // 0x65D150
		file.BufferIOFileClass::Close();                // 0x4325C0
		file.OpenEx(ProfileFile, FileAccessMode::Read); // 0x47AF10
	}
	INIClass ini;
	if (file.BufferIOFileClass::Exists(false)) {
		ini.Load(file, false); // 0x525A10; not closed (the quirk of Set_Auto_Login_Persona)
		Wstring key("LastValid");          // 0x84A14C
		Wstring section("DefaultPersona"); // 0x84A13C
		ini.WriteString(section, key, persona); // 0x5289E0
		ini.Save(file); // 0x526420
	}
}

// gamemd 0x77A4A0 WOL::Set_Profile_Server(PlayerProfile &, Wstring const &) (?)
void WOL::Set_Profile_Server(PlayerProfile & profile, Wstring const & server)
{
	if (!(server == profile.Server)) { // 0x7B4780; +0x0C
		profile.Server = server; // 0x7B4940
		profile.Changed = true;  // +0x08
	}
}

// gamemd 0x77A700 WOL::Set_Profile_Locale(PlayerProfile &, int, int) (?)
void WOL::Set_Profile_Locale(PlayerProfile & profile, int locale, int state)
{
	if (locale == profile.Locale) { // +0x10
		if (state == 2 && !profile.LocaleVerified) { // +0x14
			profile.LocaleVerified = true;
			profile.Changed = true; // +0x08
		}
		return;
	}
	bool const take = profile.Locale == 0 || state >= profile.State; // +0x18, `setge`
	if (take && locale != 0) {
		if (state == 3) {
			profile.LocaleVerified = false;
		}
		profile.Locale = locale;
		profile.State = state;
		profile.Changed = true;
	}
}

// gamemd 0x779DD0 WOL::Last_Valid_Persona() (?)
Wstring WOL::Last_Valid_Persona()
{
	return Read_Persona("LastValid");
}

// gamemd 0x797640 WOL::Request_Server_List(unsigned) (?)
int WOL::Request_Server_List(unsigned skuBits)
{
	bool const awaiting = AwaitingConnection; // 0xB77DC0
	AwaitingConnection = true;
	Servers.Count = 0; // 0xB778D8
	ServerIndex = 0;   // 0xB76468
	ServerIndex2 = 0;  // 0xB779CC
	bool ask = true;
	if constexpr (Fixes::Enabled) {
		// FIX WOLServerListNullChat: the executable asks for the list and
		// sets the SKU through the chat object unchecked (a fault with
		// none); this asks nothing.
		ask = Chat != nullptr;
	}
	if (ask) {
		Chat->RequestServerList(SKUByte | skuBits, 0x10001, const_cast<char *>("TibSun"),
			const_cast<char *>("TibPass99"), 0x1E); // 0xAC116C +0x10; 0x84B7AC, 0x84B7B4
		Chat->SetProductSKU(ProductSKU); // +0x8C; 0x84A234
	}
	bool listCame = false;   // [esp+0x12]
	bool motdCame = false;   // [esp+0x11]
	int answer = 0;
	for (;;) {
		unsigned result = Wait_Events(Events, 18, 50); // 0x7E113C
		while (result == 0x102) { // WAIT_TIMEOUT
			Pump(); // 0x77F900
			result = Wait_Events(Events, 18, 50);
		}
		if constexpr (Fixes::Enabled) {
			// FIX WOLServerListWaitBound: for an answer past the events
			// (WAIT_FAILED, an abandoned wait) the executable resets the
			// handle it reads before or after the array (data C++ cannot
			// reproduce) and goes on; this resets nothing for it.
			if (result >= 18) {
				continue;
			}
		}
		// The handle at Events + 4 * result, 32-bit address arithmetic
		// (WAIT_FAILED reads the word before), quirk kept.
		Reset_Event(Events[static_cast<int>(result)]); // 0x7E1178
		if (result == EventAbort) {
			answer = 1;
			break;
		}
		if (result == 8) {
			answer = 2;
			break;
		}
		if (result == 1) {
			listCame = true;
			if (motdCame) {
				answer = 0;
				break;
			}
			continue;
		}
		if (result != 9) {
			continue;
		}
		unsigned const error = static_cast<unsigned>(ConnectError); // 0xB77DE8
		if ((error >= 0x80040067u && error <= 0x8004006Au) || error == 0x8004006Cu || error == 0x8004006Du) {
			Seam::NetShare_Message_Box(StringTable::LoadString("TXT_CANT_CONNECT", nullptr, WonlineFile, 0x5F45), 0,
				&Service_Pump, false); // 0x84A5BC; 0x5E2CD0; 0x77D710
			answer = 1;
			break;
		}
		if (error == 0x4012Fu) {
			motdCame = true;
			if (listCame) {
				answer = 0;
				break;
			}
		}
	}
	Close_Waiting(false);
	AwaitingConnection = awaiting;
	return answer;
}

// gamemd 0x786EF0 WOL::Show_Login_Error() (?)
bool WOL::Show_Login_Error()
{
	unsigned const result = static_cast<unsigned>(LoginResult); // 0xB77DF8
	if (result != 0x80040077u && result != 0x80040078u && result != 0x80040072u && result != 0x80040074u
		&& result != 0x80040075u && result != 0x80040076u) {
		Seam::NetShare_Message_Box(ErrorText, 0, &Service_Pump, false); // 0xB77AD0; 0x5E2CD0
		return false;
	}
	if (Seam::NetShare_Message_Box(ErrorText, 4, &Service_Pump, false) != 6) {
		return true;
	}
	// The buffer is not cleared: when LoginResult changed to another code
	// during the question, the re-read's jump table default leaves the
	// stack's bytes as the page (quirk kept).
	char page[0x104];
	if constexpr (Fixes::Enabled) {
		// FIX WOLLoginErrorPageUnset: the executable opens its stack's
		// garbage as the page when LoginResult changed during the question,
		// which C++ cannot reproduce; this opens an empty page.
		page[0] = 0;
	}
	char const * format = nullptr;
	switch (static_cast<unsigned>(LoginResult)) { // re-read; 0x786FE8, index LoginResult - 0x80040072
	case 0x80040072u: format = "http://apiregister.westwood.com/support/banned_%d.html"; break;            // 0x84B500
	case 0x80040074u: format = "http://apiregister.westwood.com/support/disabled_%d.html"; break;          // 0x84B4C4
	case 0x80040075u: format = "http://apiregister.westwood.com/support/serialbanned_%d.html"; break;      // 0x84B484
	case 0x80040076u: format = "http://apiregister.westwood.com/support/serialdup_%d.html"; break;         // 0x84B448
	case 0x80040077u: format = "http://apiregister.westwood.com/support/serialunknown_%d.html"; break;     // 0x84B57C
	case 0x80040078u: format = "http://apiregister.westwood.com/support/skuserialmismatch_%d.html"; break; // 0x84B538
	default: break;
	}
	if (format != nullptr) {
		std::snprintf(page, sizeof(page), format, static_cast<int>(SKUByte)); // 0x7C8EF4; 0xB77E50
	}
	Launch_Browser(page, true); // 0x77DC90
	return true;
}
