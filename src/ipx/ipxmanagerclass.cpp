#include "ipx/ipxmanagerclass.h"

#include "ipx/commbufferclass.h"
#include "ipx/ipxconnclass.h"

IPXManagerClass IPXManagerClass::Instance; // 0xA8E9C0

// gamemd 0x542450 IPXManagerClass::ResponseTime()
unsigned IPXManagerClass::ResponseTime()
{
	unsigned longest = 0;
	// The count is read again each round. Deliberate: no more than the
	// seven slots are looked at (the original reads on past them).
	for (int i = 0; i < NumConnections && i < 7; ++i) { // +0x44
		unsigned const time = Connection[i]->Queue->AverageResponse(); // +0x28, +0x04; 0x48BA80
		if (time > longest) { // unsigned
			longest = time;
		}
	}
	if (MulticastConnection != nullptr) { // +0x50
		unsigned const time = MulticastConnection->Queue->AverageResponse();
		if (time > longest) {
			return time;
		}
	}
	return longest;
}
