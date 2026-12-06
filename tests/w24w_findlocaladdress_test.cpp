// The local address that talks to the chat server (WOL::
// Find_Local_Address, wave 24w, fork F): nothing for ServerIndex 0 or one
// past the list; a server with no ';' (no host looked up); the host not
// found; INETMIB1.DLL or SNMPAPI.DLL missing (the other let go); a
// function missing (both let go); the agent's init refusing (the records
// freed); the query refusing. Then a TCP connection table walked through
// a fake agent: GETNEXT from tcpConnState, the binding pointing at the
// procedure's own ten numbers, the columns 1 to 5 of three connections,
// the walk ending at the next object: the established connection to the
// server's address and port sets the address (protocol 2: the local
// address's four bytes, the local port); one to the right host but
// another port or not established is passed over; the server without a
// port takes the first established one to the host. Expected values by
// hand from the disassembly (/tmp/w24w_F_795650.s).
// VERIFIES 0x795650
#include "ipx/ipxaddressclass.h"
#include "platform/crashprobe.h"
#include "platform/module.h"
#include "platform/winsock.h"
#include "session/wol.h"
#include "wol/lists.h"
#include "wol/sinkservers.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

WOL::TServer Records[3];

void Set_Servers(char const * conndata, int index)
{
	for (WOL::TServer & record : Records) {
		record = WOL::TServer{};
	}
	std::strcpy(Records[2].conndata, conndata);
	WOL::Servers.Count = 3;
	WOL::Servers.Capacity = 3;
	WOL::Servers.Items = Records;
	WOL::ServerIndex = index;
}

// The host: 10.1.2.3 (as it travels).
unsigned char HostBytes[4] = {10, 1, 2, 3};
unsigned char * HostList[2] = {HostBytes, nullptr};
Platform::WinsockHost Host;
std::vector<std::string> Looked;
bool HostFound = true;

Platform::WinsockHost * On_Host(char const * name)
{
	Looked.emplace_back(name);
	if (!HostFound) {
		return nullptr;
	}
	Host.Addresses = HostList;
	return &Host;
}

char Inetmib;
char Snmpapi;
std::vector<std::string> Loads;
std::vector<void *> Frees;
bool LoadInetmib = true;
bool LoadSnmpapi = true;
std::string MissingProc;

void * On_Load(char const * name)
{
	Loads.emplace_back(name);
	if (std::strcmp(name, "inetmib1.dll") == 0) {
		return LoadInetmib ? &Inetmib : nullptr;
	}
	if (std::strcmp(name, "snmpapi.dll") == 0) {
		return LoadSnmpapi ? &Snmpapi : nullptr;
	}
	return nullptr;
}

int On_Free(void * module)
{
	Frees.push_back(module);
	return 1;
}

// The agent.
int Allocs = 0;
std::vector<unsigned> AllocSizes;
std::vector<void *> MemFrees;
int InitAnswer = 1;
unsigned InitUptime = 1;
int QueryAnswerFrom = 1000; // the query refuses from this call on
int Queries = 0;
std::vector<std::vector<unsigned>> FirstNames;

// The exports are __stdcall on 32-bit Windows (platform/systemcall.h),
// the stand-ins too.
void * OPENYR_SYSTEM_CALL Mem_Alloc(unsigned size)
{
	++Allocs;
	AllocSizes.push_back(size);
	return std::calloc(1, size);
}

void OPENYR_SYSTEM_CALL Mem_Free(void * memory)
{
	MemFrees.push_back(memory);
	std::free(memory);
}

int OPENYR_SYSTEM_CALL Extension_Init(unsigned uptime, void ** trap, WOL::SnmpOid * region)
{
	InitUptime = uptime;
	*trap = nullptr;
	region->Length = 0;
	return InitAnswer;
}

// The rows the table walk answers: column, then the value (an integer, or
// four address bytes).
struct Row
{
	unsigned Column;
	int Number;
	unsigned char Address[4];
};
std::vector<Row> Table;
unsigned NextIds[10];
unsigned EndIds[9] = {1, 3, 6, 1, 2, 1, 6, 14, 0};
unsigned char Stream[4];

