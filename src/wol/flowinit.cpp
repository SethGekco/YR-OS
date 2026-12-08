// The online code's start (wol/flowinit.h), wave 23w (WOL pass, fork C1).

#include "wol/flowinit.h"

#include "game/initialvalues.h"
#include "lobby/lobby.h"
#include "platform/com.h"
#include "platform/registry.h"
#include "rules/inicrc.h"
#include "session/playerprofile.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/netshare.h"
#include "winsock/firewallhelperclass.h"
#include "wol/channellist.h"
#include "wol/channelusers.h"
#include "wol/dictionaries.h"
#include "wol/eventsinks.h"
#include "wol/flowlogin.h"
#include "wol/ladders.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"
#include "wol/matchrequest.h"
#include "wol/shell.h"
#include "wol/sinkjoin.h"

#include <cstring>
#include <ctime>

WOL::SinkModule WOL::Module;                       // 0xB76488
WOL::SinkModule * WOL::ModulePointer = nullptr;    // 0xA8F7F0
WOL::ChatEventSinkObject * WOL::ChatSink = nullptr;         // 0xB778F8
WOL::NetUtilEventSinkObject * WOL::NetUtilSink = nullptr;   // 0xB736EC
WOL::DownloadEventSinkObject * WOL::DownloadSink = nullptr; // 0xB75F68
unsigned long WOL::ChatCookie = 0;     // 0xB77E54
unsigned long WOL::NetUtilCookie = 0;  // 0xB77E58
unsigned long WOL::DownloadCookie = 0; // 0xB77E5C
// gamemd 0x77BC10 WOL::QuickLadders initializer (?)
// gamemd 0x77BCB0 WOL::QuickLadders exit routine (?)
Dictionary<Wstring, WOL::TLadder> WOL::QuickLadders(0x80, &NetShare::HashName); // 0xB73AF8
unsigned WOL::GameSKU = 0;        // 0xB779C8
unsigned WOL::GameSKUCopy = 0;    // 0xB736F0
WOL::TServer WOL::ServerRecordA;  // 0xB75E58
WOL::TServer WOL::ServerRecordB;  // 0xB769C8
int WOL::ResetSlots[8] = {};      // 0xB736CC
char WOL::ResetBytes[41] = {};    // 0xB77A94
int WOL::ResetWordB77DE0 = 0;     // 0xB77DE0
bool WOL::ResetFlag84A1B8 = true; // 0x84A1B8 (1 in the image)
int WOL::ResetWord84A1BC = -1;    // 0x84A1BC (-1 in the image)
int WOL::ResetWordB77DB8 = 0;     // 0xB77DB8
int WOL::ResetWordB77DBC = 0;     // 0xB77DBC
int WOL::ResetWordB76E38 = 0;     // 0xB76E38
bool WOL::InternetStarted = false; // 0xB77E75

namespace {

char const WonlineFile[] = "D:\\ra2mdpost\\wonline.cpp"; // 0x84A430

int Clock()
{
	return static_cast<int>(std::time(nullptr)); // 0x7CA67F
}

// A table emptied in line (the executable's copy for each table in
// 0x780110): each bucket's nodes freed (their deleting destructor: the
// key's destructor and operator delete; 0x7AD2F0 for the ladder nodes,
// 0x7AD350 for the channel nodes, in line for the int nodes), the bucket
// null, Count 0; then while TableSize is above MinTableSize (unsigned)
// the out-of-line Shrink_Table, unless KeepSize is set.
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
		WOL::Shrink_Table(table); // 0x7AE460 / 0x7ADF70 / 0x7AEC00
	}
}

// The message box of a start failure: kind 0, no service.
int Fail(char const * label, int line)
{
	NetShare::Message_Box(StringTable::LoadString(label, nullptr, WonlineFile, line), 0, nullptr, false); // 0x5E2CD0
	return -2;
}

// One of the start's objects connected: its connection point container
// asked for (QueryInterface, IID_IConnectionPointContainer), the point of
// `events` found (+0x10), Advise (+0x14) with `sink`; the point and the
// container released (in line for the chat object; through 0x7AC680 and
// 0x7AC670 for the net-util object). The first failure, else Advise's.
template<class Object>
long Connect(Object * object, void * sink, ClassID const & events, unsigned long * cookie)
{
	WOL::ConnectionPointContainer * container = nullptr;
	WOL::ConnectionPoint * point = nullptr;
	long result = object->QueryInterface(&WOL::IID_IConnectionPointContainer, reinterpret_cast<void **>(&container));
	if (static_cast<int>(result) >= 0) { // a 32-bit HRESULT
		result = container->FindConnectionPoint(events, &point);
		if (static_cast<int>(result) >= 0) { // a 32-bit HRESULT
			result = point->Advise(sink, cookie);
		}
	}
	WOL::Release_Pointer(&point);
	WOL::Release_Pointer(&container);
	return result;
}

} // namespace

