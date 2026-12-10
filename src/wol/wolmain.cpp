// The online code's main loop and its pieces (wol/wolmain.h), wave 23b
// (upper range, fork W1).

#include "wol/wolmain.h"

#include "file/cdfileclass.h"
#include "game/initialvalues.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "ipx/modemlobby.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/dictionary.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "scenario/previewclass.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "theme/themeclass.h"
#include "ui/dialogshims.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "ui/wolapioptions.h"
#include "ui/wwmouseclass.h"
#include "wol/buddylistscreen.h"
#include "wol/channellist.h"
#include "wol/channelusers.h"
#include "wol/chatfilter.h"
#include "wol/dialogcontrols.h"
#include "wol/dictionaries.h"
#include "wol/eventsinks.h"
#include "wol/flowcommon.h"
#include "wol/flowinit.h"
#include "wol/flowlogin.h"
#include "wol/ladders.h"
#include "wol/lists.h"
#include "wol/lobbyscreen.h"
#include "wol/login.h"
#include "wol/names.h"
#include "wol/quickmatchscreen.h"
#include "wol/sinkcommon.h"
#include "wol/waitdialog.h"
#include "wol/setupprocs.h"
#include "wol/wdtscreen.h"
#include "wol/wolscreens.h"

#include <cstddef>
#include <cstring>
#include <ctime>

int WOL::AllowPage = 0;  // 0xB76234
int WOL::AllowFind = 0;  // 0xB779F0
int WOL::LangFilter = 0; // 0xB779BC
int WOL::LobbyMusic = 0; // 0xB7690C
int WOL::ShowAll = 0;    // 0xB77784
int WOL::LoginKind = 0;  // 0xB73678

namespace {

char const ProfileFile[] = "wolinfoMD.ini"; // 0x849F8C

// A Wstring table emptied as the executable does it in line: each
// bucket's nodes freed (the key destroyed, operator delete), the bucket
// null, Count 0; then halved (Shrink_Table) while above its minimum
// (unsigned) unless KeepSize.
template<class V>
void Empty_Table(Dictionary<Wstring, V> & table)
{
	for (unsigned i = 0; i < table.TableSize; ++i) { // read each round
		typename Dictionary<Wstring, V>::Node * node = table.Table[i];
		while (node != nullptr) {
			typename Dictionary<Wstring, V>::Node * const next = node->Next;
			delete node;
			node = next;
		}
		table.Table[i] = nullptr;
	}
	table.Count = 0;
	while (static_cast<unsigned>(table.MinTableSize) < table.TableSize) {
		if (table.KeepSize) {
			break;
		}
		WOL::Shrink_Table(table); // 0x7AE460
	}
}

// One online object's sink unadvised (inline three times in 0x786080):
// its IConnectionPointContainer asked for, the point of `events` found
// (+0x10), Unadvise (+0x18) with `cookie`; the point and the container
// released when they were had; then the object released (+0x08).
template<class Object>
void Unadvise(Object * object, ClassID const & events, unsigned long cookie)
{
	WOL::ConnectionPointContainer * container = nullptr;
	WOL::ConnectionPoint * point = nullptr;
	if (static_cast<int>(object->QueryInterface(&WOL::IID_IConnectionPointContainer,
			reinterpret_cast<void **>(&container))) >= 0) { // a 32-bit HRESULT; 0x7F7CD0
		if (static_cast<int>(container->FindConnectionPoint(events, &point)) >= 0) {
			point->Unadvise(cookie);
		}
	}
	if (point != nullptr) {
		point->Release();
	}
	if (container != nullptr) {
		container->Release();
	}
	object->Release();
}

} // namespace

// gamemd 0x77DED0 WOL::Read_Options() (?)
void WOL::Read_Options()
{
	CCINIClass & ini = CCINIClass::INI_RA2MD; // 0x8870C0
	AllowPage = ini.ReadInteger("WOnline", "AllowPage", 1);       // 0x84A52C, 0x84A534
	AllowFind = ini.ReadInteger("WOnline", "AllowFind", 1);       // 0x84A520
	LangFilter = ini.ReadInteger("WOnline", "LangFilter", 1);     // 0x84A514
	LobbyMusic = ini.ReadInteger("WOnline", "LobMusic", 1);       // 0x84A508
	ShowAll = ini.ReadInteger("WOnline", "ShowAll", 1);           // 0x84A500
	DisplayAsian = ini.ReadInteger("WOnline", "DisplayAsian", 1); // 0x84A4F0
	DisplayLatin = ini.ReadInteger("WOnline", "DisplayLatin", 1); // 0x84A4E0
	DisplayBuddies = ini.ReadBool("WOnline", "DisplayBuddies", false); // 0x84A4D0
	DisplayClan = ini.ReadBool("WOnline", "DisplayClan", false);       // 0x84A4C4
	NetShare::ReadObserverMode(); // 0x5EE190 (a jump)
}

