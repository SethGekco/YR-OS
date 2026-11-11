#include "audio/voxclass.h"

#include "audio/audiostream.h"
#include "ini/iniclass.h"
#include "platform/stricmp.h"
#include "runtime/fpu.h"

#include <cstring>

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
	return true;
}

// gamemd 0x753380 VoxClass::GetFilename()
char const * VoxClass::GetFilename() const
{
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