// gamemd 0x7A2F30 WOL::Init_Sink_Module(SinkModule *, void const *, void *) (?)
long WOL::Init_Sink_Module(SinkModule * module, void const * map, void * instance)
{
	if (module == nullptr) {
		return 0;
	}
	module->ObjectMap = map;
	module->ResourceInstance = instance;
	module->TypeLibInstance = instance;
	module->Instance = instance;
	module->LockCount = 0; // the sinks' lock count, SinkModuleLocks
	module->Word18 = 0;
	// InitializeCriticalSection (0x7E1260) of +0x1C, +0x34 and +0x4C:
	// left out, no threads.
	module->Word68 = 0;
	module->Byte6C = 1;
	module->Words74[0] = 0;
	module->Words74[2] = 0;
	module->Words74[1] = 0;
	module->Words74[3] = 0;
	// The object map's entries: a class id pointer, then (at +0x20, or
	// +0x18 in a module of size 100) the class's initialization called
	// with 1. Only a null map is ever given; an entry here is a pair.
	struct Entry
	{
		ClassID const * Class;
		void (*Initialize)(int);
	};
	for (Entry const * entry = static_cast<Entry const *>(map); entry != nullptr && entry->Class != nullptr; ++entry) {
		entry->Initialize(1);
	}
	return 0; // the executable leaves EAX as the last call left it; its caller ignores it
}

// gamemd 0x7A2EA0 WOL::Advise_Sink(void *, void *, ClassID const &, unsigned long *) (?)
long WOL::Advise_Sink(void * object, void * sink, ClassID const & interfaceId, unsigned long * cookie)
{
	ConnectionPointContainer * container = nullptr;
	ConnectionPoint * point = nullptr;
	long result = static_cast<IDownload *>(object)->QueryInterface(&IID_IConnectionPointContainer,
		reinterpret_cast<void **>(&container)); // slot 0; 0x7F7CD0
	if (static_cast<int>(result) >= 0) { // a 32-bit HRESULT
		result = container->FindConnectionPoint(interfaceId, &point); // +0x10
		if (static_cast<int>(result) >= 0) { // a 32-bit HRESULT
			result = point->Advise(sink, cookie); // +0x14
		}
	}
	if (point != nullptr) {
		point->Release(); // +0x08
	}
	if (container != nullptr) {
		container->Release();
	}
	return result;
}

// gamemd 0x7AC680 WOL::Release_Pointer(ConnectionPoint **) (?)
void WOL::Release_Pointer(ConnectionPoint ** pointer)
{
	if (*pointer != nullptr) {
		(*pointer)->Release(); // +0x08
	}
}

// gamemd 0x7AC670 WOL::Release_Pointer(ConnectionPointContainer **) (?)
void WOL::Release_Pointer(ConnectionPointContainer ** pointer)
{
	if (*pointer != nullptr) {
		(*pointer)->Release(); // +0x08
	}
}

