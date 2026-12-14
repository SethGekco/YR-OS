#include "audio/voxclass.h"

#include "audio/audiocontroller.h"
#include "audio/audiostream.h"
#include "game/game.h"
#include "ini/iniclass.h"
#include "library/alpha2.h"
#include "library/alpha7.h"
#include "library/gamma1.h"
#include "library/gamma4.h"
#include "library/library.h"
#include "platform/com.h"
#include "platform/stricmp.h"
#include "runtime/fpu.h"
#include "theme/themeclass.h"

#include <cstdio>

#include <cstring>

// gamemd 0x752210 VoxClass::Array initializer (?)
// gamemd 0x752250 VoxClass::Array exit routine (?)
// (The exit routine is the destructor in line: VectorClass's vtable
// stored, owned storage freed, Items cleared, IsAllocated and Capacity 0.)
DynamicVectorClass<VoxClass *> VoxClass::Array; // 0xB1D4A0
int VoxClass::EVAIndex = 0;                     // 0xB1D4C8
AudioListNode VoxClass::QueuedInterrupts;       // 0xB1D3C8
AudioListNode VoxClass::Criticals;              // 0xB1D3F0
AudioListNode VoxClass::PriorityQueues[4];      // 0xB1D450
VoxQueueNode * VoxClass::Reserved = nullptr;    // 0xB1D4B8
int VoxClass::QueuesReady = 0;                  // 0xB1D4BC
int VoxClass::Serial = 0;                       // 0xB1D4C0
VoxClass * VoxClass::Current = nullptr;         // 0xB1D4C4
AudioStream * VoxClass::Stream = nullptr;       // 0xB1D4CC
long long VoxClass::Delay = 0;                  // 0xB1D4D0
int VoxClass::DisableCount = 0;                 // 0xB1D3D8
int VoxClass::PauseCount = 0;                   // 0xB1D428
int VoxClass::CurrentType = 0;                  // 0xB1D3B8
int VoxClass::CurrentPriority = 0;              // 0xB1D3E0
int VoxClass::TauntsOff = 0;                    // 0xB1D480
int VoxClass::VolumeLevel = 0xFF;               // 0x846614

// gamemd 0x752CB0 VoxClass::VoxClass(char*)
VoxClass::VoxClass(char const * name)
{
	Volume = 1.0f;
	// strcpy in the executable; bounded here.
	std::strncpy(Name, name, sizeof Name - 1);
	Name[sizeof Name - 1] = '\0';
	Yuri[0] = '\0';
	Russian[0] = '\0';
	Allied[0] = '\0';
	Priority = VoxPriority::Normal;
	Type = VoxType::Standard;
	State = Idle;
	Array.AddItem(this); // inlined in the executable
}

// gamemd 0x752D60 VoxClass::~VoxClass()
VoxClass::~VoxClass()
{
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	VoxClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		--Array.Count;
		for (int i = index; i < Array.Count; ++i) {
			Array.Items[i] = Array.Items[i + 1];
		}
	}
}

