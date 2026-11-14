#pragma once

class CommBufferClass;

// One connection of the network code (the RTTI name; vtable 0x7E51B4, 10
// slots; at most 0x4C bytes, IPXConnClass's fields follow). The
// constructor (0x48BE60) and the destructor (0x48C650: frees the buffer at
// +0x20, deletes Queue through its slot 0) are not converted. Only the
// fields the multiplayer debug text and the manager read are declared;
// they start empty here and are named by the debug text's labels or by
// behavior.
class ConnectionClass
{
public:
	void * VTablePlaceholder = nullptr; // +0x00  0x7E51B4 in the executable
	CommBufferClass * Queue = nullptr;  // +0x04  the connection's queues
	int Resends = 0;                    // +0x08
	int Lost = 0;                       // +0x0C  (the debug text shows a negative count as 0)
	int PercentLost = 0;                // +0x10
	int unknown_14 = 0;                 // +0x14  the first number of the debug text's "Missed o/m"
	int unknown_18 = 0;                 // +0x18  the second
	// (?) The connection's timing, set by IPXManagerClass::SetTiming from
	// the manager's own (its RetryDelta, MaxRetries and Timeout). Named by
	// behavior.
	int RetryDelta = 0;                 // +0x28
	int MaxRetries = 0;                 // +0x2C
	int Timeout = 0;                    // +0x30
};