// gamemd 0x780110 WOL::Reset_State() (?)
void WOL::Reset_State()
{
	{
		RefCountPtr profile;
		PlayerProfile::Default(profile); // 0x778710
		HeldProfile.Assign(profile.Pointer); // 0xB75E48; 0x65D480
	} // 0x65D460
	LobbyChannels.Count = 0; // 0xB73E10
	Channels.Count = 0;      // 0xB76AE0
	Users.Count = 0;         // 0xB77900
	TeamQueries.Clear();     // 0xB777A0, in line
	Empty_Table(Teams);      // 0xB76680
	LocaleQueries.Clear();   // 0xB765F8, in line
	Empty_Table(Locales);    // 0xB76530
	NextWDTStateTime = Clock() + 86400; // 0xB7646C
	LastLocaleQueryTime = 0; // 0xB7617C
	LastTeamQueryTime = 0;   // 0xB76180
	Empty_Table(TournamentLadders); // 0xB768C0
	Empty_Table(QuickLadders);      // 0xB73AF8
	Empty_Table(BuddyChannels);     // 0xB76608
	Buddies.Clear();          // 0xB73AA8; 0x7ACD30
	BuddyFinds.Clear();       // 0xB76980; 0x7ACD30
	Clear_Table(BuddyStates); // 0xB76990; 0x7ACE60
	if (SessionClass::Instance.GameMode == 4 && SessionClass::Instance.unknown_0C == 3) { // 0xA8B238, 0xA8B244
		ActiveLadders = &QuickLadders; // 0xB77E0C
		GameSKU = 0x2300;              // 0xB779C8
	} else {
		ActiveLadders = &Ladders; // 0xB77D80
		GameSKU = ProductSKU;     // 0x84A234
	}
	GameSKUCopy = GameSKU; // 0xB736F0
	Channel = TChannel();        // 0xB76B10, 0x43 words
	JoiningChannel = TChannel(); // 0xB73BE8
	ServerRecordA = TServer();   // 0xB75E58, 0x3E words
	ServerRecordB = TServer();   // 0xB769C8
	ErrorText[0] = 0;   // 0xB77AD0
	MatchResult = 0;    // 0xB77E14
	MatchState = 1;     // 0xB73A20
	MatchTimeout = -1;  // 0xB77D70
	MatchStateTime = Clock(); // 0xB77A88
	ServerIndex = 0;    // 0xB76468
	ServerIndex2 = 0;   // 0xB779CC
	HostingGame = 0;    // 0xB77E4C
	AwaitedAnswers = 0; // 0xB77DC8
	GameStartSent = false;      // 0xB77DEC
	AwaitingConnection = false; // 0xB77DC0
	ResetFlag84A1B8 = true;     // 0x84A1B8
	InitialValues::g_b73ae0.ReleaseBuffer(); // 0xB73AE0; 0x7B5340
	for (void *& event : Events) { // 0xB73684
		event = nullptr;
	}
	ChatMuted = false; // 0xB77DC1
	PumpHeld = false;  // 0xB77DC2
	ResetWord84A1BC = -1; // 0x84A1BC
	ChatHeld = 0;      // 0xB77DCC
	ResetWordB77DB8 = -1; // 0xB77DB8
	ResetWordB77DBC = -1; // 0xB77DBC
	static char const * const Labels[8] = {"TXT_LOB_1", "TXT_LOB_2", "TXT_LOB_3", "TXT_LOB_4", "TXT_LOB_5", "TXT_LOB_6",
		"TXT_LOB_7", "TXT_LOB_8"}; // 0x84A64C .. 0x84A5F8
	for (int i = 0; i < 8; ++i) {
		LobbyNames[i] = StringTable::LoadString(Labels[i], nullptr, WonlineFile, 0xAC0 + i); // 0xB73E1C; 0x734E60
	}
	for (int & slot : ResetSlots) { // 0xB736CC
		slot = -1;
	}
	Chat = nullptr; // 0xAC116C
	std::memset(ResetBytes, 0, sizeof(ResetBytes)); // 0xB77A94, ten words and a byte
	NetUtil = nullptr;  // 0xAC1170
	Download = nullptr; // 0xAC1174
	ChatCookie = 0;     // 0xB77E54
	NetUtilCookie = 0;  // 0xB77E58
	DownloadCookie = 0; // 0xB77E5C
	SquadRequests = 0;  // 0xB77DDC
	ResetWordB77DE0 = 0; // 0xB77DE0
	PlayerSquadID = 0;  // 0xB77DE4
	ChannelJoinPending = 0; // 0xB77DD0
	ResetWordB76E38 = 1; // 0xB76E38
	JoinLobbyNow = 0;   // 0xB77DD8
	ChannelListRequests.Clear(); // 0xB76520; 0x7ACBD0
	GamePhase = 0;       // 0xB77E28
	AgeCheckYears = 0;   // 0xB77E60
	AgeCheckConsent = 0; // 0xB77E64
	RulesCRC = Rules_INI_CRC(); // 0x679D90; 0xB77E00
	Read_Art_INI();             // 0x679EE0
	ArtCRC = Art_INI_CRC();     // 0x679EC0; 0xB77E04
	CurrentMangler = 0;         // 0xB77E20
	AICRC = AI_INI_CRC();       // 0x679ED0; 0xB77E08
}