// gamemd 0x752DB0 VoxClass::LoadFromINI(CCINIClass*)
bool VoxClass::LoadFromINI(INIClass * ini)
{
	ini->Reset();
	Volume = 1.0f;
	if (ini->GetSection(Name) == nullptr) {
		return false;
	}
	Volume = FPU::Chop_To_Float(ini->ReadDouble(Name, "Volume", static_cast<double>(Volume)));

	char buffer[500];
	ini->ReadString(Name, "Type", "", buffer, sizeof buffer);
	if (buffer[0] != '\0') {
		if (Platform_Stricmp(buffer, "QUEUE") == 0) {
			Type = VoxType::Queue;
		} else if (Platform_Stricmp(buffer, "STANDARD") == 0) {
			Type = VoxType::Standard;
		} else if (Platform_Stricmp(buffer, "INTERRUPT") == 0) {
			Type = VoxType::Interrupt;
		} else if (Platform_Stricmp(buffer, "QUEUED_INTERRUPT") == 0) {
			Type = VoxType::QueuedInterrupt;
		}
	}
	ini->ReadString(Name, "Priority", "", buffer, sizeof buffer);
	if (buffer[0] != '\0') {
		if (Platform_Stricmp(buffer, "LOW") == 0) {
			Priority = VoxPriority::Low;
		} else if (Platform_Stricmp(buffer, "NORMAL") == 0) {
			Priority = VoxPriority::Normal;
		} else if (Platform_Stricmp(buffer, "IMPORTANT") == 0) {
			Priority = VoxPriority::Important;
		} else if (Platform_Stricmp(buffer, "CRITICAL") == 0) {
			Priority = VoxPriority::Critical;
		}
	}
	ini->ReadString(Name, "Yuri", "", buffer, sizeof buffer);
	std::strncpy(Yuri, buffer, 9);
	Yuri[8] = '\0';
	ini->ReadString(Name, "Russian", "", buffer, sizeof buffer);
	std::strncpy(Russian, buffer, 9);
	Russian[8] = '\0';
	ini->ReadString(Name, "Allied", "", buffer, sizeof buffer);
	std::strncpy(Allied, buffer, 9);
	Allied[8] = '\0';
	if constexpr (Library::Points) {
		// LIBRARY Alpha7 Fourth (CE): the fourth side's.
		Library::Alpha7::Read_Eva(Name, ini);
		// LIBRARY Gamma4 EVA types (Ares 0.4): the new voices' files.
		Library::Gamma4::Read_Eva(Name, ini);
	}
	return true;
}

// gamemd 0x753380 VoxClass::GetFilename()
char const * VoxClass::GetFilename() const
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma4 [Side] EVA.Tag= (Ares 0.4): the side's voice.
		if (char const * const own = Library::Gamma4::Eva_File(this, EVAIndex)) {
			return own;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha7 Fourth (CE): side 3's; Beta3 SideName= (NPatch
		// AE): sides 3 to 5's.
		if (EVAIndex >= 3) {
			if (char const * const fourth = Library::Alpha7::Fourth_Eva(Name, EVAIndex)) {
				return fourth;
			}
		}
	}
	if (EVAIndex == 0) {
		return Allied;
	}
	return EVAIndex == 1 ? Russian : Yuri;
}

// gamemd 0x753250 VoxClass::FindIndex(char const *) (?)
int VoxClass::FindIndex(char const * name)
{
	if (name == nullptr) {
		return -1;
	}
	// The count is read again every step.
	for (int i = 0; i < Array.Count; ++i) {
		if (Platform_Stricmp(name, Array.Items[i]->Name) == 0) {
			return i;
		}
	}
	return -1;
}

// gamemd 0x7532D0 VoxClass::Find(char const *) (?)
VoxClass * VoxClass::Find(char const * name)
{
	if (name == nullptr || Platform_Stricmp(name, "<none>") == 0) { // 0x817474
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) {
		if (Platform_Stricmp(name, Array.Items[i]->Name) == 0) {
			return Array.Items[i];
		}
	}
	return nullptr;
}

// gamemd 0x753330 VoxClass::GetName(int)
char const * VoxClass::GetName(int index)
{
	// Only -1 and the upper end are tested in the executable.
	if (index < 0 || index >= Array.Count) {
		return "<none>"; // 0x817474
	}
	return Array.Items[index]->Name;
}

// gamemd 0x752460 VoxClass::GetNameOrNone(int) (?)
char const * VoxClass::GetNameOrNone(int index)
{
	if (index != -1 && index >= 0 && index < Array.Count) {
		return Array.Items[index]->Name;
	}
	return "none"; // 0x817694
}

// gamemd 0x7532A0 VoxClass::IsIdle(int) (?)
bool VoxClass::IsIdle(int index)
{
	if (index >= 0 && index < Array.Count) {
		return Array.Items[index]->State == Idle;
	}
	return true;
}

// gamemd 0x7534E0 VoxClass::SetEVAIndex(int) (?)
void VoxClass::SetEVAIndex(int index)
{
	EVAIndex = index == -1 ? 0 : index;
}

// gamemd 0x753350 VoxClass::IndexOf(VoxClass const *) (?)
int VoxClass::IndexOf(VoxClass const * vox)
{
	// A __fastcall static (`vox` in ECX); the count is read once.
	int const count = Array.Count; // 0xB1D4B0
	for (int i = 0; i < count; ++i) {
		if (Array.Items[i] == vox) { // 0xB1D4A4
			return i;
		}
	}
	return -1;
}

