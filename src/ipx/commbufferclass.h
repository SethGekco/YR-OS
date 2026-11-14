#pragma once

// The send and receive queues of one network connection (the RTTI name;
// vtable 0x7E519C; the constructor, 0x48B0E0, is not converted: it sizes
// the two queues from its arguments, a send entry 0x24 bytes and a receive
// entry 0x18). Only the fields the multiplayer debug text reads are
// declared, named by behavior; they start empty here. Times are in the
// system clock's 1/60 s steps (the debug text turns them into
// milliseconds, times 1,000 over 60).
class CommBufferClass
{
public:
	// (?) The average response time (+0x1C). Named by behavior.
	unsigned AverageResponse() const;

	// (?) The longest response time (+0x20). Named by behavior.
	unsigned MaxResponse() const;

	void * VTablePlaceholder = nullptr; // +0x00  0x7E519C in the executable
	unsigned AverageResponseTime = 0;   // +0x1C
	unsigned MaxResponseTime = 0;       // +0x20
	int SendQueued = 0;                 // +0x28  (?) entries in the send queue (the debug text's "Queue s/r")
	int ReceiveQueued = 0;              // +0x38  (?) entries in the receive queue
};
