// The announcer (VoxClass), the tracked positional sounds of VocClass and
// the stream's pause count (wave 9b, lower range).
// VERIFIES 0x402600 (AudioChannelTag::Pause)
// VERIFIES 0x402650 (AudioChannelTag::Resume)
// VERIFIES 0x4026C0 (AudioChannelTag::SetFlag10)
// VERIFIES 0x407FB0 (AudioStream::Pause)
// VERIFIES 0x408000 (AudioStream::Resume)
// VERIFIES 0x750D40 (VocClass::UpdateAt)
// VERIFIES 0x750E20 (VocClass::PlayAtPos)
// VERIFIES 0x750EC0 (VocClass::UpdateTracked)
// VERIFIES 0x750F40 (VocClass::EndTrackedAt)
// VERIFIES 0x750FA0 (VocClass::StopAllTracked)
// VERIFIES 0x751040 (VocClass::PauseAllTracked)
// VERIFIES 0x751080 (VocClass::ResumeAllTracked)
// VERIFIES 0x7513F0 (VocClass::DeleteAll)
// VERIFIES 0x751520 (VocClass::Find)
// VERIFIES 0x751590 (VocClass::GetName)
// VERIFIES 0x7515C0 (VocClass::IndexOf)
// VERIFIES 0x7518C0 (VocClass::SetVoicesEnabled)
// VERIFIES 0x752CB0 (VoxClass::VoxClass)
// VERIFIES 0x752D60 (VoxClass::~VoxClass)
// VERIFIES 0x752DB0 (VoxClass::LoadFromINI)
// VERIFIES 0x753380 (VoxClass::GetFilename)
// VERIFIES 0x753250 (VoxClass::FindIndex)
// VERIFIES 0x7532D0 (VoxClass::Find)
// VERIFIES 0x753330 (VoxClass::GetName)
// VERIFIES 0x752460 (VoxClass::GetNameOrNone)
// VERIFIES 0x7532A0 (VoxClass::IsIdle)
// VERIFIES 0x7534E0 (VoxClass::SetEVAIndex)
// VERIFIES 0x753570 (VoxClass::Disable)
// VERIFIES 0x753580 (VoxClass::Enable)
// VERIFIES 0x752370 (VoxClass::ClearQueues)
// VERIFIES 0x752590 (VoxClass::Enqueue)
// VERIFIES 0x752680 (VoxClass::FindQueued)
// VERIFIES 0x7529A0 (VoxClass::Stop)
// VERIFIES 0x7535D0 (VoxClass::Reset)
// VERIFIES 0x752A40 (VoxClass::SilenceIndex)
// VERIFIES 0x7535B0 (VoxClass::Pause)
// VERIFIES 0x753620 (VoxClass::Resume)
// VERIFIES 0x752CA0 (VoxClass::HaltSecondStream)
// VERIFIES 0x753500 (VoxClass::PauseSecondStream)
// VERIFIES 0x753510 (VoxClass::ResumeSecondStream)
//
// Expected values by hand from the disassembly. The positions and the
// volume level 16110 are those of w8l_audio_test (a 640 x 400 view at the
// map's origin; a Local sound of range 10 heard 10 pixels right of and 5
// below the middle plays at 590 / 600 of full volume).
#include "audio/audiocontroller.h"
#include "audio/audiolist.h"
#include "audio/audiostream.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ini/iniclass.h"
#include "runtime/straw.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned long long now = 0;

unsigned long long Clock()
{
	return now;
}

// The device entries a channel calls, counted.
int Locks = 0;
int Unlocks = 0;
int Stops = 0;
int Pauses = 0;
int Resumes = 0;
void CountLock(AudioChannelTag *) { ++Locks; }
void CountUnlock(AudioChannelTag *) { ++Unlocks; }
void CountStop(AudioChannelTag *) { ++Stops; }
void CountPause(AudioChannelTag *) { ++Pauses; }
void CountResume(AudioChannelTag *) { ++Resumes; }

AudioDriverTag & Driver()
{
	static AudioDriverTag driver;
	driver.Lock = CountLock;
	driver.Unlock = CountUnlock;
	driver.Stop = CountStop;
	driver.Pause = CountPause;
	driver.Resume = CountResume;
	return driver;
}

