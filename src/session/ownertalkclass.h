#pragma once

#include "runtime/vectorclass.h"

#include <cstddef>

class IPXAddressClass;

// The internet game's list of peers as the route server knows them (the
// RTTI names OwnerTalkClass and OwnerTalkClass::ConnectionListStruct, from
// the vector's vftable 0x7F0C2C; YRpp declares neither). One object, at
// 0xB052D0 (0x20 bytes). The route server is a second program (mphmd.exe)
// this computer starts when it hosts; the two talk through the manager's
// second global connection (IPXManagerClass::Send_Second_Message) in
// 0x152-byte packets whose first byte is the kind: 1 the player list, 2 a
// player removed, 3 shut down; the router answers 4 (hello) and 5 (a
// player's address changed). Wave 17a (network pass) converted the class
// but for the router process's start (0x663DB0), its shutdown wait
// (0x664610) and the host choice that may start it (0x664440), which run
// a program; wave 19a converted those over the process shim
// (platform/process.h).
class OwnerTalkClass
{
public:
	// One peer (0x2A bytes, copied whole into the player-list packet;
	// packed: the port is unaligned).
#pragma pack(push, 1)
	struct ConnectionListStruct
	{
		signed char ID = 0;               // +0x00  the house index; compared sign-extended
		char Name[0x20] = {};             // +0x01  the house's name, 20 characters copied (strncpy)
		unsigned char Address[4] = {};    // +0x21  the first four node bytes (an internet address)
		unsigned short Port = 0;          // +0x25  (unaligned)
		bool IsHost = false;              // +0x27  (?) the house is SessionClass::MasterPlayerID's
		signed char Channel = 0;          // +0x28  1 << the house index; 0: none given
		bool IsActive = false;            // +0x29  (?) set when listed; cleared when the player goes
	};
#pragma pack(pop)

	// (?) The start-up constructor of the one object: the list empty (no
	// storage, growth step 10), unknown_18 and RouterProcess cleared; its
	// destructor registered with atexit (here: a static's destructor).
	OwnerTalkClass();

	// The list's records deleted, then the list's own storage (the
	// executable's VectorClass destructor body in line). unknown_18 and
	// RouterProcess are left as they are.
	~OwnerTalkClass();

	OwnerTalkClass(OwnerTalkClass const &) = delete;
	OwnerTalkClass & operator=(OwnerTalkClass const &) = delete;

	// (?) Every record deleted (the first each time, the rest moved down),
	// unknown_18 and RouterProcess cleared. Named by behavior.
	void Reset();

	// (?) The player list sent to the route server (kind 1): nothing (0)
	// unless unknown_18 is set. The packet holds the count and every
	// record as it is, but a player with no connection
	// (IPXManagerClass::Connection_Index -1) who is not the player at this
	// computer goes as inactive (its IsHost and IsActive cleared in the
	// packet only). Sent with an acknowledgement asked for; then the game
	// waits (Game::CallBack) up to 900 ticks of SystemTimer while the
	// second global connection still has packets to send. 1. Named by
	// behavior.
	int Send_Player_List();

	// (?) The list made anew from the houses: the old records deleted
	// (as Reset, without clearing the flags), then a record for every
	// human house that is not out of the game (IsGameOver): its index, its
	// name (UIName through WideToCharRing, 20 characters), the address and
	// port of the lobby node with that house index (none: zeros), IsHost
	// for SessionClass::MasterPlayerID, Channel 1 << index, IsActive. A
	// record the list cannot take is lost (quirk kept). Named by behavior.
	void Build_Player_List();

	// (?) The route server's messages read (IPXManagerClass::
	// Get_Second_Message, into the buffer at 0xB04E9C) once the game is
	// past frame 0: each kind 5 (an address change: byte 1 the player,
	// bytes 2..5 the internet address) becomes an AddressChange event of
	// the player at this computer's house, queued on EventClass::OutList
	// (dropped when it is full); other kinds are ignored. Named by
	// behavior.
	void Service();

	// (?) The record whose ID is `id` takes the first four node bytes of
	// `address`; nothing when none has it. Named by behavior.
	void Set_Address(int id, IPXAddressClass const * address);

	// (?) The address of the player named `name` (compared without regard
	// to case): an object every call shares (0xB052C0, the broadcast
	// address the first time), set to protocol 2's form: node 0.0.0.0 and
	// port 0, then for a record with that name its Address and Port (the
	// node's last two bytes a stack word the original never wrote: 0
	// here). Named by behavior.
	IPXAddressClass const * Address_Of(char const * name);