// gamemd 0x7533A0 VoxClass::ReturnTrue() (?)
bool VoxClass::ReturnTrue()
{
	return true; // mov al, 1; ret
}

// gamemd 0x753520 VoxClass::DisableTaunts() (?)
void VoxClass::DisableTaunts()
{
	if (AudioStream::Instance != nullptr) { // 0xB1D4D8
		++TauntsOff; // 0xB1D480
	}
}

// gamemd 0x753540 VoxClass::EnableTaunts() (?)
void VoxClass::EnableTaunts()
{
	if (AudioStream::Instance == nullptr) { // 0xB1D4D8
		return;
	}
	// Unlike Enable, the count is not tested first: it goes down, and
	// back to 0 from below.
	--TauntsOff;
	if (TauntsOff < 0) {
		TauntsOff = 0;
	}
}

// gamemd 0x753570 VoxClass::Disable() (?)
void VoxClass::Disable()
{
	++DisableCount;
}

// gamemd 0x753580 VoxClass::Enable() (?)
void VoxClass::Enable()
{
	if (DisableCount != 0) {
		--DisableCount;
		if (DisableCount < 0) {
			DisableCount = 0;
		}
	}
}

namespace {

// Empties one queue: every node out of the ring, its announcement idle,
// the node freed.
void Drain(AudioListNode & queue)
{
	while (AudioListNode * const first = AudioListNode::First(&queue)) {
		VoxQueueNode * const node = static_cast<VoxQueueNode *>(first);
		node->Remove();
		node->Vox->State = VoxClass::Idle;
		delete node;
	}
}

} // namespace

// gamemd 0x752370 VoxClass::ClearQueues() (?)
void VoxClass::ClearQueues()
{
	if (QueuesReady == 0) {
		return;
	}
	if (Reserved != nullptr) {
		Reserved->Vox->State = Idle;
		delete Reserved;
		Reserved = nullptr;
	}
	Drain(Criticals);
	Drain(QueuedInterrupts);
	for (AudioListNode & queue : PriorityQueues) {
		Drain(queue);
	}
}

// gamemd 0x752590 VoxClass::Enqueue(VoxClass *, int, int) (?)
void VoxClass::Enqueue(VoxClass * vox, int type, int priority)
{
	VoxQueueNode * const node = new VoxQueueNode;
	node->InitNode();
	node->Vox = vox;
	node->Priority = priority;
	node->Type = type;
	node->Serial = Serial % 100;
	++Serial;
	vox->State = Waiting;
	if (type == static_cast<int>(VoxType::QueuedInterrupt)) {
		QueuedInterrupts.AddTail(node);
		return;
	}
	if (type == static_cast<int>(VoxType::Queue)) {
		// The priority indexes the four heads unchecked in the
		// executable; one outside them is dropped here.
		if (priority >= 0 && priority < 4) {
			PriorityQueues[priority].AddTail(node);
		} else {
			vox->State = Idle;
			delete node;
		}
		return;
	}
	if (priority == static_cast<int>(VoxPriority::Critical)) {
		Criticals.AddTail(node);
		return;
	}
	// Both queues empty (each head's Prev is the head itself), and no
	// reserved request of this priority or above.
	if (QueuedInterrupts.Prev == &QueuedInterrupts && Criticals.Prev == &Criticals
		&& (Reserved == nullptr || Reserved->Priority < priority)) {
		// Quirk kept: the old reserved node is neither freed nor is its
		// announcement set idle.
		Reserved = node;
		return;
	}
	vox->State = Idle;
	delete node;
}

// gamemd 0x752680 VoxClass::FindQueued(VoxClass const *) (?)
VoxQueueNode * VoxClass::FindQueued(VoxClass const * vox)
{
	auto const search = [vox](AudioListNode & queue) -> VoxQueueNode * {
		for (AudioListNode * node = AudioListNode::First(&queue); node != nullptr; node = AudioListNode::Next_(node)) {
			if (static_cast<VoxQueueNode *>(node)->Vox == vox) {
				return static_cast<VoxQueueNode *>(node);
			}
		}
		return nullptr;
	};
	if (VoxQueueNode * const found = search(Criticals)) {
		return found;
	}
	if (Reserved != nullptr && Reserved->Vox == vox) {
		return Reserved;
	}
	for (int priority = 3; priority >= 0; --priority) {
		if (VoxQueueNode * const found = search(PriorityQueues[priority])) {
			return found;
		}
	}
	return search(QueuedInterrupts);
}

