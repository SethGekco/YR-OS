#pragma once

// The online code's start (wave 23w, WOL pass, fork C1): its globals
// reset, the chat, net-util and download objects made with their sinks
// connected, the events made.

#include "core/basicstructures.h"
#include "platform/systemcall.h"
#include "runtime/dictionary.h"
#include "runtime/wstring.h"
#include "session/wol.h"

namespace WOL {

class ChatEventSinkObject;
class NetUtilEventSinkObject;
class DownloadEventSinkObject;

// The WOLAPI classes and interfaces 0x785370 creates and asks (the
// executable's data at 0x7F75E0 .. 0x7F7CD0).
inline constexpr ClassID CLSID_Chat{0x4DD3BAF5u, 0x7579, 0x11D1, {0xB1, 0xC6, 0x00, 0x60, 0x97, 0x17, 0x65, 0x56}};     // 0x7F75E0
inline constexpr ClassID IID_IChat{0x4DD3BAF4u, 0x7579, 0x11D1, {0xB1, 0xC6, 0x00, 0x60, 0x97, 0x17, 0x65, 0x56}};      // 0x7F7540
inline constexpr ClassID CLSID_NetUtil{0xB832B0ABu, 0xA7D3, 0x11D1, {0x97, 0xC3, 0x00, 0x60, 0x97, 0x06, 0xFA, 0x0C}};  // 0x7F7600
inline constexpr ClassID IID_INetUtil{0xB832B0AAu, 0xA7D3, 0x11D1, {0x97, 0xC3, 0x00, 0x60, 0x97, 0x06, 0xFA, 0x0C}};   // 0x7F7580
inline constexpr ClassID CLSID_Download{0xBF6EA206u, 0x9E55, 0x11D1, {0x9D, 0xC6, 0x00, 0x60, 0x97, 0xC5, 0x43, 0x21}}; // 0x7F75F0
inline constexpr ClassID IID_IDownload{0x0BF5FCEBu, 0x9F03, 0x11D1, {0x9D, 0xC7, 0x00, 0x60, 0x97, 0xC5, 0x43, 0x21}};  // 0x7F7560
// IConnectionPointContainer {B196B284-BAB4-101A-B69C-00AA00341D07} (0x7F7CD0).
inline constexpr ClassID IID_IConnectionPointContainer{0xB196B284u, 0xBAB4, 0x101A,
	{0xB6, 0x9C, 0x00, 0xAA, 0x00, 0x34, 0x1D, 0x07}};

// Platform shim, not a conversion (MERGE: platform/com.h is the place;
// its IConnectionPoint declares only the slots the house code calls):
// the connection point interfaces as far as the online code calls them.
// WOLAPI's objects are binary COM of another program: on Windows
// (_WIN32) CoCreateInstance of CLSID_Chat and the others is the system's
// (platform/com.h), REGDB_E_CLASSNOTREG where WOLAPI is not registered;
// these interfaces, the library's (session/wol.h) and the sinks
// (wol/eventsinks.h) have the system's __stdcall slots
// (OPENYR_SYSTEM_CALL), in the executable's order.
struct ConnectionPoint
{
	virtual long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) = 0; // +0x00
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef() = 0;                                       // +0x04
	virtual unsigned long OPENYR_SYSTEM_CALL Release() = 0;                                      // +0x08
	virtual long OPENYR_SYSTEM_CALL GetConnectionInterface(ClassID * interfaceId) = 0;          // +0x0C
	virtual long OPENYR_SYSTEM_CALL GetConnectionPointContainer(void ** container) = 0;          // +0x10
	virtual long OPENYR_SYSTEM_CALL Advise(void * sink, unsigned long * cookie) = 0;             // +0x14
	virtual long OPENYR_SYSTEM_CALL Unadvise(unsigned long cookie) = 0;                          // +0x18
	virtual long OPENYR_SYSTEM_CALL EnumConnections(void ** connections) = 0;                    // +0x1C
protected:
	~ConnectionPoint() = default;
};
struct ConnectionPointContainer
{
	virtual long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) = 0;          // +0x00
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef() = 0;                                                // +0x04
	virtual unsigned long OPENYR_SYSTEM_CALL Release() = 0;                                               // +0x08
	virtual long OPENYR_SYSTEM_CALL EnumConnectionPoints(void ** points) = 0;                             // +0x0C
	virtual long OPENYR_SYSTEM_CALL FindConnectionPoint(ClassID const & interfaceId, ConnectionPoint ** point) = 0; // +0x10