// gamemd 0x77E110 WOL::Apply_Options() (?)
void WOL::Apply_Options()
{
	if (Chat != nullptr) { // 0xAC116C
		Chat->SetLangFilter(LangFilter);       // +0x7C
		Chat->SetFindPage(AllowFind, AllowPage); // +0x68
	}
	NetShare::ShowObserverChoices(nullptr); // 0x5EE350
	ThemeClass & theme = ThemeClass::Instance; // 0xA83D10
	if (LobbyMusic == 0) {
		theme.Queue(-3); // 0x720B20
		return;
	}
	if (theme.IsPlaying()) { // 0x720FD0
		int current = theme.LastTheme; // 0xA83D14
		if (current == -1) {
			current = theme.QueuedTheme; // 0xA83D18
		}
		if (current != theme.FindIndex("INTRO")) { // 0x721210; 0x8263A8
			return;
		}
	}
	theme.Stop(false); // 0x720EA0
	theme.Queue(-2);
}

// gamemd 0x785EA0 WOL::Log_Out() (?)
void WOL::Log_Out()
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	AwaitingConnection = true; // 0xB77DC0
	if (session.GameMode == 4 && session.unknown_0C == 3) { // 0xA8B244
		Empty_Table(Teams); // 0xB76680
	}
	if (Chat == nullptr) { // 0xAC116C
		return;
	}
	for (void * const event : Events) { // 0xB73684
		Reset_Event(event); // 0x7E1178
	}
	Pump(); // 0x77F900
	if (Chat->RequestLogout() == 0) { // +0x34
		Show_Wait_Message(0x20, WideWstring(Wonline_Text("TXT_WOL_LOGGING_OUT", 0x2537)), false); // 0x84B3D8; 0x792BE0
		for (int others = 0; others < 5;) {
			unsigned result = Wait_Events(Events, 18, 100); // 0x7E113C
			while (result == 0x102) { // WAIT_TIMEOUT
				Pump();
				result = Wait_Events(Events, 18, 100);
			}
			// An answer past the events (a failed wait) counts as another
			// event.
			bool inEvents = true;
			if constexpr (Fixes::Enabled) {
				// FIX WOLLogOutWaitBound: for an answer past the events (a
				// failed wait) the executable resets the word it reads
				// outside the array (garbage C++ cannot reproduce); this
				// resets nothing then.
				inEvents = result < 18;
			}
			if (inEvents) {
				Reset_Event(Events[result]);
			}
			if (result == EventAbort || result == 9) { // the disconnection
				break;
			}
			++others;
		}
	}
	if (void * const dialog = UI::FindDialog(0x11E)) { // 0x775940
		UI::CloseDialog(dialog, 0); // 0x7757E0
	}
	Answer_Arrived(0x20); // inline in the executable (0x792EC0's code)
}

// gamemd 0x786080 WOL::Shut_Down() (?)
void WOL::Shut_Down()
{
	if (ModemLobby::Preview != nullptr) { // 0xAC1154
		delete ModemLobby::Preview; // 0x6406F0, operator delete
		ModemLobby::Preview = nullptr;
	}
	if (void * const dialog = UI::FindDialog(0x11E)) { // 0x775940
		UI::CloseDialog(dialog, 0); // 0x7757E0
	}
	if (!InternetStarted) { // 0xB77E75
		return;
	}
	NetShare::DeletePlaceholders(); // 0x5E8A20
	if (Chat != nullptr) { // 0xAC116C
		Unadvise(Chat, IID_IChatEvent, ChatCookie); // 0x7F7550; 0xB77E54
	}
	if (NetUtil != nullptr) { // 0xAC1170
		Unadvise(NetUtil, IID_INetUtilEvent, NetUtilCookie); // 0x7F7590; 0xB77E58
	}
	if (Download != nullptr) { // 0xAC1174
		Unadvise(Download, IID_IDownloadEvent, DownloadCookie); // 0x7F7570; 0xB77E5C
	}
	Chat = nullptr;
	NetUtil = nullptr;
	Download = nullptr;
	for (void * const event : Events) { // 0xB73684
		Platform::Close_Handle(event); // 0x7E11E0
	}
	Term_Sink_Module(&Module); // 0x7AC500; 0xB76488
	InternetStarted = false;
}

