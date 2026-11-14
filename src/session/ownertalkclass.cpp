#include "session/ownertalkclass.h"

OwnerTalkClass OwnerTalkClass::Instance; // 0xB052D0

// gamemd 0x663D60 OwnerTalkClass::GetChannel(int) const (?)
char OwnerTalkClass::GetChannel(int id) const
{
	if (id == -1) {
		return -1; // or al, 0xFF (the rest of EAX as it was)
	}
	for (int i = 0; i < Connections.Count; ++i) { // +0x10
		ConnectionListStruct const * const peer = Connections.Items[i]; // +0x04
		if (static_cast<int>(peer->ID) == id) { // movsx
			// The first record with the ID answers, whether or not its
			// channel is set.
			char const channel = static_cast<char>(peer->Channel); // +0x28
			return channel != 0 ? channel : static_cast<char>(-1);
		}
	}
	return -1;
}
