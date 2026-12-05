#include "audio/vocclass.h"

#include "audio/audiocontroller.h"
#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "platform/stricmp.h"
#include "runtime/fpu.h"
#include "tactical/tacticalclass.h"

#include <new>

DynamicVectorClass<VocClass *> & VocClass::Array = InitialValues::VocClass_Array; // 0xB1D378
bool VocClass::VoicesEnabled = true; // 0x8464AC

namespace {

// 0xB1D310: this file's copy of the "no cell" pair.
CellStruct const NoCell{InitialValues::g_b1d310, InitialValues::g_b1d312};

} // namespace

// gamemd 0x750380 VocClass::VocClass(char const *) (?)
VocClass::VocClass(char const * name)
{
	EventClass = nullptr;
	Array.AddItem(this); // inlined in the executable
	EventClass = AudioEventClassTag::FindOrCreate(name);
}

// gamemd 0x7503F0 VocClass::~VocClass() (?)
VocClass::~VocClass()
{
	// Takes the sound out of Array: the search (slot 4, FindItemIndex)
	// and RemoveItem's body in line. EventClass is not touched.
	VocClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		--Array.Count;
		for (int i = index; i < Array.Count; ++i) {
			Array.Items[i] = Array.Items[i + 1];
		}
	}
}

// gamemd 0x7515F0 VocClass::HasEventClass() const (?)
bool VocClass::HasEventClass() const
{
	return EventClass != nullptr;
}

// gamemd 0x751600 VocClass::GetName() const (?)
char const * VocClass::GetName() const
{
	// A tail jump to AudioEventClassTag::GetName (0x405170).
	return EventClass != nullptr ? EventClass->GetName() : "Invalid Voc"; // 0x846574
}

// gamemd 0x7518A0 VocClass::BindController(AudioController *, int) (?)
void VocClass::BindController(AudioController * controller, int index)
{
	// A __fastcall: `controller` in ECX, `index` in EDX. Nothing for an
	// index outside Array; the entry is not checked for null.
	if (index < 0 || index >= Array.Count) {
		return;
	}
	controller->SetEvent(nullptr, Array.Items[index]->EventClass); // 0x4060F0
}

// gamemd 0x750FF0 VocTrackedSound::Pause() (?)
void VocTrackedSound::Pause()
{
	++PauseCount; // +0x30
	if (AudioEventTag * const event = Controller.GetEvent()) { // +0x0C; 0x406130
		event->Pause(); // 0x4053E0, a tail jump
	}
}

// gamemd 0x751010 VocTrackedSound::Resume() (?)
void VocTrackedSound::Resume()
{
	if (PauseCount == 0) {
		return;
	}
	--PauseCount;
	if (PauseCount < 0) {
		PauseCount = 0;
	}
	if (AudioEventTag * const event = Controller.GetEvent()) {
		event->Resume(); // 0x405430, a tail jump
	}
}

// gamemd 0x7514D0 VocClass::FindIndex(const char*)
int VocClass::FindIndex(char const * name)
{
	if (name == nullptr) {
		return -1;
	}
	// The count is read again every step.
	for (int i = 0; i < Array.Count; ++i) {
		AudioEventClassTag const * const type = Array.Items[i]->EventClass;
		char const * const known = type != nullptr ? type->GetName() : "Invalid Voc"; // 0x846574
		if (Platform_Stricmp(name, known) == 0) {
			return i;
		}
	}
	return -1;
}