// gamemd 0x7AC500 WOL::Term_Sink_Module(SinkModule *) (?)
long WOL::Term_Sink_Module(SinkModule * module)
{
	if (module == nullptr) {
		return static_cast<long>(0x80070057u); // E_INVALIDARG
	}
	// The object map's entries as Init_Sink_Module reads them: a class id
	// pointer, the class's object (+0x10, released and zeroed) and its
	// termination (+0x20, or +0x18 in a module of size 100) called with
	// 0. Only a null map is ever given; an entry here is a triple.
	struct Unknown
	{
		virtual long OPENYR_SYSTEM_CALL QueryInterface(void const *, void **) = 0;
		virtual unsigned long OPENYR_SYSTEM_CALL AddRef() = 0;
		virtual unsigned long OPENYR_SYSTEM_CALL Release() = 0;
	protected:
		~Unknown() = default;
	};
	struct Entry
	{
		ClassID const * Class;
		Unknown * Object;
		void (*Terminate)(int);
	};
	for (Entry * entry = static_cast<Entry *>(const_cast<void *>(module->ObjectMap));
			entry != nullptr && entry->Class != nullptr; ++entry) {
		if (entry->Object != nullptr) {
			entry->Object->Release(); // +0x08
		}
		entry->Object = nullptr;
		entry->Terminate(0);
	}
	// DeleteCriticalSection (0x7E1264) of +0x1C, +0x34 and +0x4C: left
	// out, as their initialization is (no threads).
	// The termination list (+0x80, Words74[3]: nodes of the function, its
	// argument and the next node) and the module's heaps (+0x18 with the
	// byte +0x6C; HeapDestroy 0x7E11A4 of each of the +0x74 + 1 heaps at
	// +0x78, then of +0x18): nothing converted adds a termination or
	// makes a heap (Init_Sink_Module zeroes those words), so there is
	// nothing to call or destroy; 32-bit words cannot hold the host's
	// pointers in any case.
	return 0;
}

// gamemd 0x779830 WOL::Set_Ask_Auto_Login(bool) (?)
void WOL::Set_Ask_Auto_Login(bool ask)
{
	CDFileClass file(ProfileFile); // 0x47A9D0
	if (!file.BufferIOFileClass::Exists(false)) { // 0x431F10
		file.RawFileClass::CreateFile();                // 0x65D150
		file.BufferIOFileClass::Close();                // 0x4325C0
		file.OpenEx(ProfileFile, FileAccessMode::Read); // 0x47AF10
	}
	INIClass ini;
	if (file.BufferIOFileClass::Exists(false)) {
		// Not closed after the load. Quirk kept (as in
		// Set_Auto_Login_Persona): a file just made is still open for
		// reading, so the save writes through that handle and nothing
		// reaches the file.
		ini.Load(file, false);                   // 0x525A10
		ini.WriteBool("Ask", "AutoLogin", ask); // 0x529560; 0x84A11C, 0x84A120
		ini.Save(file);                          // 0x526420
	}
}

// gamemd 0x779940 WOL::Ask_Add_Match_Buddies() (?)
bool WOL::Ask_Add_Match_Buddies()
{
	CDFileClass file(ProfileFile); // 0x47A9D0
	if (!file.BufferIOFileClass::Exists(false)) { // 0x431F10
		return false;
	}
	INIClass ini;
	ini.Load(file, false);           // 0x525A10
	file.BufferIOFileClass::Close(); // 0x4325C0
	return ini.ReadBool("Ask", "AddMatchBuddies", true); // 0x5295F0; 0x84A11C, 0x84A12C
}