// gamemd 0x7529A0 VoxClass::Stop(bool) (?)
void VoxClass::Stop(bool clearQueues)
{
	if (Current != nullptr) {
		Current->State = Idle;
		Current = nullptr;
	}
	if (Stream != nullptr) {
		Stream->Halt();
	}
	if (clearQueues) {
		ClearQueues();
	}
}

// gamemd 0x7535D0 VoxClass::Reset() (?)
void VoxClass::Reset()
{
	if (Current != nullptr) {
		Current->State = Idle;
		Current = nullptr;
	}
	if (Stream != nullptr) {
		Stream->Halt();
	}
	ClearQueues();
	PauseCount = 0;
	DisableCount = 0;
}

// gamemd 0x752A40 VoxClass::SilenceIndex(int)
void VoxClass::SilenceIndex(int index)
{
	if (index < 0 || index >= Array.Count) {
		return;
	}
	VoxClass * const vox = Array.Items[index];
	while (VoxQueueNode * const node = FindQueued(vox)) {
		// A node in a ring (its Prev is not itself) leaves it; the
		// reserved one is in none.
		if (node->Prev != node) {
			node->Remove();
		}
		if (node == Reserved) {
			Reserved = nullptr;
		}
		node->Vox->State = Idle;
		delete node;
	}
}

// gamemd 0x7535B0 VoxClass::Pause() (?)
void VoxClass::Pause()
{
	if (Stream != nullptr) {
		Stream->Pause();
	}
	++PauseCount;
}

// gamemd 0x753620 VoxClass::Resume() (?)
void VoxClass::Resume()
{
	if (Stream != nullptr) {
		Stream->Resume();
	}
	if (PauseCount != 0) {
		--PauseCount;
		if (PauseCount < 0) {
			PauseCount = 0;
		}
	}
}

// gamemd 0x752CA0 VoxClass::HaltSecondStream() (?)
void VoxClass::HaltSecondStream()
{
	if (AudioStream::Instance != nullptr) {
		AudioStream::Instance->Halt();
	}
}

// gamemd 0x753500 VoxClass::PauseSecondStream() (?)
void VoxClass::PauseSecondStream()
{
	if (AudioStream::Instance != nullptr) {
		AudioStream::Instance->Pause();
	}
}

// gamemd 0x753510 VoxClass::ResumeSecondStream() (?)
void VoxClass::ResumeSecondStream()
{
	if (AudioStream::Instance != nullptr) {
		AudioStream::Instance->Resume();
	}
}

// gamemd 0x752290 VoxClass::Init() (?)
bool VoxClass::Init()
{
	DisableCount = 0;
	PauseCount = 0;
	for (AudioListNode & queue : PriorityQueues) {
		queue.InitHead();
	}
	Criticals.InitHead();
	QueuedInterrupts.InitHead();
	Reserved = nullptr;
	QueuesReady = 1;
	if (Stream == nullptr) {
		Stream = AudioStream::Create(Audio::GetDevice(), 3000);
		if (Stream == nullptr) {
			return false;
		}
	}
	Stream->SetName("EVA Stream"); // 0x84667C
	Stream->SetChannel94(reinterpret_cast<std::intptr_t>(Audio::SpeechLevels));
	Stream->SetChannel9C(reinterpret_cast<std::intptr_t>(Audio::SpeechLevels2));
	return true;
}

// gamemd 0x752340 VoxClass::Shutdown() (?)
void VoxClass::Shutdown()
{
	ClearQueues();
	if (Stream != nullptr) {
		Stream->Halt();
		Stream->Destroy();
		Stream = nullptr;
	}
}

