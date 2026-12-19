// The chat sink's server, update, connection and channel list answers
// (CChatEventSink slots 3, 4, 6 and 8, declared in wol/eventsinks.h; wave
// 24w, WOL pass, fork S).

#include "platform/systemcall.h"
#include "wol/sinkservers.h"

#include "game/initialvalues.h"
#include "ipx/ipxaddressclass.h"
#include "lobby/lobby.h"
#include "platform/byteorder.h"
#include "platform/crashprobe.h"
#include "platform/dircopy.h"
#include "platform/module.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/winsock.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "runtime/crtrand.h"
#include "runtime/debuglog.h"
#include "runtime/fpu.h"
#include "runtime/randomizer.h"
#include "runtime/vectorclass.h"
#include "runtime/wstring.h"
#include "session/wol.h"
#include "session/sessionclass.h"
#include "text/stricmp.h"
#include "platform/wintimer.h"
#include "ui/dialogshims.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"
#include "ui/ui.h"
#include "winsock/firewallhelperclass.h"
#include "wol/eventsinks.h"
#include "wol/channellist.h"
#include "wol/channelusers.h"
#include "wol/dialogcontrols.h"
#include "wol/dictionaries.h"
#include "wol/flowinit.h"
#include "wol/gamestart.h"
#include "wol/ladders.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"
#include "wol/sinkcommon.h"
#include "wol/waitdialog.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <cstring>
#include <ctime>
#include <new>

int WOL::GameTypesKnown = 0;    // 0xB77EA4
int WOL::GameTypeIconSize = 14; // 0x84A1C0
int WOL::QuickLobbyColumn = 0;  // 0xB76C1C

namespace {

using namespace WOL;
using Sink::Format;

// strcpy into a record's character field. Modelling: the executable's copy
// runs on past the field for a longer text; here the bytes up to the end
// of the record (`room` from the field) are written as it writes them and
// the rest dropped.
void Copy_Text(char * field, std::size_t room, char const * text)
{
	std::size_t const length = std::strlen(text) + 1;
	std::memcpy(field, text, length < room ? length : room);
}

// A host and a port read from a server record's connection data
// ("<label>;<host>;<port>", a copy in a 128-byte buffer cut by strtok on
// ";"): the host strcpy'd into `host` when there is one, the port (atol)
// into `*port` when there is one more token. Inline in the executable.
void Read_Host(TServer const & server, char * host, int * port)
{
	char text[128];
	std::strcpy(text, server.conndata); // +0x64
	std::strtok(text, ";"); // 0x7C9CC2; 0x81C8FC
	if (char const * const name = std::strtok(nullptr, ";")) {
		std::strcpy(host, name);
	}
	if (char const * const number = std::strtok(nullptr, ";")) {
		*port = static_cast<int>(std::atol(number)); // 0x7C9B72
	}
}

// wcscpy (0x7CA489).
void Copy_Wide(WideChar * out, WideChar const * text)
{
	while ((*out++ = *text++) != 0) {
	}
}

} // namespace

