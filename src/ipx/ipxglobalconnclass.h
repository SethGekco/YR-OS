#pragma once

#include "ipx/ipxconnclass.h"

// The connection global (out-of-band) packets go over (the RTTI name; the
// type of IPXManagerClass::GlobalChannel and IPXGlobalConn2; vtable
// 0x7EC10C, 18 slots). It derives from IPXConnClass: its slot 1 is
// IPXConnClass's (0x53F4E0), and the manager reads its address at +0x4C
// as it reads a player connection's. Nothing of its own is declared yet;
// the constructor is not converted.
class IPXGlobalConnClass : public IPXConnClass
{
};