// Byte for byte Set_Ask_Auto_Login with the key 0x84A12C (converted in
// wave 24w from the disassembly, checked against the pseudocode and
// marked in wave 26, w26b13).
// gamemd 0x779A40 WOL::Set_Ask_Add_Match_Buddies(bool) (?)
void WOL::Set_Ask_Add_Match_Buddies(bool ask)
{
	CDFileClass file(ProfileFile); // 0x47A9D0
	if (!file.BufferIOFileClass::Exists(false)) { // 0x431F10
		file.RawFileClass::CreateFile();                // 0x65D150
		file.BufferIOFileClass::Close();                // 0x4325C0
		file.OpenEx(ProfileFile, FileAccessMode::Read); // 0x47AF10
	}
	INIClass ini;
	if (file.BufferIOFileClass::Exists(false)) {
		// Not closed after the load (quirk kept, as in Set_Ask_Auto_Login).
		ini.Load(file, false);                          // 0x525A10
		ini.WriteBool("Ask", "AddMatchBuddies", ask); // 0x529560; 0x84A11C, 0x84A12C
		ini.Save(file);                                 // 0x526420
	}
}

// gamemd 0x7A2970 WOL::Offer_Match_Buddy() (?)
void WOL::Offer_Match_Buddy()
{
	ChatMuted = false; // 0xB77DC1
	if (PumpHeld) { // 0xB77DC2
		return;
	}
	if (!Ask_Add_Match_Buddies()) { // 0x779940
		return;
	}
	if (!Can_Add_Buddy(InitialValues::g_b76ac4)) { // 0x79C520; 0xB76AC4: the opponent's name
		return;
	}
	SimpleWonlineDialogControl control; // 0x624110; vtable 0x7F7624
	UI::RunDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0x122)), &Match_Buddy_Proc, &control); // 0x6241F0; 0x7A29E0
} // ~SimpleWonlineDialogControl 0x624130

// gamemd 0x79AE00 WOL::Auto_Login_Query_Proc(void *, unsigned, std::uintptr_t, std::intptr_t) (?)
std::intptr_t WOL::Auto_Login_Query_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (message == 0x110 && lParam != 0) { // WM_INITDIALOG: the init data's +4 (UI::BeginDialog)
		std::intptr_t const control = *reinterpret_cast<std::intptr_t const *>(lParam + 4);
		Platform::Set_Window_Long(dialog, 8, control); // 0x7E1470; DWL_USER
	}
	if (std::intptr_t const answer = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return answer;
	}
	auto * const control = reinterpret_cast<OwnerDraw::DialogControl *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474
	switch (message) {
	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;
	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);             // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog); // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 1;
	case 0x14: // WM_ERASEBKGND
		return 1;
	case 0x111: // WM_COMMAND
		switch (wParam & 0xFFFF) {
		case 1: // IDOK
			Set_Auto_Login_Persona(InitialValues::g_b73e40); // 0x779C90; 0xB73E40
			control->End(dialog, 1); // slot 1
			return 0;
		case 2: // IDCANCEL
			Set_Ask_Auto_Login(!(Is_Dlg_Button_Checked(dialog, 0x6F9) == 1)); // 0x7E1410; 0x779830
			control->End(dialog, 2);
			return 0;
		default:
			return 0;
		}
	default:
		return 0;
	}
}

namespace {

// The match buddy dialog's OK (inline in 0x7A29E0): the opponent asked of
// the chat object as a buddy and, when he may still be added, kept in the
// three lists and looked for.
void Add_Match_Buddy()
{
	using namespace WOL;
	Wstring & opponent = InitialValues::g_b76ac4; // 0xB76AC4
	if (!Can_Add_Buddy(opponent)) { // 0x79C520
		return;
	}
	TUser user; // the 0x1B words zeroed
	std::strncpy(user.name, opponent.PeekBuffer(), 9); // 0x7C91D0; 0x7B5440
	Chat->RequestBuddyAdd(&user); // 0xAC116C, slot +0xE0
	if (Can_Add_Buddy(opponent)) {
		Wstring const copy(opponent); // 0x7B4690
		// Each an inline append; the grow is 0x7AF000's copy.
		Buddies.Insert(copy, Buddies.Count);             // 0xB73AA8
		BuddyFinds.Insert(copy, BuddyFinds.Count);       // 0xB76980
		LadderQueries.Insert(copy, LadderQueries.Count); // 0xB779B0
		bool ask = true;
		if (BuddyFindName.Length() != 0) { // 0xB73ACC; 0x7B54B0
			if (static_cast<unsigned>(static_cast<int>(std::time(nullptr)) - LastFindTime) < 5) { // 0x7CA67F; 0xB779D0; `jb`
				ask = false;
			} else {
				BuddyFindName.ReleaseBuffer(); // 0x7B5340
			}
		}
		if (ask && BuddyFinds.Count != 0) {
			if (BuddyFinds.Get(&BuddyFindName, 0)) { // 0x7ACE30
				BuddyFinds.Remove(0);                // 0x7ACD60
			}
			LastFindTime = static_cast<int>(std::time(nullptr)); // 0x7CA67F
			TUser asked; // the 0x1B words zeroed
			// Modelling: the executable's strcpy (inline) runs on past the
			// record for a name longer than the record has room for; here
			// the copy stops at the record's end.
			char const * const name = BuddyFindName.PeekBuffer(); // 0x7B5400
			std::size_t const room = sizeof(TUser) - offsetof(TUser, name);
			std::size_t const length = std::strlen(name) + 1;
			std::memcpy(reinterpret_cast<char *>(&asked) + offsetof(TUser, name), name, length < room ? length : room);
			Chat->RequestFind(&asked); // slot +0x60
		}
	} // 0x7B46F0
	Send_Ladder_Queries(); // 0x79D110
}

} // namespace