int OPENYR_SYSTEM_CALL Extension_Query(unsigned char request, WOL::SnmpVarBindList * binds, int * status, int * index)
{
	WOL::SnmpVarBind & bind = binds->List[0];
	if (Queries == 0) {
		FirstNames.emplace_back(bind.NameIds, bind.NameIds + bind.NameLength);
		Check("query: GETNEXT, one binding", request == 0xA1 && binds->Length == 1);
	}
	if (Queries++ >= QueryAnswerFrom) {
		return 0;
	}
	*status = 0;
	*index = 0x04030201;
	std::size_t const at = static_cast<std::size_t>(Queries - 1);
	if (at >= Table.size()) {
		bind.NameLength = 9;
		bind.NameIds = EndIds;
		return 1;
	}
	unsigned const base[10] = {1, 3, 6, 1, 2, 1, 6, 13, 1, Table[at].Column};
	std::memcpy(NextIds, base, sizeof NextIds);
	bind.NameLength = 10;
	bind.NameIds = NextIds;
	if (Table[at].Column == 2 || Table[at].Column == 4) {
		std::memcpy(Stream, Table[at].Address, 4);
		bind.Type = 0x40;
		bind.Value.Stream = Stream;
	} else {
		bind.Type = 2;
		bind.Value.Number = Table[at].Number;
	}
	return 1;
}

void * On_Proc(void * module, char const * name)
{
	if (MissingProc == name) {
		return nullptr;
	}
	if (module == &Inetmib && std::strcmp(name, "SnmpExtensionInit") == 0) {
		return reinterpret_cast<void *>(&Extension_Init);
	}
	if (module == &Inetmib && std::strcmp(name, "SnmpExtensionQuery") == 0) {
		return reinterpret_cast<void *>(&Extension_Query);
	}
	if (module == &Snmpapi && std::strcmp(name, "SnmpUtilMemAlloc") == 0) {
		return reinterpret_cast<void *>(&Mem_Alloc);
	}
	if (module == &Snmpapi && std::strcmp(name, "SnmpUtilMemFree") == 0) {
		return reinterpret_cast<void *>(&Mem_Free);
	}
	return nullptr;
}

void Reset()
{
	Looked.clear();
	Loads.clear();
	Frees.clear();
	Allocs = 0;
	AllocSizes.clear();
	MemFrees.clear();
	Queries = 0;
	FirstNames.clear();
	HostFound = true;
	LoadInetmib = true;
	LoadSnmpapi = true;
	MissingProc.clear();
	InitAnswer = 1;
	QueryAnswerFrom = 1000;
	Table.clear();
}

bool Both_Freed()
{
	return Frees == std::vector<void *>{&Snmpapi, &Inetmib};
}

// The table: three connections, each column listing all three rows.
void Three_Connections(int state0, unsigned short remotePort0)
{
	Table = {
		{1, 2, {}}, {1, state0, {}}, {1, 5, {}},                 // tcpConnState
		{2, 0, {192, 168, 0, 9}}, {2, 0, {192, 168, 0, 7}}, {2, 0, {192, 168, 0, 8}}, // local address
		{3, 1100, {}}, {3, 1200, {}}, {3, 1300, {}},             // local port
		{4, 0, {10, 1, 2, 3}}, {4, 0, {10, 1, 2, 3}}, {4, 0, {10, 1, 2, 3}}, // remote address
		{5, 4005, {}}, {5, remotePort0, {}}, {5, 4005, {}},      // remote port
	};
}

} // namespace

