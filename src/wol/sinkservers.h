#pragma once

// What the chat sink's server, update, connection and channel list answers
// (wol/sinkservers.cpp, wave 24w, fork S) bring with them.
#include <cstdint>

#include "platform/systemcall.h"

class IPXAddressClass;

// (?) One connection of the TCP connection table INETMIB1.DLL lists, as
// Find_Local_Address keeps it (0x14 bytes, made by operator new; the name
// is the executable's own, from its vector's type). Fields named by
// behavior after the table's columns.
struct tConnInfoStruct
{
	int State = 0;                 // +0x00 tcpConnState (5: established)
	unsigned LocalAddress = 0;     // +0x04 tcpConnLocalAddress, as it travels
	unsigned short LocalPort = 0;  // +0x08 tcpConnLocalPort
	unsigned RemoteAddress = 0;    // +0x0C tcpConnRemAddress, as it travels
	unsigned short RemotePort = 0; // +0x10 tcpConnRemPort
};

namespace WOL {

// (?) Whether the game types' pictures were read (0xB77EA4; the chat
// sink's OnConnection sets it after the first login) and the icon size it
// asks the chat object for (the int 14 at 0x84A1C0). Named by behavior.
extern int GameTypesKnown;   // 0xB77EA4
extern int GameTypeIconSize; // 0x84A1C0

// (?) The patch download's dialog procedure (dialog 0xD3, begun by the
// chat sink's OnUpdateList; not in the ledger: converted without a
// marker). WM_INITDIALOG with init data: the data's +4 kept in the
// window's DWL_USER word. Then StandardWndProc, its answer when not 0.
// WM_INITDIALOG and WM_ERASEBKGND 1; WM_PAINT: the dialog painted, a fade
// run, validated, 0; WM_DRAWITEM drawn, 1; WM_COMMAND with IDCANCEL (2):
// the download aborted (Download slot +0x10) and the dialog closed with 2,
// 1; message 0x5F4 (the download's end): closed with 1, 1; message 0x5F5
// (its failure): TXT_DOWNLOAD_FAILED in NetShare's box (kind 0, the
// online pump), the download aborted, closed with 2, 1. Anything else 0.
// Named by behavior.
std::intptr_t OPENYR_CALLBACK Download_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// The SNMP API's records as Find_Local_Address hands them to INETMIB1.DLL's
// extension agent (snmp.h, packed to 4; the executable's 32-bit offsets
// noted). Not game types: what the agent reads and writes.
struct SnmpVarBind
{
	unsigned NameLength;   // +0x00 name.idLength
	unsigned * NameIds;    // +0x04 name.ids
	unsigned char Type;    // +0x08 value.asnType
	union {
		int Number;              // an integer's value
		unsigned char * Stream;  // an address's (octet string's) bytes
	} Value;               // +0x0C value.asnValue
	unsigned StreamLength; // +0x10
	int StreamDynamic;     // +0x14
};

struct SnmpVarBindList
{
	SnmpVarBind * List; // +0x00
	unsigned Length;    // +0x04
};

struct SnmpOid
{
	unsigned Length = 0;      // +0x00 idLength
	unsigned * Ids = nullptr; // +0x04 ids
};

// The exports as GetProcAddress gives them (__stdcall on 32-bit Windows:
// platform/systemcall.h).
using SnmpExtensionInitProc = int (OPENYR_SYSTEM_CALL *)(unsigned uptime, void ** trapEvent, SnmpOid * region);
using SnmpExtensionQueryProc = int (OPENYR_SYSTEM_CALL *)(unsigned char request, SnmpVarBindList * binds,
	int * errorStatus, int * errorIndex);
using SnmpUtilMemAllocProc = void * (OPENYR_SYSTEM_CALL *)(unsigned size);
using SnmpUtilMemFreeProc = void (OPENYR_SYSTEM_CALL *)(void * memory);

// (?) The four functions Find_Local_Address looks up (GetProcAddress of
// INETMIB1.DLL's SnmpExtensionInit and SnmpExtensionQuery, SNMPAPI.DLL's
// SnmpUtilMemAlloc and SnmpUtilMemFree), kept after it as they were last
// looked up. Named after the exports.
extern SnmpExtensionInitProc SnmpExtensionInit;   // 0xB7792C
extern SnmpExtensionQueryProc SnmpExtensionQuery; // 0xB76678
extern SnmpUtilMemAllocProc SnmpUtilMemAlloc;     // 0xB778F0
extern SnmpUtilMemFreeProc SnmpUtilMemFree;       // 0xB77AC0

// (?) The local address that talks to the chat server looked for (0x795650,
// 1,642 bytes, a __thiscall on `address`, SessionClass::unknown_2988):
// whether one was found. Nothing (false) unless ServerIndex is a server
// past the first (1 to Servers.Count - 1). The server's conndata past its
// first four characters ("TCP:") copied (strncpy, 0x80 characters, into
// a zeroed buffer of 128) and cut at its ';' (none: false) into the host
// and the port after it (sscanf "%d"; 0 when there is none). The host
// resolved (gethostbyname; none: false), its first address kept in host
// order (ntohl). INETMIB1.DLL then SNMPAPI.DLL loaded (one missing:
// false, the other let go), the four functions looked up (one missing:
// false, both let go), a variable binding list of one (SnmpUtilMemAlloc)
// for the OID 1.3.6.1.2.1.6.13.1.1 (tcpConnState, the TCP connection
// table's first column; the binding points at the procedure's own copy of
// the ten numbers, a second copy made with SnmpUtilMemAlloc goes unused)
// and SnmpExtensionInit(GetTickCount(), ...) (0: false, the two records
// freed, both modules let go). Then SnmpExtensionQuery GETNEXT (0xA1)
// until the binding's OID is shorter than ten numbers: a false answer
// frees the two records (not the copy) and lets the modules go (false).
// The tenth number is the column: when it changes the row goes back to
// the first. Column 1 (the state) makes a connection (tConnInfoStruct,
// operator new) added to a DynamicVectorClass (growth 10; not kept when
// the vector cannot grow), columns 2 to 5 fill the local address (the
// first four bytes of the value's stream), the local port (the value's
// low word), the remote address and the remote port of the row's
// connection, the row moved on. The walk's end frees the two records and
// the copy, then each connection from the first is looked at and freed:
// before one is found, a connection whose remote address (ntohl) is the
// host's and whose remote port is the server's (or the server has no
// port) and whose state is 5 (ESTABLISHED) sets `address` (Set: the
// network number the bytes of the query's last error index, the node the
// connection's local address and two bytes of the stack, the local port)
// and is the one found. Its text (AsString) logged, both modules let go,
// the vector's storage freed. Named after the executable's log text
// ("Finding local address used to talk to the chat server").
bool Find_Local_Address(IPXAddressClass * address);

// (?) The column the quick lobby list (dialog 0x113's list 0x53D) puts
// its cells in (0xB76C1C, a word of .bss; Lobby_Proc's start message sets
// it to 2). Named by behavior.
extern int QuickLobbyColumn; // 0xB76C1C

// (?) The quick lobby list (control 0x53D of dialog 0x113, when both are
// up) filled again from LobbyChannels: the top row's text kept (message
// 0x18E, Get_List_Item_Text), drawing stopped (0x49D with 1), the list
// emptied; each lobby named "Lob_41_<n>" (strncmp) put in before the
// first row whose lobby (its item data, a LobbyChannels index; the copy
// read only in range) has a higher number, as its narrow name (0x4C7),
// the data its index, a cell (kind 1) of LobbyNames[n % 8], "_<n / 8 + 1>"
// past the first eight, and its user count ("%s  (%d)" or "%s_%d  (%d)")
// in QuickLobbyColumn; the row of the lobby joined (Channel, by name)
// selected (0x186). Then the kept top row found again (0x4C5) and made the
// top (0x197), drawing on (0x49D with 0) and the list invalidated. Named
// by behavior.
void Refresh_Quick_Lobbies();

} // namespace WOL