// gamemd 0x752AD0 VoxClass::InitTauntStream() (?)
bool VoxClass::InitTauntStream()
{
	if (AudioStream::Instance == nullptr) {
		AudioStream::Instance = AudioStream::Create(Audio::GetDevice(), 3000);
		if (AudioStream::Instance == nullptr) {
			return false;
		}
	}
	AudioStream::Instance->SetName("Taunt Stream"); // 0x846688
	// Quirk: the announcer's stream (0xB1D4CC), not the taunt stream, is
	// given the level sets; it is not tested for null in the executable.
	if (Stream != nullptr) {
		Stream->SetChannel94(reinterpret_cast<std::intptr_t>(Audio::SpeechLevels));
		Stream->SetChannel9C(reinterpret_cast<std::intptr_t>(Audio::SpeechLevels2));
	}
	TauntsOff = 0;
	return true;
}

// gamemd 0x752B40 VoxClass::ShutdownTauntStream() (?)
void VoxClass::ShutdownTauntStream()
{
	if (AudioStream::Instance != nullptr) {
		AudioStream::Instance->Halt();
		AudioStream::Instance->Destroy();
		AudioStream::Instance = nullptr;
	}
}

// gamemd 0x752B70 VoxClass::PlayTaunt(int) (?)
bool VoxClass::PlayTaunt(int code)
{
	if (AudioStream::Instance == nullptr || TauntsOff != 0) {
		return false;
	}
	int const number = code & 0xF;
	if (number < 1 || number > 8) {
		return false;
	}
	// By country: an arithmetic shift, then four bits.
	static char const * const formats[10] = {
		"taunts\\tauam%02i.wav", // 0x846770
		"taunts\\tauko%02i.wav", // 0x846758
		"taunts\\taufr%02i.wav", // 0x846740
		"taunts\\tauge%02i.wav", // 0x846728
		"taunts\\taubr%02i.wav", // 0x846710
		"taunts\\tauli%02i.wav", // 0x8466F8
		"taunts\\tauir%02i.wav", // 0x8466E0
		"taunts\\taucu%02i.wav", // 0x8466C8
		"taunts\\tauru%02i.wav", // 0x8466B0
		"taunts\\tauyu%02i.wav", // 0x846698
	};
	unsigned const country = static_cast<unsigned>(code >> 4) & 0xF;
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 File.Taunt= (Ares 0.1): the country's own.
		char own[0x104];
		if (Library::Gamma1::Taunt_Name(country, number, own, sizeof own)) {
			return AudioStream::Instance->PlayWAV(own, false);
		}
		// LIBRARY Alpha2 taunts (1.05): a new country's, tauCCXX.wav.
		char custom[20];
		if (Library::Alpha2::Taunt_Name(country, number, custom)) {
			return AudioStream::Instance->PlayWAV(custom, false);
		}
	}
	if (country > 9) {
		return false;
	}
	char fileName[20];
	std::snprintf(fileName, sizeof fileName, formats[country], number); // sprintf
	return AudioStream::Instance->PlayWAV(fileName, false);
}

// gamemd 0x7531A0 VoxClass::DeleteAll()
void VoxClass::DeleteAll()
{
	// Stop(true) (0x7529A0), inline.
	if (Current != nullptr) {
		Current->State = Idle;
		Current = nullptr;
	}
	if (Stream != nullptr) {
		Stream->Halt();
	}
	ClearQueues();
	// The first announcement is deleted (its destructor, inline, takes it
	// out of the array) until none is left.
	while (Array.Count > 0) {
		VoxClass * const vox = Array.Items[0];
		if (vox == nullptr) {
			// The executable passes a null entry over and looks at it
			// again, for ever.
			break;
		}
		delete vox;
	}
}