// gamemd 0x750AC0 VocClass::VolumeAt(CoordStruct const &, int *, AudioEventClassTag *) (?)
float VocClass::VolumeAt(CoordStruct const & coords, int * panning, AudioEventClassTag * type)
{
	// Converted from the disassembly (the pseudocode loses the x87 stack).
	// The position arrives in ECX, the panning's address in EDX, the type
	// on the stack. Every store to a stack float is kept as one.
	*panning = 0;
	float volume = 0.0f;
	float const halfWidth = FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(DSurface::ViewBounds.Width), 0.5));   // 0x886FA8
	float const halfHeight = FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(DSurface::ViewBounds.Height), 0.5)); // 0x886FAC
	float const width = FPU::Chop_To_Float(FPU::Chop_Add(halfWidth, halfWidth));
	// Range * 60 in wrapping integer arithmetic, then to a float.
	int const reach = static_cast<int>(static_cast<unsigned>(type->GetRange()) * 60u);
	float const range = FPU::Chop_To_Float(static_cast<double>(reach));
	unsigned const flags = type->GetType();

	if ((flags & AudioEventClassTag::TypeShroud) != 0) {
		// The cell under the position: each coordinate over 256, rounded
		// toward zero, cut to a word.
		CellStruct const cell{
			static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8),
			static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8)};
		if (cell.X == NoCell.X && cell.Y == NoCell.Y) {
			return 0.0f;
		}
		CellClass const * const under = MapClass::Instance.GetCellAt(cell);
		if ((under->AltFlags & (static_cast<unsigned>(AltCellFlag::Mapped) | static_cast<unsigned>(AltCellFlag::NoFog))) == 0) {
			return 0.0f;
		}
	}

	Point2D client{};
	TacticalClass::Instance->CoordsToClient(&coords, &client);

	// The signed horizontal offset is kept (as a float) for the panning;
	// its truncated magnitude and the vertical one are the distances.
	double const offsetX = FPU::Chop_Subtract(static_cast<double>(client.X), halfWidth);
	float offset = FPU::Chop_To_Float(offsetX);
	int truncated = FPU::Ftol(offsetX);
	if (truncated < 0) {
		truncated = static_cast<int>(0u - static_cast<unsigned>(truncated));
	}
	float distanceX = FPU::Chop_To_Float(static_cast<double>(truncated));
	truncated = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(client.Y), halfHeight));
	if (truncated < 0) {
		truncated = static_cast<int>(0u - static_cast<unsigned>(truncated));
	}
	double distanceY = static_cast<double>(truncated); // stays on the x87 stack
	if ((flags & AudioEventClassTag::TypeLocal) == 0) {
		double const insideX = FPU::Chop_Subtract(distanceX, halfWidth);
		distanceX = FPU::Chop_To_Float(insideX);
		distanceY = FPU::Chop_Subtract(distanceY, halfHeight);
		if (insideX < 0.0) {
			distanceX = 0.0f;
		}
		if (distanceY < 0.0) {
			distanceY = 0.0;
		}
	}
	float const doubledY = FPU::Chop_To_Float(FPU::Chop_Add(distanceY, distanceY));

	if (distanceX < range && doubledY < range && range > 0.0f) {
		float const farther = distanceX > doubledY ? distanceX : doubledY;
		volume = FPU::Chop_To_Float(FPU::Chop_Divide(FPU::Chop_Subtract(range, farther), range));
	}
	if ((flags & AudioEventClassTag::TypeGlobal) != 0 && type->GetMinVolume() > volume) {
		volume = type->GetMinVolume(); // asked a second time
	}
	if (static_cast<double>(volume) < 0.05) { // the double at 0x7E8AE8
		return 0.0f;
	}

	if (offset < -width) {
		offset = -width;
	} else if (offset > width) {
		offset = width;
	}
	// offset * 8192 / width + 8192, truncated. A view of no width divides
	// by zero on the x87 too: the result is whatever _ftol makes of an
	// infinity or a NaN (0).
	*panning = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Divide(FPU::Chop_Multiply(offset, 8192.0), width), 8192.0));
	return volume;
}

// gamemd 0x7509E0 VocClass::PlayAt(int, const CoordStruct&, AudioController*)
AudioEventTag * VocClass::PlayAt(int index, CoordStruct const & coords, AudioController * controller)
{
	if (!VoicesEnabled) {
		return nullptr;
	}
	AudioEventTag * event = nullptr;
	AudioEventClassTag * type = nullptr;
	if (index >= 0 && index < Array.Count) {
		type = Array.Items[index]->EventClass; // the entry is not checked for null
	}
	if (controller != nullptr) {
		event = controller->GetEvent();
		if (event != nullptr && AudioController::GetEventType(event) != type) {
			event->Stop();
			event = nullptr;
		}
	}
	if (type != nullptr) {
		int panning = 0;
		float const volume = VolumeAt(coords, &panning, type);
		if (volume > 0.0f) {
			// volume * 16384 truncated, anything not below 0x4000
			// (unsigned) is 0x4000.
			unsigned level = static_cast<unsigned>(FPU::Ftol(FPU::Chop_Multiply(volume, 16384.0)));
			if (level >= 0x4000) {
				level = 0x4000;
			}
			if (event == nullptr) {
				event = AudioEventTag::Create(type);
			}
			if (event != nullptr) {
				AudioController::AdjustAudioEventVolume(event, level);
				AudioController::AdjustAudioEventPanning(event, static_cast<unsigned>(panning));
			}
		} else if (event != nullptr) {
			event->Stop();
			event = nullptr;
		}
	}
	if (controller != nullptr) {
		controller->SetEvent(event, type);
	}
	return event;
}

