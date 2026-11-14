#pragma once

#include "core/basicstructures.h"
#include "ipx/connectionclass.h"
#include "ipx/ipxaddressclass.h"

// The connection to one other player (YRpp IPXConnClass, the type of
// IPXManagerClass::Connection; vtable 0x7EC0CC; 0xB8 bytes). The
// constructor (0x53F430: ConnectionClass's, then the address, the id and
// a copy of the name) is not converted; the fields start empty here.
class IPXConnClass : public ConnectionClass
{
public:
	IPXAddressClass Address; // +0x4C  (?) the other end's address (to +0x56). Named by behavior.
	int ID = 0;             // +0x64  (?) the house index of the player at the other end
	WideChar Name[40] = {}; // +0x68  the player's name (wcscpy in the constructor), to +0xB8
};