void TestChannelAndStream()
{
	static AudioChannelTag channel;
	channel.Driver = &Driver();

	channel.Flags = 0x20;
	channel.Pause();
	Check("channel Pause: nothing for a channel that is not playing", Pauses == 0 && channel.Flags == 0x20 && Locks == 1
		&& Unlocks == 1);
	channel.Flags = 0x21;
	channel.Pause();
	Check("channel Pause: flag 1 becomes flag 4", Pauses == 1 && channel.Flags == 0x24 && Locks == 2 && Unlocks == 2);
	channel.Resume();
	Check("channel Resume: flag 4 becomes flag 1", Resumes == 1 && channel.Flags == 0x21 && Locks == 3 && Unlocks == 3);
	channel.Resume();
	Check("channel Resume: nothing for a channel that is not paused", Resumes == 1 && channel.Flags == 0x21);
	channel.SetFlag10();
	Check("channel SetFlag10", channel.Flags == 0x31 && Locks == 5 && Unlocks == 5);
	channel.Flags = 1;

	AudioStream stream;
	stream.Flags = 1;
	stream.Channel = nullptr;
	stream.Pause();
	Check("stream Pause: counted even without a channel", stream.PauseCount == 1 && stream.Flags == 1 && Pauses == 1);
	stream.Resume();
	Check("stream Resume: back to none", stream.PauseCount == 0 && stream.Flags == 1 && Resumes == 1);
	stream.Resume();
	Check("stream Resume: never below none", stream.PauseCount == 0);

	stream.Channel = &channel;
	stream.Pause();
	Check("stream Pause: the channel pauses, flag 1 becomes flag 2", stream.PauseCount == 1 && stream.Flags == 2 && Pauses == 2
		&& channel.Flags == 4);
	stream.Pause();
	Check("stream Pause: a second pause only counts", stream.PauseCount == 2 && Pauses == 2);
	stream.Resume();
	Check("stream Resume: still paused once", stream.PauseCount == 1 && stream.Flags == 2 && Resumes == 1);
	stream.Resume();
	Check("stream Resume: the channel resumes, flag 2 becomes flag 1", stream.PauseCount == 0 && stream.Flags == 1 && Resumes == 2
		&& channel.Flags == 1);
	// A stream that was not playing keeps its flags.
	stream.Flags = 4;
	stream.Pause();
	stream.Resume();
	Check("stream Pause / Resume: other flags stay", stream.Flags == 4 && Pauses == 3 && Resumes == 3);
	stream.PauseCount = -3;
	stream.Resume();
	Check("stream Resume: a negative count becomes none", stream.PauseCount == 0);
}

// ---- VocClass ---------------------------------------------------------

void StartSystem(unsigned blocks)
{
	AudioController::SystemStarted = 1;
	AudioEventTag::Enabled = 1;
	AudioEventTag::Ready = 1;
	AudioEventTag::List.InitHead();
	AudioEventTag::Pool = AudioPoolTag::Create(blocks, sizeof(AudioEventTag));
	AudioEventTag::Count = 0;
	AudioEventTag::Peak = 0;
	AudioEventTag::NextStamp = 1;
	AudioEventClassTag::List.InitHead();
}

// A position that CoordsToClient puts at (30 * a, 15 * b) on the screen.
CoordStruct At(int a, int b)
{
	return CoordStruct{128 * (a + b), 128 * (b - a), 0};
}

int TrackedInList()
{
	return VocClass::TrackedList.Count();
}