// gamemd 0x7A41C0 CChatEventSink::OnServerList(HRESULT, Server *)
long WOL::CChatEventSink::OnServerList(int res, TServer * servers)
{
	int chatServers = 0; // the IRC records met
	int skuServers = 0;  // of them, those listing this product
	int gameres = 0;     // the GAM records met (two kept)
	CRT_srand(static_cast<unsigned>(std::time(nullptr))); // 0x7CA67F; 0x7CB49D
	if (res < 0) {
		Platform::Set_Event(Events[EventAbort]); // 0xB73684; SetEvent 0x7E1234
		Format(ErrorText, sizeof(ErrorText) / sizeof(ErrorText[0]), Wonline_Text("TXT_NO_SERV_LIST", 0x149B)); // 0xB77AD0; 0x7CA564
		return 0;
	}
	bool manglers = false; // the mangler list emptied for this answer
	for (TServer * server = servers; server != nullptr; server = server->next) { // +0x14
		char const * const label = server->connlabel; // +0x5F
		if (std::strcmp(label, "IRC") == 0) { // 0x84ABA0
			Servers.Insert(*server, Servers.Count); // inline (0x7AED40 when full)
			if (chatServers == 0) {
				ServerIndex = 0; // 0xB76468
				chatServers = 1;
				continue;
			}
			// The second and later: a server listing this product's number
			// (the low byte of the SKU) among the ","-separated numbers of
			// its name, before the first one holding a ':', is taken with
			// one chance in the count of such servers so far.
			char name[128];
			std::strcpy(name, server->name); // +0x18
			int number = -1;
			for (char * token = std::strtok(name, ","); token != nullptr; token = std::strtok(nullptr, ",")) { // 0x817F70
				number = static_cast<int>(std::atol(token)); // 0x7C9B72
				if (number == static_cast<int>(ProductSKU & 0xFF)) { // 0x84A234
					break;
				}
				if (std::strchr(token, ':') != nullptr) { // 0x7CAF30
					break;
				}
			}
			if (number == static_cast<int>(ProductSKU & 0xFF)) {
				++skuServers;
				int const draw = CRT_rand(); // 0x7CB4AA
				double const chance = FPU::Chop_Multiply(static_cast<double>(draw), 3.051850947599719e-05); // 0x7F7868
				double const share = FPU::Chop_Divide(1.0, static_cast<double>(skuServers)); // 0x7E1718
				if (chance <= share) {
					ServerIndex = chatServers;
				}
			}
			ServerIndex2 = ServerIndex; // 0xB779CC
			++chatServers;
		} else if (std::strcmp(label, "LAD") == 0) { // 0x84AB9C
			Read_Host(*server, LadderHost, &LadderPort); // 0xB761A8, 0xB77A90
		} else if (std::strcmp(label, "GAM") == 0 && gameres == 0) { // 0x84AB98
			ServerRecordA = *server; // 0xB75E58, 0x3E words
			Read_Host(ServerRecordA, GameresHost, &GameresPort); // 0xB77930, 0xB76184
			AltGameresHost[0] = 0; // 0xB77CE8
			AltGameresPort = 0;    // 0xB75F5C
			gameres = 1;
		} else if (std::strcmp(label, "GAM") == 0 && gameres == 1) {
			ServerRecordA = *server;
			Read_Host(ServerRecordA, AltGameresHost, &AltGameresPort);
			gameres = 2;
		} else if (std::strcmp(label, "WDT") == 0) { // 0x84AB94
			ServerRecordB = *server; // 0xB769C8
			Read_Host(ServerRecordB, WDTHost, &WDTPort); // 0xB73B34, 0xB76B0C
		} else if (Game_stricmp(label, "MGL") == 0) { // 0x7C8D20; 0x84AB90
			Debug::Log("MGL entry in server list\n"); // 0x84AB74
			if (!manglers) {
				ManglerCount = 0; // 0xB77E1C
				std::memset(ManglerHosts, 0, sizeof(ManglerHosts)); // 0xB73E44, 0x800 words
				std::memset(ManglerPorts, 0, sizeof(ManglerPorts)); // 0xB76338, 0x40 words
				manglers = true;
			}
			TServer * const copy = static_cast<TServer *>(::operator new(sizeof(TServer))); // 0x7C8E17, 0xF8
			std::memcpy(static_cast<void *>(copy), server, sizeof(TServer));
			char text[128];
			std::strcpy(text, copy->conndata);
			std::strtok(text, ";");
			if (char const * const host = std::strtok(nullptr, ";")) {
				int const index = ManglerCount;
				bool room = true;
				if constexpr (Fixes::Enabled) {
					// FIX ManglerListBound: the executable writes a 65th and
					// later mangler past ManglerHosts and ManglerPorts (into
					// the globals behind them); this drops them.
					room = index < 64;
				}
				if (room) {
					std::strcpy(ManglerHosts[index], host);
					if (char const * const number = std::strtok(nullptr, ";")) {
						ManglerPorts[index] = static_cast<int>(std::atol(number));
					}
					Debug::Log("Got mangler server from servserv - address is %s ; %d\n", ManglerHosts[index],
						ManglerPorts[index]); // 0x84AB3C
					++ManglerCount;
				}
			}
			::operator delete(static_cast<void *>(copy)); // 0x7C8B3D
		}
	}
	// The list's end: every server given the nick and password.
	for (int i = 0; i < Servers.Count; ++i) { // 0xB778D8
		TServer & server = Servers.Items[i];
		Copy_Text(server.login, sizeof(TServer) - offsetof(TServer, login), InitialValues::g_b73e40.PeekBuffer()); // +0xE4; 0xB73E40
		Copy_Text(server.password, sizeof(TServer) - offsetof(TServer, password), InitialValues::g_b7778c.PeekBuffer()); // +0xEE; 0xB7778C
	}
	Debug::Log("Got %d mangler servers\n", ManglerCount); // 0x84AB24
	CurrentMangler = ManglerCount > 1 ? Randomizer::Global.RandomRanged(0, ManglerCount - 1) : 0; // 0xB77E20; 0x886B88, 0x65C7E0
	Debug::Log("CurrentManglerServer = %d\n", CurrentMangler); // 0x84AB08
	WideChar const * const text = Wonline_Text("TXT_DETECTING_FIREWALL_SETTINGS", 0x1552); // 0x84AAE8
	if (void * const wait = UI::FindDialog(0xC4)) { // 0x775940
		Platform::Send_Dialog_Item_Message(wait, 0x5B2, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text)); // 0x7E1490
	}
	FirewallHelperClass::Instance.Detect_Once(); // 0xABFEC8; 0x5D8FD0
	Platform::Set_Event(Events[1]); // 0xB73688
	return 0;
}