int main()
{
	Platform::GetHostByNameHandler = &On_Host;
	Platform::LoadLibraryHandler = &On_Load;
	Platform::FreeLibraryHandler = &On_Free;
	Platform::GetProcAddressHandler = &On_Proc;
	int const savedProtocol = IPXAddressClass::Protocol;
	IPXAddressClass::Protocol = 2;

	IPXAddressClass address;
	Set_Servers("TCP:irc.westwood.com;4005", 0);
	Check("server 0: false", !WOL::Find_Local_Address(&address) && Looked.empty() && Loads.empty());
	WOL::ServerIndex = 3;
	Check("past the list: false", !WOL::Find_Local_Address(&address) && Looked.empty());

	Set_Servers("TCP:irc.westwood.com", 2);
	Check("no ';': false, no host looked up", !WOL::Find_Local_Address(&address) && Looked.empty());

	Set_Servers("TCP:irc.westwood.com;4005", 2);
	HostFound = false;
	Check("no host: false", !WOL::Find_Local_Address(&address)
		&& Looked == std::vector<std::string>{"irc.westwood.com"} && Loads.empty());
	Reset();
	LoadInetmib = false;
	Check("no INETMIB1.DLL: false", !WOL::Find_Local_Address(&address)
		&& Loads == std::vector<std::string>{"inetmib1.dll"} && Frees.empty());
	Reset();
	LoadSnmpapi = false;
	Check("no SNMPAPI.DLL: false, INETMIB1 let go", !WOL::Find_Local_Address(&address)
		&& Loads == std::vector<std::string>{"inetmib1.dll", "snmpapi.dll"}
		&& Frees == std::vector<void *>{&Inetmib});
	Reset();
	MissingProc = "SnmpUtilMemFree";
	Check("a function missing: false, both let go", !WOL::Find_Local_Address(&address) && Both_Freed()
		&& Allocs == 0 && WOL::SnmpUtilMemFree == nullptr && WOL::SnmpExtensionInit != nullptr);
	Reset();
	InitAnswer = 0;
	Check("init refused: false", !WOL::Find_Local_Address(&address) && Both_Freed());
	Check("init refused: the two records made and freed", Allocs == 2 && MemFrees.size() == 2
		&& Queries == 0);
	Reset();
	QueryAnswerFrom = 0;
	Check("query refused: false", !WOL::Find_Local_Address(&address) && Both_Freed());
	Check("query refused: three made (the copy of the numbers), two freed", Allocs == 3
		&& AllocSizes[2] == 0x28 && MemFrees.size() == 2);
	Check("query: from tcpConnState, the procedure's own numbers", FirstNames.size() == 1
		&& FirstNames[0] == std::vector<unsigned>{1, 3, 6, 1, 2, 1, 6, 13, 1, 1});

	// The walk: the second connection to 10.1.2.3:4005 is established.
	Reset();
	Three_Connections(5, 4005);
	Check("table: true", WOL::Find_Local_Address(&address));
	Check("table: the walk to its end", Queries == static_cast<int>(Table.size()) + 1 && Both_Freed());
	Check("table: the three records freed", Allocs == 3 && MemFrees.size() == 3);
	// The first connection (state 2) is passed over; the second is taken.
	unsigned char node[6] = {};
	unsigned short port = 0;
	address.Get(nullptr, node, &port);
	Check("table: the second connection's local address", node[0] == 192 && node[1] == 168 && node[2] == 0
		&& node[3] == 7 && node[4] == 0 && node[5] == 0);
	Check("table: its local port", port == 1200);

	// Another port on the second, not established on the first: the third.
	Reset();
	Three_Connections(5, 4006);
	Table[0].Number = 3;
	IPXAddressClass third;
	Check("other port: true", WOL::Find_Local_Address(&third));
	third.Get(nullptr, node, &port);
	Check("other port: the third connection", node[3] == 8 && port == 1300);

	// No port in the server: the first established one to the host.
	Reset();
	Set_Servers("TCP:irc.westwood.com;", 2);
	Three_Connections(5, 4006);
	Table[0].Number = 3;
	IPXAddressClass any;
	Check("no port: true", WOL::Find_Local_Address(&any));
	any.Get(nullptr, node, &port);
	Check("no port: the second connection, whatever its port", node[3] == 7 && port == 1200);

	// None established: false, the address untouched.
	Reset();
	Three_Connections(2, 4005);
	Table[2].Number = 2;
	IPXAddressClass none;
	unsigned char untouched[6] = {};
	none.Get(nullptr, untouched, &port);
	Check("none established: false", !WOL::Find_Local_Address(&none));
	none.Get(nullptr, node, &port);
	Check("none established: the address untouched", std::memcmp(node, untouched, 6) == 0 && Both_Freed());

	IPXAddressClass::Protocol = savedProtocol;
	WOL::Servers.Count = 0;
	WOL::Servers.Capacity = 0;
	WOL::Servers.Items = nullptr;
	WOL::ServerIndex = 0;
	Platform::GetHostByNameHandler = nullptr;
	Platform::LoadLibraryHandler = nullptr;
	Platform::FreeLibraryHandler = nullptr;
	Platform::GetProcAddressHandler = nullptr;
	if (failures == 0) {
		std::printf("w24w_findlocaladdress: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