// gamemd 0x752760 VoxClass::PlayNext() (?)
void VoxClass::PlayNext()
{
	if (ThemeClass::MusicOff || !Audio::HasDevice() || Stream == nullptr || Stream->IsPlaying() != 0) {
		return;
	}
	// An unsigned 64-bit comparison: the clock must be past the due time.
	unsigned long long const due = static_cast<unsigned long long>(Stream->GetValue20()) + static_cast<unsigned long long>(Delay);
	if (!(Game::AudioGetTime() > due)) {
		return;
	}
	if (PauseCount != 0) {
		return;
	}
	if (Current != nullptr) {
		Current->State = Idle;
		Current = nullptr;
	}
	VoxQueueNode * node = static_cast<VoxQueueNode *>(AudioListNode::First(&QueuedInterrupts));
	if (node == nullptr) {
		node = static_cast<VoxQueueNode *>(AudioListNode::First(&Criticals));
	}
	if (node != nullptr) {
		node->Remove();
		if (Reserved != nullptr) {
			// Quirk: the reserved request's announcement stays Waiting.
			delete Reserved;
			Reserved = nullptr;
		}
	} else if (Reserved != nullptr) {
		node = Reserved;
		Reserved = nullptr;
	} else {
		for (int priority = 3; priority >= 0 && node == nullptr; --priority) {
			node = static_cast<VoxQueueNode *>(AudioListNode::First(&PriorityQueues[priority]));
		}
		if (node == nullptr) {
			return;
		}
		node->Remove();
	}
	VoxClass * const vox = node->Vox;
	int const type = node->Type;
	int const priority = node->Priority;
	delete node;
	if (vox == nullptr) {
		return;
	}
	vox->State = Idle;
	// strcpy and strcat into a 256-byte local; a file name is 8
	// characters at most.
	char fileName[0x100];
	std::strcpy(fileName, vox->GetFilename()); // inlined
	std::strcat(fileName, ".WAV");             // 0x844768
	if (Stream->PlayWAV(fileName, true)) {
		Delay = 500;
		Current = vox;
		CurrentType = type;
		CurrentPriority = priority;
		vox->State = Playing;
	}
}

// gamemd 0x752480 VoxClass::PlayIndex(int, int, int)
void VoxClass::PlayIndex(int index, int type, int priority)
{
	if (Stream == nullptr || index < 0 || index >= Array.Count || DisableCount != 0) {
		return;
	}
	VoxClass * const vox = Array.Items[index];
	if (vox == Current) {
		return;
	}
	if (type == -1) {
		type = static_cast<int>(vox->Type);
	}
	if (priority == -1) {
		priority = static_cast<int>(vox->Priority);
	}
	if (Current != nullptr && type == static_cast<int>(VoxType::Interrupt)) {
		Drain(QueuedInterrupts);
		// Stop(true) (0x7529A0), inline.
		if (Current != nullptr) {
			Current->State = Idle;
			Current = nullptr;
		}
		if (Stream != nullptr) {
			Stream->Halt();
		}
		ClearQueues();
		Delay = 0;
	}
	VoxQueueNode const * const queued = FindQueued(vox);
	if (queued == nullptr || queued->Type != type) {
		Enqueue(vox, type, priority);
	}
	PlayNext();
}

// gamemd 0x752700 VoxClass::Play(const char*, int, int)
void VoxClass::Play(char const * name, int type, int priority)
{
	if (name == nullptr) {
		return;
	}
	// FindIndex (0x753250), inline: the count is read again every step.
	int index = -1;
	for (int i = 0; i < Array.Count; ++i) {
		if (Platform_Stricmp(name, Array.Items[i]->Name) == 0) {
			index = i;
			break;
		}
	}
	PlayIndex(index, type, priority);
}

// gamemd 0x7529E0 VoxClass::IsBusy() (?)
bool VoxClass::IsBusy()
{
	PlayNext();
	if (Stream == nullptr) {
		return false;
	}
	// A queue is empty when its head's Prev is the head itself.
	if (Stream->IsPlaying() != 0 || QueuedInterrupts.Prev != &QueuedInterrupts || Criticals.Prev != &Criticals
		|| Reserved != nullptr) {
		return true;
	}
	for (AudioListNode const & queue : PriorityQueues) {
		if (queue.Prev != &queue) {
			return true;
		}
	}
	return false;
}

// gamemd 0x753000 VoxClass::ReadDialogList(INIClass *) (?)
void VoxClass::ReadDialogList(INIClass * ini)
{
	static char const section[] = "DialogList"; // 0x8467D4
	if (ini->GetSection(section) == nullptr) {
		return;
	}
	int const count = ini->GetKeyCount(section);
	for (int i = 0; i < count; ++i) {
		char name[200];
		if (ini->ReadString(section, ini->GetKeyName(section, i), "", name, sizeof name) == 0) {
			continue;
		}
		// Find (0x7532D0 without the "<none>" test), inline.
		VoxClass * vox = nullptr;
		for (int j = 0; j < Array.Count; ++j) {
			if (Platform_Stricmp(name, Array.Items[j]->Name) == 0) {
				vox = Array.Items[j];
				break;
			}
		}
		if (vox == nullptr) {
			// The constructor (0x752CB0), inline. (A failed operator new
			// goes on to LoadFromINI with a null object in the
			// executable.)
			vox = new VoxClass(name);
		}
		vox->LoadFromINI(ini);
	}
}