// Read from the disassembly in wave 24w; checked against the pseudocode
// and marked in wave 26.
// gamemd 0x7A29E0 WOL::Match_Buddy_Proc(void *, unsigned, std::uintptr_t, std::intptr_t) (?)
std::intptr_t WOL::Match_Buddy_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (message == 0x110 && lParam != 0) { // WM_INITDIALOG: the init data's +4 (UI::BeginDialog)
		std::intptr_t control = 0;
		std::memcpy(&control, reinterpret_cast<char const *>(lParam) + 4, sizeof control);
		Platform::Set_Window_Long(dialog, 8, control); // 0x7E1470; DWL_USER
	}
	if (std::intptr_t const answer = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return answer;
	}
	auto * const control = reinterpret_cast<OwnerDraw::DialogControl *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474
	switch (message) {
	case 0x14: // WM_ERASEBKGND
		return 1;
	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);                 // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog);     // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 1;
	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;
	case 0x497: {
		// 0xF0 bytes of stack. Modelling: swprintf (0x7CA564) is
		// unbounded there.
		WideChar text[0x78];
		Sink::Format(text, 0x78, Wonline_Text("WOL:AddBuddyQuery", 0x726B), // 0x84D694; 0x734E60
			InitialValues::g_b76ac4.PeekBuffer()); // 0x7B5400
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x71B), 0x4B2, 0, // 0x7E14A8; 0x7E14A4
			reinterpret_cast<std::intptr_t>(text));
		return 0;
	}
	case 0x111: // WM_COMMAND
		switch (wParam & 0xFFFF) {
		case 1: // IDOK
			Set_Ask_Add_Match_Buddies(!(Is_Dlg_Button_Checked(dialog, 0x6F9) == 1)); // 0x7E1410; 0x779A40
			Add_Match_Buddy();
			control->End(dialog, 1); // slot 1
			return 0;
		case 2: // IDCANCEL
			Set_Ask_Add_Match_Buddies(!(Is_Dlg_Button_Checked(dialog, 0x6F9) == 1));
			control->End(dialog, 2);
			return 0;
		default:
			return 0;
		}
	default:
		return 0;
	}
}

namespace {

// The log-in a screen needs (inline twice): none for the online menu (0)
// and the information screen (6), 2 for the tour (3), else 1.
int Login_Kind_For(int screen)
{
	if (screen == 0 || screen == 6) {
		return 0;
	}
	return (screen == 3) + 1;
}

} // namespace

