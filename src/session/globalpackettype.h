#pragma once

#include "core/basicstructures.h"

// A packet of the network's global channel (the engine's GlobalPacketType,
// 0x1C7 bytes, packed; YRpp only gives its size). Its layout after the
// command word depends on the command; the fields are named after the chat
// message (command 0xC, Game::Message_Input), the one use converted that
// keeps a packet in the session (SessionClass::GlobalReceivePacket). Other
// commands build theirs in a local buffer (the progress report 0xF puts an
// int at +0x2F, the beacons 0x20-0x22 their slot, house and text at +0x2F
// onwards). Field names by behavior (?).
#pragma pack(push, 1)
struct GlobalPacketType
{
	int Command = 0;               // +0x00
	char Name[43] = {};            // +0x04  the sender's name, narrow (strcpy of the first node's)
	unsigned char ChatMask = 0;    // +0x2F  a chat sent through the route server: its channels, or'ed
	WideChar Message[112] = {};    // +0x30  a chat's text (the chat line holds at most 111 characters)
	int Color = 0;                 // +0x110 the sender's colour (SessionClass::PlayerColor)
	unsigned NameCRC = 0;          // +0x114 Game::NetworkText's CRC (Game::Name_CRC)
	unsigned char Rest[0xAF] = {}; // +0x118
};
#pragma pack(pop)

static_assert(sizeof(GlobalPacketType) == 0x1C7, "GlobalPacketType is 0x1C7 bytes");
