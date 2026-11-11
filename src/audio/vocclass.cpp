#include "audio/vocclass.h"

#include "audio/audiocontroller.h"
#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "platform/stricmp.h"
#include "runtime/fpu.h"
#include "tactical/tacticalclass.h"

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