// gamemd 0x7533B0 VoxClass::Save(IStream *) (?)
long VoxClass::Save(IStream * stream)
{
	unsigned marker = 0x566F7853; // "SxoV"
	long result = stream->Write(&marker, 4, nullptr);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	marker = 0x566F7845; // "ExoV"
	return stream->Write(&marker, 4, nullptr);
}

// gamemd 0x7533F0 VoxClass::Load(IStream *) (?)
long VoxClass::Load(IStream * stream)
{
	// Stop(true) (0x7529A0), inline.
	if (Current != nullptr) {
		Current->State = Idle;
		Current = nullptr;
	}
	if (Stream != nullptr) {
		Stream->Halt();
	}
	ClearQueues();
	unsigned marker = 0;
	long result = stream->Read(&marker, 4, nullptr);
	if (static_cast<int>(result) < 0 || marker != 0x566F7853) { // "SxoV"
		return result;
	}
	result = stream->Read(&marker, 4, nullptr);
	while (static_cast<int>(result) >= 0) {
		if (marker == 0x566F7845) { // "ExoV"
			return result;
		}
		if (marker != 0x566F7849) { // "IxoV"
			return static_cast<long>(static_cast<int>(0x80004005u));
		}
		int record[3] = {}; // index, type, priority
		result = stream->Read(record, 12, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
		if (Stream != nullptr && record[0] >= 0 && record[0] < Array.Count) {
			Enqueue(Array.Items[record[0]], record[1], record[2]);
		}
		result = stream->Read(&marker, 4, nullptr);
	}
	return result;
}

// gamemd 0x752AB0 VoxClass::SetVolumeLevel(int) (?)
void VoxClass::SetVolumeLevel(int level)
{
	VolumeLevel = level;
	if (level >= 0xFF) {
		VolumeLevel = 0xFF;
	}
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for VoxClass *: each is a template
// body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x753910 VectorClass<VoxClass *>::~VectorClass() (deleting)
// gamemd 0x753960 DynamicVectorClass<VoxClass *>::~DynamicVectorClass() (deleting)
template VectorClass<VoxClass *>::~VectorClass();
// gamemd 0x7536B0 VectorClass<VoxClass *>::operator==(VectorClass<VoxClass *> const &) const
template bool VectorClass<VoxClass *>::operator==(VectorClass<VoxClass *> const &) const;
// gamemd 0x7536F0 VectorClass<VoxClass *>::SetCapacity(int, VoxClass * *)
template bool VectorClass<VoxClass *>::SetCapacity(int, VoxClass * *);
// gamemd 0x753830 DynamicVectorClass<VoxClass *>::SetCapacity(int, VoxClass * *)
template bool DynamicVectorClass<VoxClass *>::SetCapacity(int, VoxClass * *);
// gamemd 0x7537A0 VectorClass<VoxClass *>::Clear()
template void VectorClass<VoxClass *>::Clear();
// gamemd 0x753650 DynamicVectorClass<VoxClass *>::Clear()
template void DynamicVectorClass<VoxClass *>::Clear();
// gamemd 0x7537D0 VectorClass<VoxClass *>::FindItemIndex(VoxClass * const &) const
template int VectorClass<VoxClass *>::FindItemIndex(VoxClass * const &) const;
// gamemd 0x7538E0 DynamicVectorClass<VoxClass *>::FindItemIndex(VoxClass * const &) const
template int DynamicVectorClass<VoxClass *>::FindItemIndex(VoxClass * const &) const;
// gamemd 0x753810 VectorClass<VoxClass *>::GetItemIndex(VoxClass * const *) const
// gamemd 0x753680 VectorClass<VoxClass *>::GetItemIndex(VoxClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<VoxClass *>::GetItemIndex(VoxClass * const *) const;
// gamemd 0x7536A0 VectorClass<VoxClass *>::GetItem(int) const
template VoxClass * VectorClass<VoxClass *>::GetItem(int) const;