// gamemd 0x7A4C10 CChatEventSink::OnUpdateList(HRESULT, Update *)
long WOL::CChatEventSink::OnUpdateList(int res, TUpdate * updates)
{
	if (res < 0 || updates == nullptr) {
		Platform::Set_Event(Events[EventAbort]); // 0xB73684
		return 0;
	}
	ChatHeld = 1; // 0xB77DCC
	int count = 0;
	for (TUpdate const * update = updates; update != nullptr; update = update->next) { // +0x0C
		++count;
	}
	Sink::Answered(0x10);
	if (NetShare::Message_Box(Wonline_Text("TXT_UPGRADEREQUIRED", 0x1580), 4, &Service_Pump, false) == 7) { // 0x84ABEC; 0x5E2CD0; IDNO
		Platform::Set_Event(Events[EventAbort]);
		return 0;
	}
	// Modelling: GetCurrentDirectoryA (0x7E118C, 0x100 characters) has no
	// stand-in; the host's working directory is read instead.
	char directory[260] = {};
	std::snprintf(directory, 0x100, "%s", std::filesystem::current_path().string().c_str());
	int number = 0;
	for (TUpdate * update = updates; update != nullptr; update = update->next) {
		char remote[260];
		char local[260];
		// Modelling: a longer text runs past the executable's 260-byte
		// stack buffers; here it is cut there.
		std::snprintf(remote, sizeof remote, "%s/%s", update->patchpath, update->patchfile); // 0x7C8EF4; 0x84ABE4; +0x51, +0x151
		std::snprintf(local, sizeof local, "%s\\%s", update->localpath, update->patchfile); // 0x840B78; +0x1D4
		Platform::Create_Directory(update->localpath); // 0x7E1108
		Download->DownloadFile(update->Server, update->login, update->password, remote, local,
			const_cast<char *>("SOFTWARE\\Westwood\\Yuri's Revenge")); // 0xAC1174, slot +0x0C; +0x10, +0x172, +0x193; 0x8313B0
		++number;
		WideChar text[200];
		Format(text, 200, Wonline_Text("TXT_DOWNLOADING_X_OF_Y", 0x1596), number, count); // 0x84ABCC
		WideWstring const shown(text); // 0x7B66D0
		SimpleWonlineDialogControl control; // 0x624110; vtable 0x7F7624
		void * const dialog = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xD3)),
			&Download_Proc, 0); // 0x622650; 0x78DA30
		void * const label = Platform::Get_Dialog_Item(dialog, 0x5C7); // 0x7E14A8
		Platform::Send_Message(label, 0x4B2, 0, reinterpret_cast<std::intptr_t>(shown.PeekBuffer())); // 0x7B7140; 0x7E14A4
		if (Run_Modal_Dialog(dialog, &Service_Pump, 0, true, true) == 2) { // 0x7759E0; 0x77D710
			Platform::Set_Event(Events[EventAbort]);
			Platform::Set_Current_Directory(directory); // 0x7E1148
			return 0;
		} // ~SimpleWonlineDialogControl 0x624130, ~WideWstring 0x7B6760
	}
	NetShare::Message_Box(Wonline_Text("TXT_GAME_RESTART", 0x15B6), 0, &Service_Pump, false); // 0x84ABB8
	Platform::Set_Event(Events[8]); // 0xB736A4
	Platform::Set_Current_Directory(directory);
	return 0;
}

// The patch download's dialog procedure (in the ledger since wave 25b).
// gamemd 0x78DA30 WOL::Download_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK WOL::Download_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (message == 0x110 && lParam != 0) { // WM_INITDIALOG: the init data's +4 (UI::BeginDialog)
		std::intptr_t const control = *reinterpret_cast<std::intptr_t const *>(lParam + 4);
		Platform::Set_Window_Long(dialog, 8, control); // 0x7E1470; DWL_USER
	}
	if (std::intptr_t const answer = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return answer;
	}
	switch (message) {
	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);             // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog); // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 0;
	case 0x14:  // WM_ERASEBKGND
	case 0x110: // WM_INITDIALOG
		return 1;
	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;
	case 0x111: // WM_COMMAND
		if ((wParam & 0xFFFF) != 2) { // IDCANCEL
			return 0;
		}
		Download->Abort(); // 0xAC1174, slot +0x10
		UI::CloseDialog(dialog, 2); // 0x7757E0
		return 1;
	case 0x5F4: // the download's end
		UI::CloseDialog(dialog, 1);
		return 1;
	case 0x5F5: // the download failed
		NetShare::Message_Box(Wonline_Text("TXT_DOWNLOAD_FAILED", 0x3959), 0, &Service_Pump, false); // 0x84BA04
		Download->Abort();
		UI::CloseDialog(dialog, 2);
		return 1;
	default:
		return 0;
	}
}

WOL::SnmpExtensionInitProc WOL::SnmpExtensionInit = nullptr;   // 0xB7792C
WOL::SnmpExtensionQueryProc WOL::SnmpExtensionQuery = nullptr; // 0xB76678
WOL::SnmpUtilMemAllocProc WOL::SnmpUtilMemAlloc = nullptr;     // 0xB778F0
WOL::SnmpUtilMemFreeProc WOL::SnmpUtilMemFree = nullptr;       // 0xB77AC0