// gamemd 0x785370 WOL::Create_Objects(void *) (?)
int WOL::Create_Objects(void * instance)
{
	Module.TypeLibMap = reinterpret_cast<void const *>(static_cast<std::uintptr_t>(0x825CD0)); // 0xB764F8 (the executable's type library map)
	ModulePointer = &Module; // 0xA8F7F0
	Module.Size = 0x84;      // 0xB76488
	Module.Word64 = 0x300;   // 0xB764EC
	Init_Sink_Module(&Module, nullptr, instance); // 0x7A2F30
	Chat = nullptr;     // 0xAC116C
	NetUtil = nullptr;  // 0xAC1170
	Download = nullptr; // 0xAC1174
	ChatCookie = 0;
	NetUtilCookie = 0;
	DownloadCookie = 0;
	Platform_CoCreateInstance(CLSID_Chat, nullptr, 1, IID_IChat, reinterpret_cast<void **>(&Chat)); // 0x7E15FC
	if (Chat == nullptr) {
		return Fail("TXT_APIMISSING", 0x23DC); // 0x84A930
	}
	// Operator new of 0x20 bytes (0x7853FA), CChatEventSink's constructor,
	// the CComObject vtable and SinkModuleLocks one more, inline. The
	// executable's operator new may answer null (the sink then null and
	// not counted); the C++ one does not. The interface is at offset 0.
	void * const chatSink = static_cast<IChatEvent *>(new ChatEventSinkObject()); // 0x7C8E17; 0x7A41A0, vtable 0x7F76B4
	ChatSink = static_cast<ChatEventSinkObject *>(static_cast<IChatEvent *>(chatSink)); // 0xB778F8
	long result = Connect(Chat, chatSink, IID_IChatEvent, &ChatCookie); // the IChatEvent at offset 0 (0x7F769C); 0x7F7550
	if (Chat == nullptr || result != 0) {
		return Fail("TXT_APIMISSING", 0x23DC);
	}
	Platform_CoCreateInstance(CLSID_NetUtil, nullptr, 1, IID_INetUtil, reinterpret_cast<void **>(&NetUtil));
	if (NetUtil == nullptr) {
		return Fail("TXT_APIMISSING", 0x23EC);
	}
	void * const netUtilSink = static_cast<INetUtilEvent *>(new NetUtilEventSinkObject()); // 0x7854D8; 0x7A2FC0, vtable 0x7F766C
	NetUtilSink = static_cast<NetUtilEventSinkObject *>(static_cast<INetUtilEvent *>(netUtilSink)); // 0xB736EC
	result = Connect(NetUtil, netUtilSink, IID_INetUtilEvent, &NetUtilCookie); // 0x7F7654 offset 0; 0x7F7590
	if (NetUtil == nullptr || result != 0) {
		return Fail("TXT_APIMISSING", 0x23EC);
	}
	Platform_CoCreateInstance(CLSID_Download, nullptr, 1, IID_IDownload, reinterpret_cast<void **>(&Download));
	if (Download == nullptr) {
		return Fail("TXT_APIMISSING", 0x23FC);
	}
	DownloadSink = new DownloadEventSinkObject(); // 0x7AD410
	result = Advise_Sink(Download, static_cast<IDownloadEvent *>(DownloadSink), IID_IDownloadEvent, &DownloadCookie); // 0x7A2EA0; 0x7F7570
	if (Download == nullptr || result != 0) {
		return Fail("TXT_APIMISSING", 0x23FC);
	}
	unsigned long version = 0;
	Chat->GetVersion(&version); // +0x50
	if (version < 0x10010) {
		return Fail("TXT_APIWRONGVERSION", 0x2408); // 0x84A94C
	}
	char const * const path = "SOFTWARE\\Westwood\\Yuri's Revenge"; // 0x8313B0
	Chat->SetAttributeValue(const_cast<char *>("RegPath"), const_cast<char *>(path)); // +0xA4; 0x84A944
	// The key name is copied onto the stack first (its length tested: a
	// constant, never empty).
	void * key = nullptr;
	if (Platform::Registry_Open_Key(Platform::RegistryLocalMachine, path, 0x20019, &key) == 0) { // 0x7E100C
		unsigned type = 0;
		unsigned sku = 0;
		unsigned size = 4;
		if (Platform::Registry_Query_Value(key, "SKU", &type, &sku, &size) == 0) { // 0x7E1008; 0x84A940
			Chat->SetProductSKU(sku); // +0x8C
		}
		Platform::Registry_Close_Key(key); // 0x7E1004
	}
	return 1;
}

// gamemd 0x786390 WOL::Initialize() (?)
int WOL::Initialize()
{
	if (InternetStarted) { // 0xB77E75
		return 1;
	}
	InternetStarted = true;
	NetShare::MakePlaceholders(); // 0x5E87A0
	NetShare::ClearOptionTexts(); // 0x5E8B40
	NetShare::ResetRowsAndAI();   // 0x5E8B60
	unsigned sku = 0;
	void * key = nullptr;
	if (Platform::Registry_Open_Key(Platform::RegistryLocalMachine, "SOFTWARE\\Westwood\\Yuri's Revenge", 0x20019,
			&key) == 0) { // 0x7E100C; 0x8313B0
		unsigned type = 0;
		unsigned size = 4;
		Platform::Registry_Query_Value(key, "SKU", &type, &sku, &size); // 0x7E1008 (its answer not looked at)
		Platform::Registry_Close_Key(key); // 0x7E1004
	}
	SKUByte = sku & 0xFF;         // 0xB77E50
	ProductSKU = SKUByte + 0x2900; // 0x84A234
	Reset_State(); // 0x780110
	AwaitingConnection = true; // 0xB77DC0
	for (void *& event : Events) {
		event = Shell_Create_Event(); // 0x7E1168: CreateEventA(null, FALSE, FALSE, null)
	}
	return Create_Objects(nullptr); // 0x785370; ECX as CreateEventA left it
}