protected:
	~ConnectionPointContainer() = default;
};

// (?) The ATL module of the sinks (0xB76488, 0x84 bytes, its words: the
// size, the instance three times, the object map, the critical sections
// at +0x1C, +0x34 and +0x4C (the sinks' threads' locks; no threads
// here), +0x68 0, the byte +0x6C 1, +0x70 the type library's map
// 0x825CD0, +0x64 0x300, +0x74 .. +0x80 0). YRpp does not name it.
// Named by behavior.
struct SinkModule
{
	unsigned Size = 0;               // +0x00
	void * Instance = nullptr;       // +0x04
	void * ResourceInstance = nullptr; // +0x08
	void * TypeLibInstance = nullptr;  // +0x0C
	void const * ObjectMap = nullptr;  // +0x10
	int LockCount = 0;               // +0x14  ATL's lock count: WOL::SinkModuleLocks (0xB7649C)
	unsigned Word18 = 0;             // +0x18
	unsigned char Locks[0x48] = {};  // +0x1C  three CRITICAL_SECTIONs
	unsigned Word64 = 0;             // +0x64
	unsigned Word68 = 0;             // +0x68
	unsigned char Byte6C = 0;        // +0x6C
	void const * TypeLibMap = nullptr; // +0x70
	unsigned Words74[4] = {};        // +0x74
};
extern SinkModule Module;          // 0xB76488
extern SinkModule * ModulePointer; // 0xA8F7F0 (ATL's _pModule)

// (?) The module set up (0x7A2F30, a __stdcall of three): with a module,
// its object map `map`, the instance in the three instance words, +0x14
// and +0x18 zeroed, the three locks initialized (left out: no threads),
// +0x68 0, +0x6C 1, +0x74 .. +0x80 0; with a map, each entry's class
// initialization (the word +0x20 of each 0x24-byte entry, 0x1C-byte with
// a module size of 100) called with 1 until a null class id pointer. 0.
// Named by behavior.
long Init_Sink_Module(SinkModule * module, void const * map, void * instance);

// (?) An event sink connected to an object's connection point for
// `interfaceId` (0x7A2EA0, AtlAdvise): the object's
// IConnectionPointContainer asked for, its point FindConnectionPoint'ed,
// that point's Advise with `sink` (the cookie into `*cookie`); each asked
// interface released again. The first failure's HRESULT, else Advise's.
// Named by behavior.
long Advise_Sink(void * object, void * sink, ClassID const & interfaceId, unsigned long * cookie);

// (?) An interface pointer released when it is not null (0x7AC670 and
// 0x7AC680, ATL's CComPtr destructors of two classes, a __thiscall on the
// pointer's address). Named by behavior.
void Release_Pointer(ConnectionPoint ** pointer);
void Release_Pointer(ConnectionPointContainer ** pointer);

// (?) The sinks the start made (0xB778F8, 0xB736EC, 0xB75F68) and the
// cookies of their connections (0xB77E54, 0xB77E58, 0xB77E5C). Named by
// behavior.
extern ChatEventSinkObject * ChatSink;         // 0xB778F8
extern NetUtilEventSinkObject * NetUtilSink;   // 0xB736EC
extern DownloadEventSinkObject * DownloadSink; // 0xB75F68
extern unsigned long ChatCookie;     // 0xB77E54
extern unsigned long NetUtilCookie;  // 0xB77E58
extern unsigned long DownloadCookie; // 0xB77E5C

// (?) The quick match's ladder table (0xB73AF8; 128 buckets and
// NetShare::HashName, the start-up initializer 0x77BC10, its atexit
// destructor 0x77BCB0 ~Dictionary): ActiveLadders in a quick match
// tournament. Named by behavior.
extern Dictionary<Wstring, TLadder> QuickLadders; // 0xB73AF8

// (?) Globals only the reset (0x780110) touches among the converted
// code, its values given: the product the online code reports (0x2300
// in a quick match tournament, else ProductSKU; 0xB779C8 and its copy
// 0xB736F0), two server records zeroed (0xB75E58, 0xB769C8), eight
// slots set to -1 (0xB736CC), 41 bytes zeroed (0xB77A94), the int at
// 0xB77DE0 zeroed, the bytes or ints at 0x84A1B8 (1), 0x84A1BC (-1),
// 0xB77DB8 and 0xB77DBC (-1) and 0xB76E38 (1). Named by behavior.
extern unsigned GameSKU;        // 0xB779C8
extern unsigned GameSKUCopy;    // 0xB736F0
extern TServer ServerRecordA;   // 0xB75E58
extern TServer ServerRecordB;   // 0xB769C8
extern int ResetSlots[8];       // 0xB736CC
extern char ResetBytes[41];     // 0xB77A94
extern int ResetWordB77DE0;     // 0xB77DE0
extern bool ResetFlag84A1B8;    // 0x84A1B8
extern int ResetWord84A1BC;     // 0x84A1BC
extern int ResetWordB77DB8;     // 0xB77DB8
extern int ResetWordB77DBC;     // 0xB77DBC
extern int ResetWordB76E38;     // 0xB76E38

