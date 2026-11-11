#pragma once

#include "audio/audiolist.h"
#include "runtime/vectorclass.h"

class AudioStream;
class INIClass;

// How an announcement is played (YRpp VoxType, the Type= key of eva(md).ini).
enum class VoxType : int
{
	Standard = 0,
	Queue = 1,
	Interrupt = 2,
	QueuedInterrupt = 3,
};

// How urgent it is (YRpp VoxPriority, the Priority= key).
enum class VoxPriority : int
{
	Low = 0,
	Normal = 1,
	Important = 2,
	Critical = 3,
};

class VoxClass;

// (?) An announcement waiting for its turn, 0x20 bytes from the heap: the
// sound system's list node, the announcement, and how it was asked for.
// Named by behavior; YRpp does not declare it.
struct VoxQueueNode : AudioListNode // +0x00
{
	VoxClass * Vox = nullptr; // +0x0C
	int Priority = 0;         // +0x14  VoxPriority
	int Type = 0;             // +0x18  VoxType
	int Serial = 0;           // +0x1C  the request counter modulo 100
};

// A spoken announcement (EVA) of eva(md).ini (YRpp VoxClass.h), 0x54 bytes,
// no vtable. The names are YRpp's; the queue state around it is named by
// behavior (?).
class VoxClass
{
public:
	// Bits of State (+0x50; YRpp: unknown_int_50), by behavior.
	enum : int
	{
		Playing = 0, // the stream is speaking it
		Waiting = 1, // a queue holds it
		Idle = 2,
	};

	// A new announcement named `name` with the defaults (Volume 1.0, no
	// file names, Priority Normal, Type Standard, idle), appended to
	// `Array` when the vector takes it. A name of 0x28 characters or more,
	// which the executable copies over the fields after Name, is cut to
	// 0x27 here.
	explicit VoxClass(char const * name);

	// The announcement leaves `Array`.
	~VoxClass();

	// Reads the announcement's section (named Name) of `ini`: false when
	// there is none (Volume is 1.0 then). Volume= (a double stored as a
	// float); Type= QUEUE, STANDARD, INTERRUPT or QUEUED_INTERRUPT and
	// Priority= LOW, NORMAL, IMPORTANT or CRITICAL, compared without case
	// (an empty or unknown value leaves the field); Yuri=, Russian= and
	// Allied=, the file name for each voice, cut to 8 characters.
	bool LoadFromINI(INIClass * ini);

	// The file name for the voice in use: Allied for EVAIndex 0, Russian
	// for 1, Yuri for anything else.
	char const * GetFilename() const;

	// (?) The index in `Array` of the announcement named `name` (compared
	// without case), -1 for none or a null name. Named by behavior
	// (YRpp's inline FindIndex does the same).
	static int FindIndex(char const * name);

	// (?) The announcement named `name`, null for none, a null name and
	// the name "<none>". Named by behavior (YRpp's inline Find lacks the
	// "<none>" test).
	static VoxClass * Find(char const * name);

	// The name of announcement `index` (YRpp GetName), "<none>" for -1 and
	// for an index at or past the count. A negative index other than -1,
	// which reads before the array in the executable, answers "<none>"
	// too.
	static char const * GetName(int index);

	// (?) The same with "none" for every index outside the array. Named
	// by behavior; the trigger-action writer (0x6DD300) calls it.
	static char const * GetNameOrNone(int index);

	// (?) Whether announcement `index` is idle (neither playing nor
	// waiting); true for an index outside the array. Named by behavior.
	static bool IsIdle(int index);

	// (?) Sets EVAIndex; -1 means 0. Named by behavior.
	static void SetEVAIndex(int index);

	// (?) One more reason not to take requests (PlayIndex refuses while
	// the count is not 0), and one less (never below none). Named by
	// behavior; the chrono screen effect switches the announcer off for
	// its duration.
	static void Disable();
	static void Enable();

	// (?) Forgets every waiting announcement: the reserved one, then the
	// critical queue, the queued-interrupt queue and the four priority
	// queues, each node's announcement idle again and the node freed.
	// Nothing until the queues are set up (QueuesReady). Named by
	// behavior.
	static void ClearQueues();