void TestVoc()
{
	StartSystem(16);
	static TacticalClass tactical;
	TacticalClass * const oldTactical = TacticalClass::Instance;
	TacticalClass::Instance = &tactical;
	tactical.TacticalPos = Point2D{0, 0};
	RectangleStruct const oldBounds = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	int const before = VocClass::Array.Count;
	Check("the test starts with no sounds", before == 0);

	VocClass * const bang = new VocClass("Bang");
	VocClass * const hum = new VocClass("Hum");
	AudioController::SystemStarted = 0;
	VocClass * const silent = new VocClass("Silent");
	AudioController::SystemStarted = 1;
	AudioEventClassTag * const type = bang->EventClass;
	type->Range = 10;
	type->Type = AudioEventClassTag::TypeLocal;
	AudioEventClassTag * const looping = hum->EventClass;
	looping->Range = 10;
	looping->Type = AudioEventClassTag::TypeLocal;
	looping->Control = AudioEventClassTag::ControlLoop;
	looping->Loop = 0;

	// Find / GetName / IndexOf / SetVoicesEnabled.
	Check("Find: by name, without case", VocClass::Find("hum") == hum && VocClass::Find("BANG") == bang);
	Check("Find: null, unknown, <none>", VocClass::Find(nullptr) == nullptr && VocClass::Find("nothing") == nullptr
		&& VocClass::Find("<NONE>") == nullptr);
	Check("Find: a sound without a description", VocClass::Find("invalid voc") == silent);
	Check("GetName", std::strcmp(VocClass::GetName(0), "Bang") == 0 && std::strcmp(VocClass::GetName(1), "Hum") == 0);
	Check("GetName: no description", std::strcmp(VocClass::GetName(2), "Invalid Voc") == 0);
	Check("GetName: outside the array", std::strcmp(VocClass::GetName(3), "<none>") == 0
		&& std::strcmp(VocClass::GetName(-1), "<none>") == 0);
	Check("IndexOf", VocClass::IndexOf(bang) == 0 && VocClass::IndexOf(silent) == 2 && VocClass::IndexOf(nullptr) == -1);
	VocClass::SetVoicesEnabled(false);
	Check("SetVoicesEnabled: off", !VocClass::VoicesEnabled);
	VocClass::SetVoicesEnabled(true);
	Check("SetVoicesEnabled: on", VocClass::VoicesEnabled);

	// UpdateAt.
	Check("UpdateAt: no handle", VocClass::UpdateAt(At(11, 13), nullptr) == nullptr);
	{
		AudioController handle;
		Check("UpdateAt: a handle without a sound stays empty", VocClass::UpdateAt(At(11, 13), &handle) == nullptr
			&& handle.Event == nullptr && handle.EventType == nullptr && AudioEventTag::Count == 0);
		// A sound that does not loop gets no new event.
		handle.EventType = type;
		Check("UpdateAt: no new event for a sound that does not loop", VocClass::UpdateAt(At(11, 13), &handle) == nullptr
			&& AudioEventTag::Count == 0 && handle.EventType == type);
		// A looping sound heard again gets one, marked with flag 8.
		handle.EventType = looping;
		VocClass::VoicesEnabled = false;
		Check("UpdateAt: not while voices are off", VocClass::UpdateAt(At(11, 13), &handle) == nullptr
			&& AudioEventTag::Count == 0);
		VocClass::VoicesEnabled = true;
		AudioEventTag * const event = VocClass::UpdateAt(At(11, 13), &handle);
		Check("UpdateAt: a looping sound heard again plays", event != nullptr && event->Type == looping && (event->Flags & 8) != 0
			&& handle.Event == event && handle.EventType == looping && AudioEventTag::Count == 1);
		Check("UpdateAt: volume and panning of the place", event != nullptr && event->Levels.Volume.Current == (16110 << 16)
			&& event->Levels.Pan.Target == (8320 << 16));
		// The same event follows the place.
		Check("UpdateAt: the event is kept", VocClass::UpdateAt(At(1, 13), &handle) == event && AudioEventTag::Count == 1
			&& event->Levels.Pan.Target != (8320 << 16));
		// Out of earshot: stopped; the handle keeps the sound.
		Check("UpdateAt: out of earshot stops it", VocClass::UpdateAt(At(-40, 13), &handle) == nullptr && (event->Flags & 1) != 0
			&& handle.Event == nullptr && handle.EventType == looping);
	}

	// PlayAtPos.
	VocClass::TrackedList.InitHead();
	VocClass::TrackedCount = 0;
	VocClass::TrackedPeak = 0;
	VocClass::TrackedPool = nullptr;
	Check("PlayAtPos: a negative index", VocClass::PlayAtPos(-1, At(11, 13), 1) == nullptr);
	VocClass::TrackedPool = AudioPoolTag::Create(3, sizeof(VocTrackedSound));
	int const events = AudioEventTag::Count;
	AudioEventTag * const first = VocClass::PlayAtPos(0, At(11, 13), 0x5);
	VocTrackedSound * const one = static_cast<VocTrackedSound *>(AudioListNode::First(&VocClass::TrackedList));
	Check("PlayAtPos: plays and tracks", first != nullptr && first->Type == type && AudioEventTag::Count == events + 1
		&& VocClass::TrackedCount == 1 && VocClass::TrackedPeak == 1 && TrackedInList() == 1 && one != nullptr);
	CoordStruct const where = At(11, 13);
	Check("PlayAtPos: the tracked sound holds place, flags and event", one != nullptr && one->Coords.X == where.X
		&& one->Coords.Y == where.Y && one->Coords.Z == 0 && one->Flags == 0x5 && one->PauseCount == 0
		&& one->Controller.Event == first && one->Controller.EventType == type);
	AudioEventTag * const second = VocClass::PlayAtPos(1, At(11, 13), 0x2);
	AudioEventTag * const third = VocClass::PlayAtPos(1, At(1, 1), 0x4);
	Check("PlayAtPos: joins the end of the list", second != nullptr && third != nullptr && VocClass::TrackedCount == 3
		&& VocClass::TrackedPeak == 3 && VocClass::TrackedList.GetLast() != nullptr
		&& static_cast<VocTrackedSound *>(VocClass::TrackedList.GetLast())->Flags == 0x4);
	Check("PlayAtPos: nothing when the pool is used up", VocClass::PlayAtPos(0, At(11, 13), 1) == nullptr
		&& VocClass::TrackedCount == 3 && AudioEventTag::Count == events + 3);

	// PauseAllTracked / ResumeAllTracked.
	VocClass::PauseAllTracked();
	Check("PauseAllTracked: every sound and its event", one->PauseCount == 1 && first->PauseCount == 1 && second->PauseCount == 1
		&& third->PauseCount == 1);
	VocClass::PauseAllTracked();
	VocClass::ResumeAllTracked();
	Check("ResumeAllTracked: one pause less", one->PauseCount == 1 && first->PauseCount == 1);
	VocClass::ResumeAllTracked();
	VocClass::ResumeAllTracked();
	Check("ResumeAllTracked: never below none, and no call for a sound that is not paused", one->PauseCount == 0
		&& first->PauseCount == 0);

	// EndTrackedAt: the place and a shared flag bit.
	VocClass::EndTrackedAt(At(11, 13), 0x8);
	Check("EndTrackedAt: no shared bit, nothing", (first->Flags & 0x60) == 0 && (second->Flags & 0x60) == 0);
	VocClass::EndTrackedAt(At(11, 14), 0x7);
	Check("EndTrackedAt: another place, nothing", (first->Flags & 0x60) == 0 && (second->Flags & 0x60) == 0);
	VocClass::EndTrackedAt(At(11, 13), 0x4);
	Check("EndTrackedAt: the sound there with the bit ends", (first->Flags & 0x60) == 0x60 && (second->Flags & 0x60) == 0
		&& (third->Flags & 0x60) == 0 && one->Controller.Event == nullptr && VocClass::TrackedCount == 3);

	// UpdateTracked: a sound whose handle holds no event leaves, unless
	// it loops until it is ended.
	VocClass::UpdateTracked();
	Check("UpdateTracked: the ended sound leaves", VocClass::TrackedCount == 2 && TrackedInList() == 2);
	// The view moves away: the looping sounds fall silent but stay.
	tactical.TacticalPos = Point2D{30000, 30000};
	VocClass::UpdateTracked();
	Check("UpdateTracked: looping sounds out of earshot stop but stay tracked", (second->Flags & 1) != 0 && (third->Flags & 1) != 0
		&& VocClass::TrackedCount == 2);
	// Paused sounds are not revisited.
	tactical.TacticalPos = Point2D{0, 0};
	VocClass::PauseAllTracked();
	int const playing = AudioEventTag::Count;
	VocClass::UpdateTracked();
	Check("UpdateTracked: a paused sound is passed over", AudioEventTag::Count == playing && VocClass::TrackedCount == 2);
	VocClass::ResumeAllTracked();
	VocClass::UpdateTracked();
	VocTrackedSound * const back = static_cast<VocTrackedSound *>(AudioListNode::First(&VocClass::TrackedList));
	Check("UpdateTracked: back in earshot a looping sound plays again", back != nullptr && back->Controller.Event != nullptr
		&& (back->Controller.Event->Flags & 8) != 0);

	// StopAllTracked.
	AudioEventTag * const playingAgain = back != nullptr ? back->Controller.Event : nullptr;
	VocClass::StopAllTracked();
	Check("StopAllTracked: every sound stopped and returned", VocClass::TrackedCount == 0 && TrackedInList() == 0
		&& playingAgain != nullptr && (playingAgain->Flags & 1) != 0);
	Check("StopAllTracked: the pool has its blocks back", VocClass::PlayAtPos(0, At(11, 13), 1) != nullptr
		&& VocClass::PlayAtPos(0, At(11, 13), 1) != nullptr && VocClass::PlayAtPos(0, At(11, 13), 1) != nullptr
		&& VocClass::TrackedCount == 3 && VocClass::TrackedPeak == 3);

	// DeleteAll: the sounds go, the tracked sounds stop, the pool goes.
	VocClass::DeleteAll();
	Check("DeleteAll: no sounds, no tracked sounds, no pool", VocClass::Array.Count == 0 && VocClass::TrackedCount == 0
		&& TrackedInList() == 0 && VocClass::TrackedPool == nullptr);
	VocClass::DeleteAll();
	Check("DeleteAll: again does nothing", VocClass::Array.Count == 0);

	TacticalClass::Instance = oldTactical;
	DSurface::ViewBounds = oldBounds;
	AudioPoolTag::Destroy(AudioEventTag::Pool);
	AudioEventTag::Pool = nullptr;
	AudioEventTag::List.InitHead();
	AudioEventTag::Count = 0;
	AudioEventTag::Ready = 0;
}