	// (?) The Port of the record named `name` (compared without regard to
	// case); 0 when none is. Named by behavior.
	unsigned short Port_Of(char const * name) const;

	// (?) The Name of the record at `index`; null past the list's end.
	// Named by behavior.
	char const * Name_At(int index) const;

	// (?) The record whose ID is `id` takes `port`; nothing when none has
	// it. Named by behavior.
	void Set_Port(int id, unsigned short port);

	// (?) The route server told to shut down (kind 3) when unknown_18 is
	// set and it runs (RouterProcess); then the game waits as
	// Send_Player_List does. Named by behavior.
	void Send_Shutdown();

	// (?) The player `id` leaves: its records lose IsActive and IsHost;
	// with unknown_18 set the route server is told (kind 2, byte 1 the
	// player). Named by behavior.
	void Remove_Player(int id);

	// (?) The channel of the peer whose ID is `id`: the list searched in
	// order, the first record with that ID answers its Channel; -1 when
	// none has it, when its Channel is 0, and for `id` -1 (asked before
	// any search). Named by behavior; IPXConnClass::Send_To and
	// IPXGlobalConnClass::Send_To ask it.
	char GetChannel(int id) const;

	// (?) The channel of the peer at `address`: -1 for a null address or
	// a broadcast one (IPXAddressClass::IsBroadcast); else the first record
	// whose Address is the node's first four bytes answers its Channel as
	// it is (0 too, unlike the overload by ID), and 0 when none has it.
	// Named by behavior; nothing calls it.
	char GetChannel(IPXAddressClass const * address) const;

	// (?) The route server told TALK_PORT_BLITZ (kind 6, byte 1 `value`)
	// when unknown_18 is set, with an acknowledgement asked for; nothing
	// else. Named by the debug line; nothing calls it.
	void Send_Port_Blitz(unsigned char value);

	// (?) The route server started on this computer: nothing (false) when
	// the network interface (WinsockInterfaceClass::Instance) has no local
	// address (slot 18). The program mphmd.exe is given an internet
	// address as its command line ("mphmd.exe %d.%d.%d.%d"): `address`'s
	// four bytes; without one, the first lobby node's (whose address
	// becomes UDPInterfaceClass::LoopbackAddress, RouteServer::OwnPort's
	// low word 0), or this computer's first local address (slot 19) when
	// there is no node. With `address` the first node's address is kept
	// as LoopbackAddress with `address` as its internet address and the
	// node's port (SetPort; that port also into OwnPort's low word), and
	// the node's address becomes RouteServer::Address. The program started
	// (Platform::Process_Create; false when it does not), its handle kept
	// in RouterProcess, the focus given to the game's window; then up to
	// 1800 ticks of SystemTimer the game's callback runs and the second
	// global connection's messages are read (IPXManagerClass::
	// Get_Second_Message): a hello (kind 4) sets unknown_18 and answers
	// true; false when none comes. Named by behavior.
	bool Start_Router(unsigned char const * address);

	// (?) The host after the old one left: SessionClass's unknown_3094
	// (+0x3094), or with -1 there the ID of the last record that is active
	// and not the host (each such record is marked the host on the way:
	// quirk kept, the mark is not taken from the others). With an id, the
	// record with it is marked the host and every other record unmarked.
	// When this computer's player is the new host (HouseClass::
	// CurrentPlayer's index), is not the master already (SessionClass::
	// Am_I_Master) and the lobby has three nodes or more, the route server
	// is started (Start_Router) with the internet address of the new
	// host's node. Answers the host's id (-1 for none). Named by behavior.
	int Choose_Host();

	// (?) Waits up to `milliseconds` for the route server to end
	// (Platform::Process_Wait on RouterProcess): true when there is none
	// (RouterProcess null) or it ended (RouterProcess then cleared); when it
	// still runs, false unless `terminate`, in which case it is stopped
	// (Platform::Process_Terminate; false when that fails, else
	// RouterProcess cleared and true). Named by behavior.
	bool Wait_For_Router(unsigned milliseconds, bool terminate);

	DynamicVectorClass<ConnectionListStruct *> Connections; // +0x00
	bool unknown_18 = false;      // +0x18  (?) a route server is in use: the player-list senders test it
	void * RouterProcess = nullptr; // +0x1C  (?) the router process's handle (a HANDLE)

	static OwnerTalkClass Instance; // 0xB052D0
};

static_assert(sizeof(OwnerTalkClass::ConnectionListStruct) == 0x2A);
static_assert(offsetof(OwnerTalkClass::ConnectionListStruct, Port) == 0x25);
static_assert(offsetof(OwnerTalkClass::ConnectionListStruct, IsActive) == 0x29);