// (?) Whether the online code was started (0xB77E75; Initialize sets it,
// the shutdowns 0x7860A0 and 0x786240, not converted, clear it). Named by
// behavior.
extern bool InternetStarted; // 0xB77E75

// (?) The online code's state reset (0x780110): the held profile the
// default one (PlayerProfile::Default); the lobby, channel and user
// lists' counts 0; the team and locale queries cleared; the team and
// locale tables emptied (each node freed, Count 0, then halved through
// Shrink_Table while above their minimum unless KeepSize); the world
// domination state asked again in a day (NextWDTStateTime now + 86400)
// and the query times 0; the three ladder tables and BuddyChannels
// emptied the same way; Buddies and BuddyFinds cleared, BuddyStates
// cleared (Clear_Table); ActiveLadders QuickLadders and GameSKU 0x2300
// for a quick match tournament (SessionClass::Instance 4 and its mode 3),
// else Ladders and ProductSKU; the channels and the two server records
// zeroed; ErrorText empty; the match state 1, its time now, its timeout
// -1, its result 0; ServerIndex, ServerIndex2, HostingGame,
// AwaitedAnswers, GameStartSent and AwaitingConnection 0; the Wstring at
// 0xB73AE0 freed; the events null; ChatMuted, PumpHeld and ChatHeld 0;
// the eight quick lobbies' names read again (TXT_LOB_1 .. TXT_LOB_8,
// lines 0xAC0 .. 0xAC7); the chat, net-util and download objects and the
// cookies null; SquadRequests, PlayerSquadID, ChannelJoinPending and
// JoinLobbyNow 0; ChannelListRequests cleared; GamePhase and the age
// check's answers 0; the rules, art and AI files' checks taken again
// (the art file read first); CurrentMangler 0. Named by behavior.
void Reset_State();

// (?) The chat, net-util and download objects made and their sinks
// connected (0x785370): Module set up (ModulePointer, the size 0x84,
// +0x64 0x300, +0x70 0x825CD0; Init_Sink_Module with no map and
// `instance`); the objects and cookies null; the chat object created
// (CoCreateInstance, CLSID_Chat / IID_IChat, in-process), a
// ChatEventSinkObject made (ChatSink) and connected for IChatEvent; then
// the net-util object (CLSID_NetUtil / IID_INetUtil) with a
// NetUtilEventSinkObject (NetUtilSink, INetUtilEvent); then the download
// object (CLSID_Download / IID_IDownload) with a DownloadEventSinkObject
// (DownloadSink, Advise_Sink for IDownloadEvent). The first object
// missing or not connected: its message box (NetShare's, kind 0, no
// service: TXT_APIMISSING, lines 0x23DC, 0x23EC, 0x23FC) and -2. With
// all three, the chat object's version (GetVersion, +0x50) below 0x10010:
// TXT_APIWRONGVERSION (line 0x2408) and -2; else the chat object told the
// registry path (SetAttributeValue "RegPath", "SOFTWARE\Westwood\Yuri's
// Revenge") and, when that key opens, its SKU value (4 bytes)
// (SetProductSKU, +0x8C); 1. Named by behavior.
int Create_Objects(void * instance);

// (?) The online code started (0x786390): nothing but 1 when it was
// (InternetStarted); else InternetStarted set, NetShare's placeholders,
// option texts and rows reset (MakePlaceholders, ClearOptionTexts,
// ResetRowsAndAI), the product number read from the registry (HKLM
// "SOFTWARE\Westwood\Yuri's Revenge", value "SKU"; 0 without it): its
// low byte SKUByte and ProductSKU 0x2900 more; Reset_State;
// AwaitingConnection set; the eighteen events made (auto-reset, not
// signalled); Create_Objects' answer (its instance whatever ECX held:
// nothing reads it). Named by behavior.
int Initialize();

} // namespace WOL