// gamemd 0x795650 WOL::Find_Local_Address(IPXAddressClass *) (?)
bool WOL::Find_Local_Address(IPXAddressClass * address)
{
	DynamicVectorClass<tConnInfoStruct *> connections(0, nullptr); // 0x7AECD0, the vtable 0x7F78C4
	int port = 0;
	if (ServerIndex < 1 || ServerIndex >= Servers.Count) { // 0xB76468, 0xB778D8
		return false;
	}
	Debug::Log("Finding local address used to talk to the chat server\n"); // 0x84CA60; 0x4068E0
	// The server peeked again (an index out of range would be null).
	TServer const * server = nullptr;
	if (ServerIndex >= 0 && ServerIndex < Servers.Count) {
		server = &Servers.Items[ServerIndex]; // 0xB778E0, 0xF8 bytes each
	}
	char name[128] = {};
	// +0x68: conndata past "TCP:"; 0x80 characters may run on into login
	// (+0xE4).
	std::strncpy(name, server->conndata + 4, 0x80); // 0x7C91D0
	char * const semicolon = std::strchr(name, ';'); // 0x7CAF30
	if (semicolon == nullptr) {
		Debug::Log("Failed to parse server name\n"); // 0x84C730
		return false;
	}
	*semicolon = '\0';
	std::sscanf(semicolon + 1, "%d", &port); // 0x7CA530; 0x817F6C
	Debug::Log("Current chat server name is %s\n", name); // 0x84CA40
	Debug::Log("Chat server port is %d\n", port);         // 0x84CA28
	Debug::Log("About to call gethostbyname\n");          // 0x84CA08
	Platform::WinsockHost * const host = Platform::Winsock_GetHostByName(name); // 0x7C8980 (WSOCK32 52)
	if (host == nullptr) {
		Debug::Log("gethostbyname failed! Error code %d\n", Platform::Winsock_GetLastError()); // 0x830E28; 0x7C897A
		return false;
	}
	unsigned travelling = 0;
	std::memcpy(&travelling, host->Addresses[0], sizeof travelling); // +0x0C, the first address
	unsigned const hostAddress = Platform_SwapBytes32(travelling);   // ntohl 0x7C896E (WSOCK32 14)
	Debug::Log("Host address is %d.%d.%d.%d\n", hostAddress >> 24, (hostAddress >> 16) & 0xFF,
		(hostAddress >> 8) & 0xFF, hostAddress & 0xFF); // 0x84C9E8
	Debug::Log("About to load INETMIB1.DLL\n"); // 0x84C9CC
	void * const inetmib = Platform::Load_Library("inetmib1.dll"); // 0x7E1220; 0x84C9BC
	if (inetmib == nullptr) {
		Debug::Log("Failed to load INETMIB1.DLL\n"); // 0x84C99C
		return false;
	}
	Debug::Log("About to load SNMPAPI.DLL\n"); // 0x84C980
	void * const snmpapi = Platform::Load_Library("snmpapi.dll"); // 0x84C974
	if (snmpapi == nullptr) {
		Debug::Log("Failed to load SNMPAPI.DLL\n"); // 0x84C958
		Platform::Free_Library(inetmib); // 0x7E1224
		return false;
	}
	SnmpExtensionInit = reinterpret_cast<SnmpExtensionInitProc>(
		Platform::Get_Proc_Address(inetmib, "SnmpExtensionInit")); // 0x7E1250; 0x84C944
	SnmpExtensionQuery = reinterpret_cast<SnmpExtensionQueryProc>(
		Platform::Get_Proc_Address(inetmib, "SnmpExtensionQuery")); // 0x84C930
	SnmpUtilMemAlloc = reinterpret_cast<SnmpUtilMemAllocProc>(
		Platform::Get_Proc_Address(snmpapi, "SnmpUtilMemAlloc")); // 0x84C91C
	SnmpUtilMemFree = reinterpret_cast<SnmpUtilMemFreeProc>(
		Platform::Get_Proc_Address(snmpapi, "SnmpUtilMemFree")); // 0x84C90C
	if (SnmpExtensionInit == nullptr || SnmpExtensionQuery == nullptr || SnmpUtilMemAlloc == nullptr
		|| SnmpUtilMemFree == nullptr) {
		Debug::Log("Failed to get proc addresses for linked functions\n"); // 0x84C750
		Platform::Free_Library(snmpapi);
		Platform::Free_Library(inetmib);
		return false;
	}
	// Modelling: the executable asks for 8 and 0x18 bytes, the two records'
	// 32-bit sizes; the host's records are asked for at their own size.
	auto * const binds = static_cast<SnmpVarBindList *>(SnmpUtilMemAlloc(sizeof(SnmpVarBindList)));
	auto * const bind = static_cast<SnmpVarBind *>(SnmpUtilMemAlloc(sizeof(SnmpVarBind)));
	Debug::Log("About to init INETMIB1.DLL\n"); // 0x84C8F0
	void * trapEvent = nullptr;
	SnmpOid region;
	if (SnmpExtensionInit(Platform::Get_Tick_Count(), &trapEvent, &region) == 0) { // 0x7E1138
		Debug::Log("Failed to init the .dll\n"); // 0x84C8D4
		SnmpUtilMemFree(binds);
		SnmpUtilMemFree(bind);
		Platform::Free_Library(snmpapi);
		Platform::Free_Library(inetmib);
		return false;
	}
	unsigned ids[10] = {1, 3, 6, 1, 2, 1, 6, 13, 1, 1}; // tcpConnTable's tcpConnState
	auto * const copy = static_cast<unsigned *>(SnmpUtilMemAlloc(0x28));
	std::memcpy(copy, ids, 0x28);
	bind->NameLength = 10;
	bind->NameIds = ids; // the procedure's own numbers, not the copy
	binds->List = bind;
	binds->Length = 1;
	int lastColumn = 1;
	int row = 0;
	int errorStatus = 0;
	int errorIndex = 0;
	for (;;) {
		if (SnmpExtensionQuery(0xA1, binds, &errorStatus, &errorIndex) == 0) { // GETNEXT
			Debug::Log("SnmpExtensionQuery returned false\n"); // 0x84C8B0
			SnmpUtilMemFree(binds);
			SnmpUtilMemFree(bind);
			Platform::Free_Library(snmpapi);
			Platform::Free_Library(inetmib);
			return false;
		}
		if (bind->NameLength < 10) {
			break; // past the table
		}
		int const column = static_cast<int>(bind->NameIds[9]); // +0x24
		if (lastColumn != column) {
			row = 0;
			lastColumn = column;
		}
		if (column < 1 || column > 5) {
			continue;
		}
		if (column == 1) {
			// Modelling: the executable leaves the fields no column has set
			// as operator new gave them; zero here.
			auto * const connection = new (std::nothrow) tConnInfoStruct; // 0x7C8E17, 0x14 bytes
			if constexpr (Fixes::Enabled) {
				// FIX ConnInfoNotMade: the executable stores the state
				// through a connection operator new could not make (null:
				// a fault); this leaves the row out.
				if (connection == nullptr) {
					continue;
				}
			}
			connection->State = bind->Value.Number;
			connections.AddItem(connection); // in line; not kept (nor freed) when it cannot grow
			continue;
		}
		if constexpr (Fixes::Enabled) {
			// FIX ConnTableRowBound: the executable writes the row's
			// connection without a look at the count, past the vector's
			// end when a later column lists more rows than the first;
			// this drops the value.
			if (row >= connections.Count) {
				++row;
				continue;
			}
		}
		tConnInfoStruct * const connection = connections.Items[row++];
		switch (column) {
		case 2:
			std::memcpy(&connection->LocalAddress, bind->Value.Stream, 4);
			break;
		case 3:
			connection->LocalPort = static_cast<unsigned short>(bind->Value.Number);
			break;
		case 4:
			std::memcpy(&connection->RemoteAddress, bind->Value.Stream, 4);
			break;
		default:
			connection->RemotePort = static_cast<unsigned short>(bind->Value.Number);
			break;
		}
	}
	SnmpUtilMemFree(binds);
	SnmpUtilMemFree(bind);
	SnmpUtilMemFree(copy);
	Debug::Log("Got %d connections in list, parsing...\n", connections.Count); // 0x84C888
	bool found = false;
	if (connections.Count != 0) {
		do {
			tConnInfoStruct * const connection = connections.Items[0];
			unsigned const remote = Platform_SwapBytes32(connection->RemoteAddress); // ntohl
			if (!found && remote == hostAddress) {
				Debug::Log("Found connection with same remote address as server\n"); // 0x84C850
				if (port != 0 && port != connection->RemotePort) {
					Debug::Log("Connection has different port. Port is %d, looking for %d\n", connection->RemotePort,
						port); // 0x84C814
				} else {
					Debug::Log("Connection has same port\n"); // 0x84C7F8
					if (connection->State == 5) {
						Debug::Log("Connection is ESTABLISHED\n"); // 0x84C7DC
						// Modelling: the node's last two bytes are a stack
						// word the executable never writes; zero here.
						unsigned char node[6] = {};
						std::memcpy(node, &connection->LocalAddress, 4);
						address->Set(reinterpret_cast<unsigned char const *>(&errorIndex), node,
							connection->LocalPort); // 0x53ED20
						found = true;
					} else {
						Debug::Log("Connection is not ESTABLISHED - skipping\n"); // 0x84C7B0
					}
				}
			}
			delete connection; // 0x7C8B3D
			connections.RemoveItem(0); // in line
		} while (connections.Count != 0);
		if (found) {
			Debug::Log("Using address %s to talk to chat server\n", address->AsString(nullptr)); // 0x84C784; 0x53F0E0
		}
	}
	Platform::Free_Library(snmpapi);
	Platform::Free_Library(inetmib);
	return found;
}