// gamemd 0x750920 VocClass::PlayGlobal(int, int, float, AudioController*)
AudioEventTag * VocClass::PlayGlobal(int index, int panning, float volume, AudioController * controller)
{
	if (!VoicesEnabled) {
		return nullptr;
	}
	AudioEventClassTag * type = nullptr;
	if (index >= 0 && index < Array.Count) {
		type = Array.Items[index]->EventClass; // the entry is not checked for null
	}
	AudioEventTag * event = nullptr;
	if (controller != nullptr) {
		event = controller->GetEvent();
		if (event != nullptr && AudioController::GetEventType(event) != type) {
			event->Stop();
			event = nullptr;
		}
	}
	if (type != nullptr) {
		unsigned level = static_cast<unsigned>(FPU::Ftol(FPU::Chop_Multiply(volume, 16384.0)));
		if (level >= 0x4000) {
			level = 0x4000;
		}
		if (event == nullptr) {
			event = AudioEventTag::Create(type);
		}
		if (event != nullptr) {
			AudioController::AdjustAudioEventVolume(event, level);
			AudioController::AdjustAudioEventPanning(event, static_cast<unsigned>(panning));
		}
	}
	if (controller != nullptr) {
		controller->SetEvent(event, type);
	}
	return event;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for VocClass *: each is a template
// body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x751B90 VectorClass<VocClass *>::~VectorClass() (deleting)
// gamemd 0x751BE0 DynamicVectorClass<VocClass *>::~DynamicVectorClass() (deleting)
template VectorClass<VocClass *>::~VectorClass();
// gamemd 0x751930 VectorClass<VocClass *>::operator==(VectorClass<VocClass *> const &) const
template bool VectorClass<VocClass *>::operator==(VectorClass<VocClass *> const &) const;
// gamemd 0x751970 VectorClass<VocClass *>::SetCapacity(int, VocClass * *)
template bool VectorClass<VocClass *>::SetCapacity(int, VocClass * *);
// gamemd 0x751AB0 DynamicVectorClass<VocClass *>::SetCapacity(int, VocClass * *)
template bool DynamicVectorClass<VocClass *>::SetCapacity(int, VocClass * *);
// gamemd 0x751A20 VectorClass<VocClass *>::Clear()
template void VectorClass<VocClass *>::Clear();
// gamemd 0x7518D0 DynamicVectorClass<VocClass *>::Clear()
template void DynamicVectorClass<VocClass *>::Clear();
// gamemd 0x751A50 VectorClass<VocClass *>::FindItemIndex(VocClass * const &) const
template int VectorClass<VocClass *>::FindItemIndex(VocClass * const &) const;
// gamemd 0x751B60 DynamicVectorClass<VocClass *>::FindItemIndex(VocClass * const &) const
template int DynamicVectorClass<VocClass *>::FindItemIndex(VocClass * const &) const;
// gamemd 0x751A90 VectorClass<VocClass *>::GetItemIndex(VocClass * const *) const
// gamemd 0x751900 VectorClass<VocClass *>::GetItemIndex(VocClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<VocClass *>::GetItemIndex(VocClass * const *) const;
// gamemd 0x751920 VectorClass<VocClass *>::GetItem(int) const
template VocClass * VectorClass<VocClass *>::GetItem(int) const;

AudioListNode VocClass::TrackedList;           // 0xB1D320
AudioPoolTag * VocClass::TrackedPool = nullptr; // 0xB1D3A4
int VocClass::TrackedCount = 0;                // 0xB1D3A8
int VocClass::TrackedPeak = 0;                 // 0xB1D3AC

// gamemd 0x750D40 VocClass::UpdateAt(CoordStruct const &, AudioController *) (?)
AudioEventTag * VocClass::UpdateAt(CoordStruct const & coords, AudioController * controller)
{
	if (controller == nullptr) {
		return nullptr;
	}
	AudioEventTag * event = controller->GetEvent();
	AudioEventClassTag * const type = controller->GetEventType();
	if (type != nullptr) {
		int panning = 0;
		float const volume = VolumeAt(coords, &panning, type);
		if (volume > 0.0f) {
			if (event == nullptr) {
				if (type->LoopsForever() && VoicesEnabled) {
					event = AudioEventTag::Create(type);
					if (event != nullptr) {
						event->SetFlag8();
					}
				}
			}
			if (event != nullptr) {
				unsigned level = static_cast<unsigned>(FPU::Ftol(FPU::Chop_Multiply(volume, 16384.0)));
				if (level >= 0x4000) {
					level = 0x4000;
				}
				AudioController::AdjustAudioEventVolume(event, level);
				AudioController::AdjustAudioEventPanning(event, static_cast<unsigned>(panning));
			}
		} else if (event != nullptr) {
			event->Stop();
			event = nullptr;
		}
	}
	controller->SetEvent(event, type);
	return event;
}

// gamemd 0x750E20 VocClass::PlayAtPos(int, CoordStruct const &, unsigned)
AudioEventTag * VocClass::PlayAtPos(int index, CoordStruct const & coords, unsigned flags)
{
	if (index < 0) {
		return nullptr;
	}
	// The pool is not checked for null in the executable (the reader of
	// sound(md).ini makes it); without one nothing is tracked here.
	void * const block = TrackedPool != nullptr ? TrackedPool->Take() : nullptr;
	if (block == nullptr) {
		return nullptr;
	}
	// The handle's constructor and the node's set-up run over the pool's
	// block; here the whole object is built there.
	VocTrackedSound * const sound = new (block) VocTrackedSound;
	sound->InitNode();
	sound->PauseCount = 0;
	sound->Coords = coords;
	sound->Flags = flags;
	AudioEventTag * const event = PlayAt(index, coords, &sound->Controller);
	TrackedList.AddTail(sound);
	++TrackedCount;
	if (TrackedPeak < TrackedCount) {
		TrackedPeak = TrackedCount;
	}
	return event;
}

// gamemd 0x750EC0 VocClass::UpdateTracked() (?)
void VocClass::UpdateTracked()
{
	AudioListNode * node = AudioListNode::First(&TrackedList);
	while (node != nullptr) {
		VocTrackedSound * const sound = static_cast<VocTrackedSound *>(node);
		AudioListNode * const next = AudioListNode::Next_(node);
		if (sound->PauseCount == 0) {
			UpdateAt(sound->Coords, &sound->Controller);
		}
		if (sound->Controller.GetEvent() == nullptr) {
			AudioEventClassTag const * const type = sound->Controller.GetEventType();
			if (type == nullptr || !type->LoopsForever()) {
				sound->Remove();
				TrackedPool->Give(sound);
				--TrackedCount;
			}
		}
		node = next;
	}
}

// gamemd 0x750F40 VocClass::EndTrackedAt(CoordStruct const &, unsigned) (?)
void VocClass::EndTrackedAt(CoordStruct const & coords, unsigned mask)
{
	for (AudioListNode * node = AudioListNode::First(&TrackedList); node != nullptr; node = AudioListNode::Next_(node)) {
		VocTrackedSound * const sound = static_cast<VocTrackedSound *>(node);
		if ((sound->Flags & mask) != 0 && sound->Coords.X == coords.X && sound->Coords.Y == coords.Y
			&& sound->Coords.Z == coords.Z) {
			sound->Controller.End();
		}
	}
}

// gamemd 0x750FA0 VocClass::StopAllTracked() (?)
void VocClass::StopAllTracked()
{
	AudioListNode * node = AudioListNode::First(&TrackedList);
	while (node != nullptr) {
		VocTrackedSound * const sound = static_cast<VocTrackedSound *>(node);
		AudioListNode * const next = AudioListNode::Next_(node);
		sound->Controller.Stop();
		sound->Remove();
		TrackedPool->Give(sound);
		--TrackedCount;
		node = next;
	}
}

// gamemd 0x751040 VocClass::PauseAllTracked() (?)
void VocClass::PauseAllTracked()
{
	for (AudioListNode * node = AudioListNode::First(&TrackedList); node != nullptr; node = AudioListNode::Next_(node)) {
		VocTrackedSound * const sound = static_cast<VocTrackedSound *>(node);
		++sound->PauseCount;
		if (AudioEventTag * const event = sound->Controller.GetEvent()) {
			event->Pause();
		}
	}
}

// gamemd 0x751080 VocClass::ResumeAllTracked() (?)
void VocClass::ResumeAllTracked()
{
	for (AudioListNode * node = AudioListNode::First(&TrackedList); node != nullptr; node = AudioListNode::Next_(node)) {
		VocTrackedSound * const sound = static_cast<VocTrackedSound *>(node);
		if (sound->PauseCount != 0) {
			--sound->PauseCount;
			if (sound->PauseCount < 0) {
				sound->PauseCount = 0;
			}
			if (AudioEventTag * const event = sound->Controller.GetEvent()) {
				event->Resume();
			}
		}
	}
}

// gamemd 0x7513F0 VocClass::DeleteAll() (?)
void VocClass::DeleteAll()
{
	while (Array.Count > 0) {
		VocClass * const voc = Array.Items[0];
		if (voc == nullptr) {
			// The executable tests the count again with nothing changed
			// and never ends.
			break;
		}
		// ~VocClass (0x7503F0) in line: the search (slot 4) and
		// RemoveItem's body; a sound the search does not find is freed
		// all the same.
		delete voc;
	}
	if (TrackedPool != nullptr) {
		StopAllTracked(); // the same loop, inlined
		AudioPoolTag::Destroy(TrackedPool);
		TrackedPool = nullptr;
	}
}

// gamemd 0x751520 VocClass::Find(char const *) (?)
VocClass * VocClass::Find(char const * name)
{
	if (name == nullptr || Platform_Stricmp(name, "<none>") == 0) { // 0x817474
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) {
		AudioEventClassTag const * const type = Array.Items[i]->EventClass;
		char const * const known = type != nullptr ? type->GetName() : "Invalid Voc"; // 0x846574
		if (Platform_Stricmp(name, known) == 0) {
			return Array.Items[i];
		}
	}
	return nullptr;
}

// gamemd 0x751590 VocClass::GetName(int) (?)
char const * VocClass::GetName(int index)
{
	if (index < 0 || index >= Array.Count) {
		return "<none>"; // 0x817474
	}
	AudioEventClassTag const * const type = Array.Items[index]->EventClass;
	return type != nullptr ? type->GetName() : "Invalid Voc"; // 0x846574
}

// gamemd 0x7515C0 VocClass::IndexOf(VocClass const *) (?)
int VocClass::IndexOf(VocClass const * voc)
{
	// The count is read once here.
	int const count = Array.Count;
	for (int i = 0; i < count; ++i) {
		if (Array.Items[i] == voc) {
			return i;
		}
	}
	return -1;
}

// gamemd 0x7518C0 VocClass::SetVoicesEnabled(bool) (?)
void VocClass::SetVoicesEnabled(bool enabled)
{
	VoicesEnabled = enabled;
}

// gamemd 0x751710 VocClass::LoadTracked(IStream *) (?)
long VocClass::LoadTracked(IStream * stream)
{
	StopAllTracked(); // 0x750FA0's loop, inline
	Audio::StopEffects(); // 0x406E80
	// The count and the record are stack words the reads fill; a short
	// read leaves the rest as it was (zero here before the first read,
	// stack garbage in the original), the record what the last one held.
	int count = 0;
	long result = stream->Read(&count, 4, nullptr);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	int record[4] = {}; // index, X, Y, Z
	for (int i = 0; i < count; ++i) {
		result = stream->Read(record, 16, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
		int const index = record[0];
		if (index == -1 || index >= Array.Count || index < 0) { // 0xB1D388
			continue;
		}
		AudioEventClassTag * const type = Array.Items[index]->EventClass; // 0xB1D37C
		if (type == nullptr || !type->LoopsForever()) { // 0x406650
			continue;
		}
		// The pool is not checked for null in the executable; without one
		// nothing is tracked here (as in PlayAtPos).
		void * const block = TrackedPool != nullptr ? TrackedPool->Take() : nullptr; // 0x407520
		if (block == nullptr) {
			continue;
		}
		VocTrackedSound * const sound = new (block) VocTrackedSound; // 0x405BE0 on +0x0C
		sound->InitNode(); // 0x4072D0
		sound->PauseCount = 0; // +0x30
		sound->Flags = 0;      // +0x2C
		sound->Coords = CoordStruct{record[1], record[2], record[3]}; // +0x20
		PlayAt(index, sound->Coords, &sound->Controller); // 0x7509E0, the answer dropped
		TrackedList.AddTail(sound); // 0x407420
		++TrackedCount;
		if (TrackedPeak < TrackedCount) {
			TrackedPeak = TrackedCount;
		}
	}
	return result;
}

// gamemd 0x751620 VocClass::SaveTracked(IStream *) (?)
long VocClass::SaveTracked(IStream * stream)
{
	int const count = TrackedList.Count();
	long result = stream->Write(&count, 4, nullptr);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (AudioListNode * node = AudioListNode::First(&TrackedList); node != nullptr; node = AudioListNode::Next_(node)) {
		VocTrackedSound const * const sound = static_cast<VocTrackedSound *>(node);
		int record[4]; // index, X, Y, Z
		record[0] = -1;
		AudioEventClassTag const * const type = sound->Controller.EventType; // read without the handle's checks
		if (type != nullptr) {
			// FindIndex (0x7514D0), inline. (The name is tested for null,
			// which GetName never answers.)
			record[0] = FindIndex(type->GetName());
		}
		record[1] = sound->Coords.X;
		record[2] = sound->Coords.Y;
		record[3] = sound->Coords.Z;
		result = stream->Write(record, 16, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
	}
	return result;
}