// ---- VoxClass ---------------------------------------------------------

// A straw over a string.
class TextStraw : public Straw
{
public:
	explicit TextStraw(std::string text) : Text(std::move(text)) {}
	int Get(void * buffer, int length) override
	{
		int const left = static_cast<int>(Text.size()) - Position;
		int const count = length < left ? length : left;
		std::memcpy(buffer, Text.data() + Position, static_cast<std::size_t>(count));
		Position += count;
		return count;
	}
	std::string Text;
	int Position = 0;
};

char const * const EvaText =
	"[EVA_Ready]\n"
	"Volume=0.5\n"
	"Type=queued_interrupt\n"
	"Priority=Critical\n"
	"Yuri=yready123456\n"
	"Russian=rready\n"
	"Allied=aready\n"
	"[EVA_Plain]\n"
	"Type=bogus\n"
	"Priority=\n"
	"Allied=aplain\n"
	"[EVA_Queue]\n"
	"Type=QUEUE\n"
	"Priority=low\n"
	"[EVA_Interrupt]\n"
	"Type=Interrupt\n"
	"Priority=IMPORTANT\n"
	"[EVA_Standard]\n"
	"Type=standard\n"
	"Priority=normal\n"
	"Tail=1\n";

void InitQueues()
{
	VoxClass::QueuedInterrupts.InitHead();
	VoxClass::Criticals.InitHead();
	for (AudioListNode & queue : VoxClass::PriorityQueues) {
		queue.InitHead();
	}
	VoxClass::Reserved = nullptr;
	VoxClass::QueuesReady = 1;
	VoxClass::Serial = 0;
	VoxClass::Current = nullptr;
}