// gamemd 0x77B2A0 WOL::Main(bool) (?)
int WOL::Main(bool resumed)
{
	SessionClass & session = SessionClass::Instance;
	while (WWMouseClass::Instance->GetRefCount() < 0) { // 0x887640, slot +0x28
		WWMouseClass::Instance->ShowCursor(); // slot +0x10
	}
	Reset_Channel_State(); // 0x799CD0
	ThemeClass & theme = ThemeClass::Instance; // 0xA83D10
	int const playing = theme.LastTheme != -1 ? theme.LastTheme : theme.QueuedTheme; // +0x04, +0x08
	if (playing == theme.FindIndex("INTRO")) { // 0x8263A8; 0x721210
		theme.Queue(-3); // 0x720B20
	}
	Read_Options(); // 0x77DED0
	bool const shuffle = theme.IsScoreShuffle; // 0xA83D22
	theme.IsScoreShuffle = true;
	Apply_Options(); // 0x77E110
	Wstring & nick = InitialValues::g_b73e40; // 0xB73E40
	if (nick.Length() == 0) { // 0x7B54B0
		nick = Auto_Login_Persona(); // 0x779B50; 0x7B4940; 0x7B46F0
		if (nick.Length() == 0) {
			WOLAPIOptions options; // both words zeroed
			options.Read();        // 0x5175F0
			if (options.IsBit1Clear()) { // 0x5176B0
				nick = Last_Valid_Persona(); // 0x779DD0
			}
		}
	}

	int answer = 0;
	bool done = false;
	for (;;) {
		int const kind = Login_Kind_For(session.unknown_0C); // 0xA8B244
		if (LoginKind == 0 && kind != 0) { // 0xB73678
			answer = Log_In(); // 0x787010
			if (answer == 0) {
				if (session.unknown_0C == 0) {
					session.GameMode = 0; // 0xA8B238
					Shut_Down();          // 0x786080
					theme.IsScoreShuffle = shuffle;
					Close_All_Dialogs();  // 0x799D10
					return answer;
				}
				session.unknown_0C = 0;
				session.unknown_10 = 0; // 0xA8B248
			} else if (answer == 1) {
				LoginKind = kind;
			} else {
				session.GameMode = 0;
				session.unknown_0C = 0;
				session.unknown_10 = 0;
				Shut_Down();
				theme.IsScoreShuffle = shuffle;
				Close_All_Dialogs();
				return answer;
			}
		}
		Apply_Options(); // 0x77E110

		switch (session.unknown_0C) {
		case 0:
			resumed = false;
			answer = Run_Online_Menu() ? 1 : 0; // 0x798DE0
			done = answer != 1;
			break;

		case 1:
		case 2:
			if (resumed) {
				Offer_Match_Buddy(); // 0x7A2970
				session.unknown_0C = 0;
				break;
			}
			answer = Quick_Match_Screen(); // 0x79FC40
			resumed = false;
			if (answer == 0) {
				session.unknown_0C = 0;
			} else {
				done = true;
			}
			break;

		case 3:
			if (resumed) {
				Offer_Match_Buddy();
			}
			answer = WDT_Screen(resumed) ? 1 : 0; // 0x7AFB90
			resumed = false;
			if (answer == 0) {
				session.unknown_0C = 0;
			} else {
				done = true;
			}
			break;

		case 4:
			answer = Chat_Lobby_Screen(nullptr, resumed); // 0x787770
			resumed = false;
			if (answer != 0) {
				done = true;
			} else if (session.unknown_0C == 4) {
				session.unknown_0C = 0;
			}
			break;

		case 5: {
			answer = Buddy_List_Screen(); // 0x79F140 (CL holds `resumed`, not read)
			int const back = session.unknown_10;
			resumed = false;
			if (answer != 0) {
				done = true;
			} else if (session.unknown_0C == 5) {
				session.unknown_10 = 0;
				session.unknown_0C = back;
			}
			break;
		}

		case 6:
			answer = Run_Information(); // 0x799D30
			resumed = false;
			if (answer == -2 || answer == -1) {
				session.GameMode = 0;
				session.unknown_0C = 0;
				session.unknown_10 = 0;
				Shut_Down();
				theme.IsScoreShuffle = shuffle;
				Close_All_Dialogs();
				return answer;
			}
			if (answer == 0) {
				session.unknown_0C = 0;
			}
			break;

		default: // another screen: the loop again as it is
			break;
		}

		if (answer != 1 && LoginKind != 0) {
			if (LoginKind != Login_Kind_For(session.unknown_0C) || done) {
				Log_Out(); // 0x785EA0
				LoginKind = 0;
			}
		}
		if (done) {
			if (answer == 1) {
				Close_All_Dialogs();
				return answer;
			}
			Shut_Down();
			session.GameMode = 0;
			theme.IsScoreShuffle = shuffle;
			session.unknown_0C = 0;
			session.unknown_10 = 0;
			Close_All_Dialogs();
			return 0;
		}
	}
}