// gamemd 0x7A5290 CChatEventSink::OnConnection(HRESULT, LPCSTR)
long WOL::CChatEventSink::OnConnection(int res, char * motd)
{
	LoginResult = res; // 0xB77DF8
	if (res < 0) {
		AwaitingConnection = true; // 0xB77DC0
	}
	char const * label = nullptr;
	int line = 0;
	switch (static_cast<unsigned>(res)) {
	case 0: {
		if (GameTypesKnown == 0) { // 0xB77EA4
			char * list = nullptr;
			Chat->GetGametypeList(&list); // 0xAC116C, slot +0x84
			char * const copy = static_cast<char *>(::operator new(std::strlen(list) + 0x20)); // 0x7C8E17
			std::strcpy(copy, list);
			std::strcat(copy, ",-1,0,18"); // 0x84AC20
			for (char * token = std::strtok(copy, ","); token != nullptr; token = std::strtok(nullptr, ",")) { // 0x817F70
				int const type = static_cast<int>(std::atol(token)); // 0x7C9B72
				// Modelling: the executable passes the stack's words on when
				// the chat object does not write them; zero here.
				unsigned char * bitmap = nullptr;
				int size = 0;
				char * name = nullptr;
				char * url = nullptr;
				Chat->GetGametypeInfo(static_cast<unsigned>(type), GameTypeIconSize, &bitmap, &size, &name, &url); // slot +0x5C; 0x84A1C0
				char file[64];
				std::sprintf(file, "gt%d.bmp", type); // 0x84AC14
				PCX::Instance.Load_Bitmap(file, bitmap, size, 2); // 0xAC4848; 0x6B9740
			}
			::operator delete(static_cast<void *>(copy)); // 0x7C8B3D
			GameTypesKnown = 1;
		}
		if (ResetFlag84A1B8) { // 0x84A1B8
			InitialValues::g_b73ae0 = motd; // 0xB73AE0; 0x7B48D0
		} else {
			InitialValues::g_b73ae0.ReleaseBuffer(); // 0x7B5340
		}
		void * const event = Events[2]; // 0xB7368C
		Channel = TChannel{};        // 0xB76B10, 0x43 words
		JoiningChannel = TChannel{}; // 0xB73BE8
		PumpHeld = false;            // 0xB77DC2
		ChannelJoinPending = 0;      // 0xB77DD0
		Platform::Set_Event(event);
		Find_Local_Address(&SessionClass::Instance.unknown_2988); // 0xA8DBC0; 0x795650
		return 0;
	}
	case 0x80040064u:
		label = "TXT_LOGIN_USED"; // 0x84AC90
		line = 0x1669;
		break;
	case 0x80040065u:
		label = "TXT_BADPASS"; // 0x84AC84
		line = 0x166E;
		break;
	case 0x80040072u:
		label = "TXT_BANNED"; // 0x84AC78
		line = 0x1673;
		break;
	case 0x80040074u:
		label = "TXT_DISABLED"; // 0x84AC68
		line = 0x1679;
		break;
	case 0x80040075u:
		label = "TXT_BANNED";
		line = 0x167E;
		break;
	case 0x80040076u:
		label = "TXT_SERIALDUP"; // 0x84AC44
		line = 0x1683;
		break;
	case 0x80040077u:
		label = "TXT_SERIALUNKNOWN"; // 0x84AC54
		line = 0x1688;
		break;
	case 0x80040078u:
		label = "TXT_SKUSERIALMISMATCH"; // 0x84AC2C
		line = 0x168D;
		break;
	default:
		label = "TXT_CANT_CONNECT"; // 0x84A5BC
		line = 0x1693;
		break;
	}
	Copy_Wide(ErrorText, Wonline_Text(label, line)); // 0xB77AD0; wcscpy 0x7CA489
	Platform::Set_Event(Events[EventAbort]); // 0xB73684
	return 0;
}

