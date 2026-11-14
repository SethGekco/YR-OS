#pragma once

#include "runtime/vectorclass.h"

// The internet game's list of peers as the route server knows them (the
// RTTI names OwnerTalkClass and OwnerTalkClass::ConnectionListStruct, from
// the vector's vftable 0x7F0C2C; YRpp declares neither). One object, at
// 0xB052D0 (0x20 bytes, made by the start-up constructor 0x663800, which
// is not converted: empty here). Only what the converted code reads is
// declared.
class OwnerTalkClass
{
public:
	// One peer (0x2A bytes): its id, its name, the channel the route
	// server gave it. The bytes between are not declared.
	struct ConnectionListStruct
	{
		signed char ID = 0;               // +0x00  compared sign-extended
		char Name[0x27] = {};             // +0x01  (?) printed with %s
		signed char Channel = 0;          // +0x28  0: none given
		unsigned char unknown_29 = 0;     // +0x29
	};

	// (?) The channel of the peer whose ID is `id`: the list searched in
	// order, the first record with that ID answers its Channel; -1 when
	// none has it, when its Channel is 0, and for `id` -1 (asked before
	// any search). Named by behavior; IPXConnClass::Send_To and
	// IPXGlobalConnClass::Send_To ask it (the network pass's forwarder
	// Seam::Peers_Channel until it is closed).
	char GetChannel(int id) const;

	DynamicVectorClass<ConnectionListStruct *> Connections; // +0x00
	bool unknown_18 = false;      // +0x18  (?) a route server is in use: the player-list senders test it
	void * RouterProcess = nullptr; // +0x1C  (?) the router process's handle (a HANDLE)

	static OwnerTalkClass Instance; // 0xB052D0
};