bool AllEmpty()
{
	if (VoxClass::QueuedInterrupts.Count() != 0 || VoxClass::Criticals.Count() != 0 || VoxClass::Reserved != nullptr) {
		return false;
	}
	for (AudioListNode & queue : VoxClass::PriorityQueues) {
		if (queue.Count() != 0) {
			return false;
		}
	}
	return true;
}

void TestVox()
{
	Check("the announcer starts with nothing", VoxClass::Array.Count == 0 && VoxClass::EVAIndex == 0
		&& VoxClass::Stream == nullptr && VoxClass::Current == nullptr);

	// Constructor.
	VoxClass * const ready = new VoxClass("EVA_Ready");
	VoxClass * const plain = new VoxClass("EVA_Plain");
	VoxClass * const queue = new VoxClass("EVA_Queue");
	VoxClass * const interrupt = new VoxClass("EVA_Interrupt");
	VoxClass * const standard = new VoxClass("EVA_Standard");
	VoxClass * const missing = new VoxClass("EVA_Missing");
	Check("constructor: listed in order", VoxClass::Array.Count == 6 && VoxClass::Array.Items[0] == ready
		&& VoxClass::Array.Items[5] == missing);
	Check("constructor: the defaults", std::strcmp(plain->Name, "EVA_Plain") == 0 && plain->Volume == 1.0f
		&& plain->Yuri[0] == '\0' && plain->Russian[0] == '\0' && plain->Allied[0] == '\0'
		&& plain->Priority == VoxPriority::Normal && plain->Type == VoxType::Standard && plain->State == VoxClass::Idle);
	{
		char longName[0x40];
		std::memset(longName, 'x', sizeof longName);
		longName[0x3F] = '\0';
		VoxClass cut(longName);
		Check("constructor: a long name is cut to 0x27 characters", std::strlen(cut.Name) == 0x27 && cut.Volume == 1.0f
			&& VoxClass::Array.Count == 7);
	}
	Check("destructor: the announcement leaves the array", VoxClass::Array.Count == 6 && VoxClass::Array.Items[5] == missing);
	{
		VoxClass * const middle = new VoxClass("EVA_Middle");
		VoxClass * const last = new VoxClass("EVA_Last");
		delete middle;
		Check("destructor: the ones after it move down", VoxClass::Array.Count == 7 && VoxClass::Array.Items[6] == last);
		delete last;
	}

	// LoadFromINI.
	{
		INIClass ini;
		TextStraw straw(EvaText);
		Check("the eva text loads", ini.Load(straw, false));
		Check("LoadFromINI: a section that exists", ready->LoadFromINI(&ini));
		Check("LoadFromINI: Volume, Type, Priority", ready->Volume == 0.5f && ready->Type == VoxType::QueuedInterrupt
			&& ready->Priority == VoxPriority::Critical);
		Check("LoadFromINI: the three file names, cut to 8 characters", std::strcmp(ready->Yuri, "yready12") == 0
			&& std::strcmp(ready->Russian, "rready") == 0 && std::strcmp(ready->Allied, "aready") == 0);
		plain->Volume = 0.25f;
		plain->Type = VoxType::Interrupt;
		plain->Priority = VoxPriority::Low;
		Check("LoadFromINI: unknown and empty values leave the fields", plain->LoadFromINI(&ini) && plain->Volume == 1.0f
			&& plain->Type == VoxType::Interrupt && plain->Priority == VoxPriority::Low
			&& std::strcmp(plain->Allied, "aplain") == 0 && plain->Yuri[0] == '\0');
		Check("LoadFromINI: QUEUE / LOW", queue->LoadFromINI(&ini) && queue->Type == VoxType::Queue
			&& queue->Priority == VoxPriority::Low);
		Check("LoadFromINI: INTERRUPT / IMPORTANT", interrupt->LoadFromINI(&ini) && interrupt->Type == VoxType::Interrupt
			&& interrupt->Priority == VoxPriority::Important);
		standard->Type = VoxType::Queue;
		standard->Priority = VoxPriority::Critical;
		Check("LoadFromINI: STANDARD / NORMAL", standard->LoadFromINI(&ini) && standard->Type == VoxType::Standard
			&& standard->Priority == VoxPriority::Normal);
		missing->Volume = 0.75f;
		missing->Type = VoxType::Queue;
		Check("LoadFromINI: no section is false, with Volume 1", !missing->LoadFromINI(&ini) && missing->Volume == 1.0f
			&& missing->Type == VoxType::Queue);
	}

	// GetFilename / SetEVAIndex.
	VoxClass::SetEVAIndex(0);
	Check("GetFilename: voice 0 is Allied", ready->GetFilename() == ready->Allied);
	VoxClass::SetEVAIndex(1);
	Check("GetFilename: voice 1 is Russian", VoxClass::EVAIndex == 1 && ready->GetFilename() == ready->Russian);
	VoxClass::SetEVAIndex(2);
	Check("GetFilename: voice 2 is Yuri", ready->GetFilename() == ready->Yuri);
	VoxClass::SetEVAIndex(7);
	Check("GetFilename: any other voice is Yuri", VoxClass::EVAIndex == 7 && ready->GetFilename() == ready->Yuri);
	VoxClass::SetEVAIndex(-1);
	Check("SetEVAIndex: -1 is 0", VoxClass::EVAIndex == 0);

	// The lookups.
	Check("FindIndex", VoxClass::FindIndex("eva_plain") == 1 && VoxClass::FindIndex("EVA_MISSING") == 5);
	Check("FindIndex: unknown and null", VoxClass::FindIndex("eva") == -1 && VoxClass::FindIndex(nullptr) == -1);
	Check("Find", VoxClass::Find("eva_queue") == queue);
	Check("Find: unknown, null, <none>", VoxClass::Find("eva") == nullptr && VoxClass::Find(nullptr) == nullptr
		&& VoxClass::Find("<None>") == nullptr);
	Check("GetName", std::strcmp(VoxClass::GetName(2), "EVA_Queue") == 0);
	Check("GetName: outside the array", std::strcmp(VoxClass::GetName(-1), "<none>") == 0
		&& std::strcmp(VoxClass::GetName(6), "<none>") == 0 && std::strcmp(VoxClass::GetName(-7), "<none>") == 0);
	Check("GetNameOrNone", std::strcmp(VoxClass::GetNameOrNone(3), "EVA_Interrupt") == 0
		&& std::strcmp(VoxClass::GetNameOrNone(-1), "none") == 0 && std::strcmp(VoxClass::GetNameOrNone(6), "none") == 0
		&& std::strcmp(VoxClass::GetNameOrNone(-2), "none") == 0);
	plain->State = VoxClass::Waiting;
	Check("IsIdle", VoxClass::IsIdle(0) && !VoxClass::IsIdle(1));
	Check("IsIdle: outside the array is idle", VoxClass::IsIdle(-1) && VoxClass::IsIdle(6));
	plain->State = VoxClass::Idle;

	// Disable / Enable.
	VoxClass::DisableCount = 0;
	VoxClass::Enable();
	Check("Enable: never below none", VoxClass::DisableCount == 0);
	VoxClass::Disable();
	VoxClass::Disable();
	Check("Disable: counted", VoxClass::DisableCount == 2);
	VoxClass::Enable();
	Check("Enable: one less", VoxClass::DisableCount == 1);
	VoxClass::DisableCount = -4;
	VoxClass::Enable();
	Check("Enable: a negative count becomes none", VoxClass::DisableCount == 0);

	// Enqueue / FindQueued.
	InitQueues();
	VoxClass::Serial = 199;
	VoxClass::Enqueue(ready, static_cast<int>(VoxType::QueuedInterrupt), 0);
	VoxQueueNode * node = static_cast<VoxQueueNode *>(AudioListNode::First(&VoxClass::QueuedInterrupts));
	Check("Enqueue: a queued interrupt joins its queue", VoxClass::QueuedInterrupts.Count() == 1 && node != nullptr
		&& node->Vox == ready && node->Type == 3 && node->Priority == 0 && node->Serial == 99 && VoxClass::Serial == 200
		&& ready->State == VoxClass::Waiting);
	VoxClass::Enqueue(queue, static_cast<int>(VoxType::Queue), 2);
	VoxClass::Enqueue(plain, static_cast<int>(VoxType::Queue), 2);
	node = static_cast<VoxQueueNode *>(AudioListNode::First(&VoxClass::PriorityQueues[2]));
	Check("Enqueue: a Queue request joins the queue of its priority, at the end", VoxClass::PriorityQueues[2].Count() == 2
		&& node != nullptr && node->Vox == queue && node->Serial == 0 && static_cast<VoxQueueNode *>(node->Next)->Vox == plain);
	VoxClass::Enqueue(interrupt, static_cast<int>(VoxType::Standard), 3);
	Check("Enqueue: a critical request joins the critical queue", VoxClass::Criticals.Count() == 1
		&& interrupt->State == VoxClass::Waiting);
	// Any other request is dropped while the two queues hold something.
	VoxClass::Enqueue(standard, static_cast<int>(VoxType::Standard), 1);
	Check("Enqueue: dropped while the queues are busy", VoxClass::Reserved == nullptr && standard->State == VoxClass::Idle);

	Check("FindQueued: in the critical queue", VoxClass::FindQueued(interrupt) != nullptr
		&& VoxClass::FindQueued(interrupt)->Vox == interrupt);
	Check("FindQueued: in a priority queue", VoxClass::FindQueued(plain) != nullptr && VoxClass::FindQueued(plain)->Priority == 2);
	Check("FindQueued: in the queued-interrupt queue", VoxClass::FindQueued(ready) != nullptr
		&& VoxClass::FindQueued(ready)->Type == 3);
	Check("FindQueued: not waiting", VoxClass::FindQueued(standard) == nullptr && VoxClass::FindQueued(nullptr) == nullptr);

	// ClearQueues.
	VoxClass::QueuesReady = 0;
	VoxClass::ClearQueues();
	Check("ClearQueues: nothing until the queues are set up", VoxClass::Criticals.Count() == 1);
	VoxClass::QueuesReady = 1;
	VoxClass::ClearQueues();
	Check("ClearQueues: every queue empty, every announcement idle", AllEmpty() && ready->State == VoxClass::Idle
		&& queue->State == VoxClass::Idle && plain->State == VoxClass::Idle && interrupt->State == VoxClass::Idle);

	// The reserved request.
	VoxClass::Enqueue(standard, static_cast<int>(VoxType::Standard), 1);
	VoxQueueNode * const firstReserved = VoxClass::Reserved;
	Check("Enqueue: with both queues empty the request is reserved", firstReserved != nullptr && firstReserved->Vox == standard
		&& standard->State == VoxClass::Waiting && firstReserved->Next == firstReserved);
	Check("FindQueued: the reserved request", VoxClass::FindQueued(standard) == firstReserved);
	VoxClass::Enqueue(plain, static_cast<int>(VoxType::Interrupt), 1);
	Check("Enqueue: the same priority does not replace it", VoxClass::Reserved == firstReserved && plain->State == VoxClass::Idle);
	VoxClass::Enqueue(interrupt, static_cast<int>(VoxType::Interrupt), 2);
	Check("Enqueue: a higher priority replaces it", VoxClass::Reserved != firstReserved && VoxClass::Reserved->Vox == interrupt);
	// Quirk: the replaced announcement stays Waiting and its node is not
	// freed (the test frees it).
	Check("Enqueue: the replaced announcement keeps its Waiting state", standard->State == VoxClass::Waiting);
	delete firstReserved;
	standard->State = VoxClass::Idle;
	VoxClass::ClearQueues();
	Check("ClearQueues: the reserved request goes too", VoxClass::Reserved == nullptr && interrupt->State == VoxClass::Idle);

	// SilenceIndex.
	VoxClass::Enqueue(queue, static_cast<int>(VoxType::Queue), 0);
	VoxClass::Enqueue(queue, static_cast<int>(VoxType::Queue), 3);
	VoxClass::Enqueue(queue, static_cast<int>(VoxType::QueuedInterrupt), 1);
	VoxClass::Enqueue(plain, static_cast<int>(VoxType::Queue), 3);
	VoxClass::SilenceIndex(-1);
	VoxClass::SilenceIndex(6);
	Check("SilenceIndex: nothing for an index outside the array", VoxClass::PriorityQueues[3].Count() == 2);
	VoxClass::SilenceIndex(2);
	Check("SilenceIndex: every request for the announcement goes", VoxClass::PriorityQueues[0].Count() == 0
		&& VoxClass::PriorityQueues[3].Count() == 1 && VoxClass::QueuedInterrupts.Count() == 0
		&& queue->State == VoxClass::Idle && plain->State == VoxClass::Waiting);
	VoxClass::ClearQueues();
	VoxClass::Enqueue(standard, static_cast<int>(VoxType::Standard), 1);
	VoxClass::SilenceIndex(4);
	Check("SilenceIndex: the reserved request too", VoxClass::Reserved == nullptr && standard->State == VoxClass::Idle);

	// Stop / Reset, with a stream.
	static AudioChannelTag channel;
	channel.Driver = &Driver();
	channel.Flags = 1;
	static AudioStream stream;
	stream.Channel = &channel;
	VoxClass::Stream = &stream;
	int const stopsBefore = Stops;
	VoxClass::Current = ready;
	ready->State = VoxClass::Playing;
	VoxClass::Enqueue(plain, static_cast<int>(VoxType::Queue), 1);
	VoxClass::Stop(false);
	Check("Stop: the current announcement is idle and forgotten, the stream halted", VoxClass::Current == nullptr
		&& ready->State == VoxClass::Idle && Stops == stopsBefore + 1);
	Check("Stop(false): the queues stay", VoxClass::PriorityQueues[1].Count() == 1);
	VoxClass::Stop(true);
	Check("Stop(true): the queues are cleared", AllEmpty() && plain->State == VoxClass::Idle && Stops == stopsBefore + 2);
	VoxClass::Current = queue;
	queue->State = VoxClass::Playing;
	VoxClass::Enqueue(plain, static_cast<int>(VoxType::Queue), 1);
	VoxClass::PauseCount = 3;
	VoxClass::DisableCount = 2;
	VoxClass::Reset();
	Check("Reset: stopped, cleared, the counts start over", VoxClass::Current == nullptr && queue->State == VoxClass::Idle
		&& AllEmpty() && VoxClass::PauseCount == 0 && VoxClass::DisableCount == 0 && Stops == stopsBefore + 3);
	VoxClass::Stream = nullptr;
	VoxClass::Stop(false);
	Check("Stop: no stream, no halt", Stops == stopsBefore + 3);

	// Pause / Resume.
	VoxClass::PauseCount = 0;
	VoxClass::Resume();
	Check("Resume: never below none", VoxClass::PauseCount == 0);
	VoxClass::Pause();
	Check("Pause: counted without a stream", VoxClass::PauseCount == 1);
	VoxClass::Stream = &stream;
	stream.Flags = 1;
	stream.PauseCount = 0;
	VoxClass::Pause();
	Check("Pause: the stream pauses", VoxClass::PauseCount == 2 && stream.PauseCount == 1 && stream.Flags == 2);
	VoxClass::Resume();
	Check("Resume: the stream resumes", VoxClass::PauseCount == 1 && stream.PauseCount == 0 && stream.Flags == 1);
	VoxClass::Resume();
	Check("Resume: back to none", VoxClass::PauseCount == 0);
	VoxClass::Stream = nullptr;

	// The second stream.
	AudioStream::Instance = nullptr;
	int const stops = Stops;
	VoxClass::HaltSecondStream();
	VoxClass::PauseSecondStream();
	VoxClass::ResumeSecondStream();
	Check("second stream: nothing without one", Stops == stops);
	static AudioStream other;
	other.Channel = &channel;
	other.Flags = 1;
	channel.Flags = 1;
	AudioStream::Instance = &other;
	VoxClass::PauseSecondStream();
	Check("PauseSecondStream", other.PauseCount == 1 && other.Flags == 2);
	VoxClass::ResumeSecondStream();
	Check("ResumeSecondStream", other.PauseCount == 0 && other.Flags == 1);
	VoxClass::HaltSecondStream();
	Check("HaltSecondStream", Stops == stops + 1);
	AudioStream::Instance = nullptr;

	VoxClass::QueuesReady = 0;
	delete ready;
	delete plain;
	delete queue;
	delete interrupt;
	delete standard;
	delete missing;
	Check("the announcements are gone", VoxClass::Array.Count == 0);
}

} // namespace

int main()
{
	Game::AudioGetTimeCallback = &Clock;
	TestChannelAndStream();
	TestVoc();
	TestVox();
	Game::AudioGetTimeCallback = nullptr;

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