// gamemd 0x7AA870 CChatEventSink::OnChannelList(HRESULT, Channel *)
long WOL::CChatEventSink::OnChannelList(int res, TChannel * channels)
{
	Wstring name; // 0x7B4620
	int batchCount = 0;
	char batch[0x201] = {};
	List<TChannel> kept; // the pings of the games listed before
	if (ChatMuted) { // 0xB77DC1
		::operator delete(kept.Items); // 0x7C8B3D
		return 0;
	}
	int type = 0;
	if (res == 0x4013B) {
		type = 0x29; // the pings of the games listed
	} else {
		if (ChannelListRequests.Get(&type, 0)) { // 0xB76520; 0x7AEE90
			ChannelListRequests.Remove(0); // 0x7AEDD0
		}
		if (res < 0) {
			::operator delete(kept.Items);
			return 0;
		}
		if (type == 0) {
			LobbyChannels.Count = 0; // 0xB73E10
		} else {
			Debug::Log("clearing game list\n"); // 0x84B210
			TChannel copy{};
			for (int i = 0; i < Channels.Count; ++i) { // 0xB76AE0
				copy = Channels.Items[i]; // read only in range
				if (copy.latency != -1) {
					kept.Insert(copy, kept.Count); // 0x7AD790
				}
			}
			Channels.Count = 0;
		}
	}

	TChannel copy{};
	for (TChannel * channel = channels; channel != nullptr; channel = channel->next) { // +0x30
		if (channel->type == 0) {
			LobbyChannels.Insert(*channel, LobbyChannels.Count); // 0x7AD790
			continue;
		}
		if (res == 0x4013B) {
			if (channel->latency == -1) { // +0x28
				continue;
			}
			for (int i = 0; i < Channels.Count; ++i) {
				TChannel & listed = Channels.Items[i];
				if (std::strcmp(listed.name, channel->name) == 0) { // +0x34, inline
					Debug::Log("Setting ping %d for %s\n", channel->latency, channel->name); // 0x84B1F8
					listed.latency = channel->latency;
					break;
				}
			}
			continue;
		}
		Channels.Insert(*channel, Channels.Count); // 0x7AD790
		// The ping is restored into the channel handed in, after its copy
		// went into Channels (the executable's order).
		for (int i = 0; i < kept.Count; ++i) {
			copy = kept.Items[i];
			if (std::strcmp(copy.name, channel->name) == 0) {
				Debug::Log("restoring ping %d for channel %s\n", copy.latency, channel->name); // 0x84B1D4
				channel->latency = copy.latency;
				break;
			}
		}
		name.Set(channel->name); // 0x7B5A40
		name.ResizeToChar('\''); // 0x7B5E30
		name.ToLower();          // 0x7B5B30
		SessionClass const & session = SessionClass::Instance; // 0xA8B238
		if (session.GameMode == 4 && session.unknown_0C == 3) { // 0xA8B244
			Wstring item; // 0x7B4620
			bool known = false;
			for (int i = 0; i < TeamQueries.Count; ++i) { // 0xB777A0
				item = TeamQueries.Items[i]; // 0x7B4940
				if (item == name) { // 0x7B4780
					known = true;
					break;
				}
			}
			if (!known) {
				TeamQueries.Insert(name, 0); // in line
			}
		} // ~Wstring 0x7B46F0
		bool located = false;
		for (auto const * node = Locales.Table[Locales.KeyHash(name)]; node != nullptr; node = node->Next) { // 0xB76530, its hash 0xB76548
			if (node->Key == name) {
				located = true;
				break;
			}
		}
		if (!located) {
			Wstring item; // 0x7B4620
			bool known = false;
			for (int i = 0; i < LocaleQueries.Count; ++i) { // 0xB765F8
				item = LocaleQueries.Items[i];
				if (item == name) {
					known = true;
					break;
				}
			}
			if (!known) {
				LocaleQueries.Insert(name, 0); // in line
			}
		}
		Dictionary<Wstring, TLadder> * const ladders = ActiveLadders; // 0xB77E0C
		bool ranked = false;
		for (auto const * node = ladders->Table[ladders->KeyHash(name)]; node != nullptr; node = node->Next) { // +0x70
			if (node->Key == name) {
				ranked = true;
				break;
			}
		}
		if (ranked) {
			continue;
		}
		std::strcat(batch, static_cast<Wstring const &>(name).PeekBuffer()); // 0x7B5400
		std::strcat(batch, ":");               // 0x8318B8
		++batchCount;
		if (batchCount > 20) {
			NetUtil->RequestLadderList(LadderHost, LadderPort, batch, ProductSKU & 0xFFFF00, -1, 0, 0); // 0xAC1170, slot +0x14
			NetUtil->RequestHighscore(LadderHost, LadderPort, batch, ProductSKU & 0xFFFF00);           // slot +0x38
			batchCount = 0;
			std::memset(batch, 0, sizeof batch - 1); // 0x80 words
		}
	}
	if (batchCount != 0) {
		NetUtil->RequestLadderList(LadderHost, LadderPort, batch, ProductSKU & 0xFFFF00, -1, 0, 0);
		NetUtil->RequestHighscore(LadderHost, LadderPort, batch, ProductSKU & 0xFFFF00);
		std::memset(batch, 0, sizeof batch - 1);
	}

	Platform::Set_Event(Events[3]); // 0xB73690; SetEvent 0x7E1234
	if (Sink::Quick_Match_Mode()) {
		Debug::Log("Received channel list, user list is %d long\n", Users.Count); // 0x84B1A4; 0xB77900
	} else {
		if (void * const buddies = UI::FindDialog(0x116)) { // 0x775940
			Refresh_Buddy_List(buddies); // 0x79AF10
		}
		if (type == 0) {
			Refresh_Quick_Lobbies(); // 0x7806C0
			if (void * const lobby = UI::FindDialog(0x113)) {
				Platform::Timer_Kill(lobby, 0x55D); // KillTimer 0x7E148C
				Platform::Enable_Window(Platform::Get_Dialog_Item(lobby, 0x55D), 1); // 0x7E14A8; EnableWindow 0x7E14A0
			}
		} else {
			Refresh_Channel_List(); // 0x781480
		}
	}
	kept.Count = 0;
	::operator delete(kept.Items); // 0x7C8B3D
	return 0;
}

