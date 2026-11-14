#pragma once

// The send and receive queues of one network connection (the RTTI name;
// vtable 0x7E519C, one slot: the destructor; 0x58 bytes). Each queue is a
// table of entries, each with a packet buffer of MaxPacketSize bytes and,
// when MaxExtraSize is positive, an extra buffer of that many bytes (the
// global channel keeps the sender's address there), and an index table
// naming the entries in the order they were queued. Times are in the
// system clock's 1/60 s steps on the tick stopwatch (TickStopwatch, the
// three words at 0x887338). The names are chosen by behavior unless a
// debug text of the executable gives them ("Queue_Send").
class CommBufferClass
{
public:
	// The flags of an entry (+0x00 of either kind).
	enum : unsigned
	{
		FlagActive = 0x1, // queued
		FlagDone = 0x2,   // send: acknowledged (or needs none); receive: read
		FlagBad = 0x4,    // send: given up on (too many tries or too old)
	};

	// One packet waiting to go out (0x24 bytes in the executable).
	struct SendEntry
	{
		unsigned Flags = 0;            // +0x00
		unsigned FirstTime = 0;        // +0x04  when it was first sent
		unsigned LastTime = 0;         // +0x08  when it was last sent
		unsigned SendCount = 0;        // +0x0C  times sent
		int BufLen = 0;                // +0x10
		char * Buffer = nullptr;       // +0x14  MaxPacketSize bytes
		int ExtraLen = 0;              // +0x18
		char * ExtraBuffer = nullptr;  // +0x1C  MaxExtraSize bytes, null when that is not positive
		unsigned short Port = 0;       // +0x20  the word Queue_Send was given (the global channel's port)
	};

	// One packet come in (0x18 bytes in the executable).
	struct ReceiveEntry
	{
		unsigned Flags = 0;            // +0x00
		unsigned ReceiveTime = 0;      // +0x04  when it was queued
		int BufLen = 0;                // +0x08
		char * Buffer = nullptr;       // +0x0C
		int ExtraLen = 0;              // +0x10
		char * ExtraBuffer = nullptr;  // +0x14
	};

	// Not in the executable: an empty buffer with no entries at all (both
	// queues always full), for tests that only set the counts and times.
	CommBufferClass() = default;

	// Tables of `numsend` and `numreceive` entries with their buffers
	// (operator new, not checked), then Init.
	CommBufferClass(int numsend, int numreceive, int maxlen, int extralen);

	// Every buffer and table freed (slot 0; with the flag the object too).
	virtual ~CommBufferClass();

	CommBufferClass(CommBufferClass const &) = delete;
	CommBufferClass & operator=(CommBufferClass const &) = delete;

	// (?) Empties both queues (the entries' flags, times and lengths and
	// both index tables cleared), zeroes the totals, the response times and
	// the words at +0x44, +0x48, +0x4C and +0x54 (+0x50 is kept). Named by
	// behavior.
	void Init();

	// (?) Empties the send queue alone (the entries cleared, nothing
	// counted). Named by behavior.
	void Init_Send_Queue();

	// Queues `buflen` bytes of `buf` in the first free send entry, with
	// `extralen` bytes of `extrabuf` when that is given and fits (else no
	// extra data) and `port` kept. 0 (and nothing queued) when the queue is
	// full or the packet longer than MaxPacketSize; 1 when queued (one more
	// queued and sent in all).
	int Queue_Send(void const * buf, int buflen, void const * extrabuf, int extralen, unsigned short port);

	// (?) Takes the send entry the index table names at `index` out of the
	// queue: its data copied into `buf` (with `*buflen`) when `buf` is
	// given, its extra data into `extrabuf` (with `*extralen`) when both are
	// given, its port into `*port` when given; the entry is cleared and the
	// index table closes up. 0 when the queue is empty or that entry is not
	// active. Named by behavior.
	int UnQueue_Send(void * buf, int * buflen, int index, void * extrabuf, int * extralen, unsigned short * port);

	// (?) The send entry the index table names at `index`, null when it is
	// not active. Named by behavior.
	SendEntry * Get_Send(int index);

	// (?) Queues an incoming packet in the first free receive entry,
	// stamped with the tick stopwatch, as Queue_Send keeps the data. 0 when
	// the queue is full or the packet too long; also 0 (with the debug text
	// "Can't queue incoming packet") when no entry is free. Named by
	// behavior.
	int Queue_Receive(void const * buf, int buflen, void const * extrabuf, int extralen);

	// (?) UnQueue_Send for the receive queue (no port; the entry's time is
	// kept). Named by behavior.
	int UnQueue_Receive(void * buf, int * buflen, int index, void * extrabuf, int * extralen);

	// (?) The receive entry the index table names at `index`, null when it
	// is not active. Named by behavior.
	ReceiveEntry * Get_Receive(int index);

	// (?) Counts one response that took `delay`: the average over the
	// first 256 (unsigned division), then a running one (the sum gains the
	// delay less the average and the average is the sum over 256, rounded);
	// the longest is kept. Named by behavior.
	void Add_Delay(unsigned delay);

	// (?) The average response time (+0x1C). Named by behavior.
	unsigned AverageResponse() const;

	// (?) The longest response time (+0x20). Named by behavior.
	unsigned MaxResponse() const;

	// (?) `reset` true: the response figures start over at 0; false: they
	// start over from the average (one response of that time). Named by
	// behavior.
	void Reset_Response_Time(bool reset);

	// (?) Stores five words at +0x44..+0x54; nothing converted reads them.
	// Named by behavior.
	void Configure(int value44, int value48, int value4C, int value50, int value54);

	int MaxSend = 0;                         // +0x04
	int MaxReceive = 0;                      // +0x08
	int MaxPacketSize = 0;                   // +0x0C
	int MaxExtraSize = 0;                    // +0x10
	unsigned DelaySum = 0;                   // +0x14  (?) the responses' sum (256 times the average once 256 are counted)
	unsigned DelayCount = 0;                 // +0x18  (?) responses counted, at most 256
	unsigned AverageResponseTime = 0;        // +0x1C
	unsigned MaxResponseTime = 0;            // +0x20
	SendEntry * SendQueue = nullptr;         // +0x24
	int SendQueued = 0;                      // +0x28  entries in the send queue (the debug text's "Queue s/r")
	int SendTotal = 0;                       // +0x2C  (?) packets queued for sending in all
	int * SendIndex = nullptr;               // +0x30
	ReceiveEntry * ReceiveQueue = nullptr;   // +0x34
	int ReceiveQueued = 0;                   // +0x38  entries in the receive queue
	int ReceiveTotal = 0;                    // +0x3C  (?) packets queued as received in all
	int * ReceiveIndex = nullptr;            // +0x40
	int Unknown44[5] = {};                   // +0x44  Configure's five words
};