	// (?) Queues announcement `vox` as `type` at `priority` (the
	// announcement arrives in ECX, the type in EDX): a new node with the
	// next serial number, the announcement Waiting. A QueuedInterrupt
	// joins that queue; a Queue type joins the queue of its priority (the
	// priority is not checked against the four queues); any other type
	// joins the critical queue at priority Critical; otherwise it becomes
	// the one reserved announcement, but only while the queued-interrupt
	// and critical queues are empty and no reserved one of the same or a
	// higher priority waits. Else the request is dropped (idle, node
	// freed). Named by behavior.
	//
	// Quirk kept: a reserved announcement that is replaced keeps its
	// Waiting state, and its node is not freed.
	static void Enqueue(VoxClass * vox, int type, int priority);

	// (?) The node waiting for `vox`, null when there is none: looked for
	// in the critical queue, then the reserved one, the priority queues
	// from Critical down to Low, and the queued-interrupt queue. Named by
	// behavior.
	static VoxQueueNode * FindQueued(VoxClass const * vox);

	// (?) Stops what is being spoken: the current announcement is idle
	// and forgotten and the stream halted; with `clearQueues` the waiting
	// ones are forgotten too. Named by behavior.
	static void Stop(bool clearQueues);

	// (?) As Stop(true), and the pause and disable counts start over.
	// Named by behavior.
	static void Reset();

	// YRpp SilenceIndex: every waiting request for announcement `index`
	// is taken out of its queue (or is no longer the reserved one), the
	// announcement idle, the node freed. Nothing for an index outside the
	// array.
	static void SilenceIndex(int index);

	// (?) Pauses the stream (AudioStream::Pause) and counts the pause;
	// resumes it and counts down (never below none). PlayNext starts
	// nothing while the count is not 0. Named by behavior.
	static void Pause();
	static void Resume();

	// (?) Halts, pauses and resumes the second stream, AudioStream::Instance
	// (0xB1D4D8), when there is one. Named by behavior.
	static void HaltSecondStream();
	static void PauseSecondStream();
	static void ResumeSecondStream();

	// Every announcement (YRpp VoxClass::Array, 0xB1D4A0; its initializer
	// 0x752210 gives it a step of 10).
	static DynamicVectorClass<VoxClass *> Array;

	// Which voice speaks (YRpp EVAIndex, 0xB1D4C8): 0 Allied, 1 Russian,
	// anything else Yuri.
	static int EVAIndex;

	// The queues (?), all named by behavior. The heads are made heads
	// (AudioListNode::InitHead) by the unconverted start of the announcer.
	static AudioListNode QueuedInterrupts;  // 0xB1D3C8  VoxType::QueuedInterrupt requests
	static AudioListNode Criticals;         // 0xB1D3F0  other requests at VoxPriority::Critical
	static AudioListNode PriorityQueues[4]; // 0xB1D450  VoxType::Queue requests, by priority
	static VoxQueueNode * Reserved;         // 0xB1D4B8  the one other request kept
	static int QueuesReady;                 // 0xB1D4BC  set once the queues are set up
	static int Serial;                      // 0xB1D4C0  requests so far
	static VoxClass * Current;              // 0xB1D4C4  what the stream is speaking
	static AudioStream * Stream;            // 0xB1D4CC  the announcer's stream
	static long long Delay;                 // 0xB1D4D0  ticks to wait after the stream's last start
	static int DisableCount;                // 0xB1D3D8
	static int PauseCount;                  // 0xB1D428

	char Name[0x28] = {};                        // +0x00
	float Volume = 1.0f;                         // +0x28  as in eva.ini
	char Yuri[9] = {};                           // +0x2C
	char Russian[9] = {};                        // +0x35
	char Allied[9] = {};                         // +0x3E
	VoxPriority Priority = VoxPriority::Normal;  // +0x48
	VoxType Type = VoxType::Standard;            // +0x4C
	int State = Idle;                            // +0x50  YRpp: unknown_int_50
};