// gamemd 0x7806C0 WOL::Refresh_Quick_Lobbies() (?)
void WOL::Refresh_Quick_Lobbies()
{
	void * const dialog = UI::FindDialog(0x113); // 0x775940
	if (dialog == nullptr) {
		return;
	}
	void * const list = Platform::Get_Dialog_Item(dialog, 0x53D); // 0x7E14A8
	if (list == nullptr) {
		return;
	}
	Wstring topText; // 0x7B4620
	std::intptr_t const top = Platform::Send_Message(list, 0x18E, 0, 0); // LB_GETTOPINDEX; 0x7E14A4
	if (top != -1) {
		OwnerDraw::Get_List_Item_Text(list, static_cast<int>(top), &topText); // 0x623F00
	}
	Platform::Send_Message(list, 0x49D, 0, 1);
	UI::ClearListBox(list); // 0x623E00

	static constexpr char prefix[] = "Lob_41_"; // 0x84A214
	int const count = LobbyChannels.Count; // 0xB73E10
	// Modelling: the executable's copy of the row's lobby is not set before
	// its first read; here it starts zeroed.
	TChannel other{};
	for (int i = 0; i < count; ++i) {
		TChannel lobby{};
		if (i < LobbyChannels.Count) {
			lobby = LobbyChannels.Items[i];
		}
		if (std::strncmp(lobby.name, prefix, std::strlen(prefix)) != 0) { // 0x7CA610
			continue;
		}
		int const number = static_cast<int>(std::atol(lobby.name + std::strlen(prefix))); // 0x7C9B72
		bool const joined = std::strcmp(lobby.name, Channel.name) == 0; // 0xB76B44, inline
		int const group = number / 8;
		int const index = number % 8;
		WideChar text[80];
		if (group == 0) {
			Format(text, 80, Sink::W(u"%s  (%d)"), LobbyNames[index], lobby.currentUsers); // 0x84A670; 0xB73E1C
		} else {
			Format(text, 80, Sink::W(u"%s_%d  (%d)"), LobbyNames[index], group + 1, lobby.currentUsers); // 0x84A658
		}
		int const rows = static_cast<int>(Platform::Send_Message(list, 0x18B, 0, 0)); // LB_GETCOUNT
		int row = 0;
		for (; row < rows; ++row) {
			std::intptr_t const data = Platform::Send_Message(list, 0x199, static_cast<std::uintptr_t>(row), 0); // LB_GETITEMDATA
			if (data >= 0 && data < LobbyChannels.Count) {
				other = LobbyChannels.Items[data];
			}
			if (std::atol(other.name + std::strlen(prefix)) > number) {
				break;
			}
		}
		std::intptr_t const placed = Platform::Send_Message(list, 0x4C7, static_cast<std::uintptr_t>(row),
			reinterpret_cast<std::intptr_t>(lobby.name));
		Platform::Send_Message(list, 0x19A, static_cast<std::uintptr_t>(placed), i); // LB_SETITEMDATA

		alignas(NetShare::ListCell) unsigned char storage[sizeof(NetShare::ListCell)];
		NetShare::ListCell * const cell = OwnerDraw::Construct_List_Cell(storage); // 0x600630
		cell->Kind = 1;
		cell->Label.Set(text);            // 0x7B7600
		cell->Text.Set(Sink::W(u""));     // 0x887734
		std::uintptr_t const where = (static_cast<std::uintptr_t>(placed) & 0xFFFF) << 16
			| (static_cast<std::uintptr_t>(QuickLobbyColumn) & 0xFFFF); // 0xB76C1C
		Platform::Send_Message(list, 0x4A8, where, reinterpret_cast<std::intptr_t>(cell));
		if (joined) {
			Platform::Send_Message(list, 0x186, static_cast<std::uintptr_t>(placed), 0); // LB_SETCURSEL
		}
		cell->~ListCell(); // 0x7B6760 twice
	}
	std::intptr_t const found = Platform::Send_Message(list, 0x4C5, 0, reinterpret_cast<std::intptr_t>(topText.PeekBuffer())); // 0x7B5440
	if (found != -1) {
		Platform::Send_Message(list, 0x197, static_cast<std::uintptr_t>(found), 0); // LB_SETTOPINDEX
	}
	Platform::Send_Message(list, 0x49D, 0, 0);
	Platform::Invalidate_Rect(list, nullptr, 0); // InvalidateRect 0x7E149C
}
