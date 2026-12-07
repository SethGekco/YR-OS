#include "kamikaze/kamikaze.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"

// The static initializer of Instance (0x54E260) has the constructor
// inlined and registers the exit routine (0x54E2D0, atexit), which has the
// destructor inlined: the nodes deleted from the last, the list emptied,
// given its capacity back and its block freed.
// gamemd 0x54E260 Kamikaze::Instance initializer (?)
// gamemd 0x54E2D0 Kamikaze::Instance exit routine (?)
Kamikaze Kamikaze::Instance;

// The constructor itself (out of line, no caller; the static initializer
// has it inline): the timer is started for 100 frames from the current
// frame and the list is made empty (VectorClass(0, nullptr), increment
// 10). The timer's clock word is stored from a stack word nothing wrote;
// it carries no data and is left zero here.
// gamemd 0x54E360 Kamikaze::Kamikaze()
Kamikaze::Kamikaze()
{
	UpdateTimer.StartTime = Unsorted::CurrentFrame;
	UpdateTimer.TimeLeft = 100;
}

// gamemd 0x54E690 Kamikaze::~Kamikaze()
Kamikaze::~Kamikaze()
{
	for (int i = Nodes.Count - 1; i >= 0; --i) {
		delete Nodes.Items[i];
	}
	// The list is emptied and then given its old capacity back, right
	// before its destructor frees that block again.
	int const capacity = Nodes.Capacity;
	Nodes.Clear();
	Nodes.SetCapacity(capacity, nullptr);
	// The vector's destructor, inlined in the original (and not converted
	// in runtime/vectorclass.h, hence spelled out): the owned block is
	// freed.
	if (Nodes.Items != nullptr && Nodes.IsAllocated) {
		::operator delete(Nodes.Items);
		Nodes.Items = nullptr;
	}
	Nodes.IsAllocated = false;
	Nodes.Capacity = 0;
}

// gamemd 0x54E4D0 Kamikaze::Update()
void Kamikaze::Update()
{
	// The timer's time left, inlined: nothing happens until it is zero.
	int remaining = UpdateTimer.TimeLeft;
	if (UpdateTimer.StartTime != -1) {
		int const elapsed = Unsorted::CurrentFrame - UpdateTimer.StartTime;
		remaining = (elapsed < remaining) ? remaining - elapsed : 0;
	}
	if (remaining != 0) {
		return;
	}
	// Restarted for 30 frames. (The clock word is stored from a stack word
	// nothing wrote; it is left alone here.)
	UpdateTimer.StartTime = Unsorted::CurrentFrame;
	UpdateTimer.TimeLeft = 30;

	for (int i = 0; i < Nodes.Count; ++i) {
		KamikazeControl const * const node = Nodes.Items[i];
		AircraftClass * const aircraft = node->Item;
		aircraft->Ammo = 1;
		CellClass * target = node->Cell;
		if (target == nullptr) {
			// No cell of its own: the neighbour of the aircraft's cell in
			// the direction it faces (the facing's top three bits, rounded).
			DirStruct const facing = aircraft->PrimaryFacing.Current();
			unsigned const direction = (((static_cast<unsigned>(facing.Raw) >> 12) + 1) >> 1) & 7;
			target = aircraft->GetCell()->GetNeighbourCell(static_cast<FacingType>(direction));
		}
		aircraft->SetTarget(target);
		aircraft->QueueMission(Mission::Attack, false);
	}
}

// gamemd 0x54E590 Kamikaze::Remove(AircraftClass*)
void Kamikaze::Remove(AbstractClass * object)
{
	for (int i = Nodes.Count - 1; i >= 0; --i) {
		KamikazeControl * const node = Nodes.Items[i];
		if (object == node->Item) {
			delete node;
			// DynamicVectorClass::RemoveItem, inlined.
			Nodes.RemoveItem(i);
			return;
		}
		if (object == node->Cell) {
			// The target itself: aim again at the cell under it (leptons
			// to cells rounding toward zero, kept to 16 bits).
			CoordStruct coords;
			CoordStruct const * const where = object->GetCoords(&coords);
			CellStruct position;
			position.X = static_cast<short>((where->X + ((where->X >> 31) & 0xFF)) >> 8);
			position.Y = static_cast<short>((where->Y + ((where->Y >> 31) & 0xFF)) >> 8);
			CellClass * const cell = MapClass::Instance.GetCellAt(position);
			node->Item->SetTarget(cell);
			node->Item->QueueMission(Mission::Attack, false);
			node->Cell = cell;
			return;
		}
	}
}

// gamemd 0x54E6F0 Kamikaze::Clear()
void Kamikaze::Clear()
{
	for (int i = Nodes.Count - 1; i >= 0; --i) {
		delete Nodes.Items[i];
	}
	// Emptied, then the same capacity allocated afresh.
	int const capacity = Nodes.Capacity;
	Nodes.Clear();
	Nodes.SetCapacity(capacity, nullptr);
	// Due at the next frame. (The clock word as in Update.)
	UpdateTimer.StartTime = Unsorted::CurrentFrame;
	UpdateTimer.TimeLeft = 1;
}

// gamemd 0x54E3B0 Kamikaze::Add(AircraftClass*, AbstractClass*)
void Kamikaze::Add(AircraftClass * aircraft, AbstractClass * target)
{
	// Only spawned missiles are steered; any other aircraft starts its
	// crash and gets no node.
	if (!aircraft->Type->MissileSpawn) {
		aircraft->Crash(nullptr);
		return;
	}
	KamikazeControl * const node = new KamikazeControl;
	node->Item = aircraft;
	if (target == nullptr) {
		// Without a target the node holds the cell ahead of the aircraft
		// as it faces now (Update only picks a new one for a null cell).
		DirStruct const facing = aircraft->PrimaryFacing.Current();
		unsigned const direction = (((static_cast<unsigned>(facing.Raw) >> 12) + 1) >> 1) & 7;
		node->Cell = aircraft->GetCell()->GetNeighbourCell(static_cast<FacingType>(direction));
	} else {
		// The cell under the target: each coordinate divided by 256
		// toward zero.
		CoordStruct coords;
		target->GetCoords(&coords);
		CellStruct cell;
		cell.X = static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8);
		cell.Y = static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8);
		node->Cell = MapClass::Instance.GetCellAt(cell);
	}
	aircraft->IsKamikaze = true;
	aircraft->Ammo = 1;
	// AddItem inlined. When the list cannot grow the node is neither kept
	// nor freed, as in the original; the aircraft stays flagged.
	Nodes.AddItem(node);
}

// w7b vector instantiations. The executable holds these members of the
// vector templates as functions of their own next to Kamikaze; each
// is, instruction for instruction after renaming, the template body
// converted in runtime/vectorclass.h (SetCapacity 0x40B9A0 / 0x477E10,
// Clear 0x477D20 / 0x40B640, FindItemIndex 0x40BB90, the constructor
// 0x477BE0), compared mechanically on the pseudocode.
// gamemd 0x54E930 VectorClass<Kamikaze::KamikazeControl *>::SetCapacity(int, Kamikaze::KamikazeControl * *)
template bool VectorClass<Kamikaze::KamikazeControl *>::SetCapacity(int, Kamikaze::KamikazeControl * *);
// gamemd 0x54E9E0 VectorClass<Kamikaze::KamikazeControl *>::Clear()
template void VectorClass<Kamikaze::KamikazeControl *>::Clear();
// gamemd 0x54EA70 DynamicVectorClass<Kamikaze::KamikazeControl *>::SetCapacity(int, Kamikaze::KamikazeControl * *)
template bool DynamicVectorClass<Kamikaze::KamikazeControl *>::SetCapacity(int, Kamikaze::KamikazeControl * *);
// gamemd 0x54E890 DynamicVectorClass<Kamikaze::KamikazeControl *>::Clear()
template void DynamicVectorClass<Kamikaze::KamikazeControl *>::Clear();
// gamemd 0x54EB20 DynamicVectorClass<Kamikaze::KamikazeControl *>::FindItemIndex(Kamikaze::KamikazeControl * const &) const
template int DynamicVectorClass<Kamikaze::KamikazeControl *>::FindItemIndex(Kamikaze::KamikazeControl * const &) const;

#include "runtime/vectorclass.h"

// The vector functions the executable holds for Kamikaze::KamikazeControl *:
// each is a template body of runtime/vectorclass.h again (tools/vectors.py
// compared its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x54EB50 VectorClass<Kamikaze::KamikazeControl *>::~VectorClass() (deleting)
// gamemd 0x54EBA0 DynamicVectorClass<Kamikaze::KamikazeControl *>::~DynamicVectorClass() (deleting)
template VectorClass<Kamikaze::KamikazeControl *>::~VectorClass();
// gamemd 0x54E8F0 VectorClass<Kamikaze::KamikazeControl *>::operator==(VectorClass<Kamikaze::KamikazeControl *> const &) const
template bool VectorClass<Kamikaze::KamikazeControl *>::operator==(VectorClass<Kamikaze::KamikazeControl *> const &) const;
// gamemd 0x54EA10 VectorClass<Kamikaze::KamikazeControl *>::FindItemIndex(Kamikaze::KamikazeControl * const &) const
template int VectorClass<Kamikaze::KamikazeControl *>::FindItemIndex(Kamikaze::KamikazeControl * const &) const;
// gamemd 0x54EA50 VectorClass<Kamikaze::KamikazeControl *>::GetItemIndex(Kamikaze::KamikazeControl * const *) const
// gamemd 0x54E8C0 VectorClass<Kamikaze::KamikazeControl *>::GetItemIndex(Kamikaze::KamikazeControl * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<Kamikaze::KamikazeControl *>::GetItemIndex(Kamikaze::KamikazeControl * const *) const;
// gamemd 0x54E8E0 VectorClass<Kamikaze::KamikazeControl *>::GetItem(int) const
template Kamikaze::KamikazeControl * VectorClass<Kamikaze::KamikazeControl *>::GetItem(int) const;
// Wave 17b: the (capacity, items) constructor, the template's body again
// (the Kamikaze constructor's vector).
// gamemd 0x54EBF0 VectorClass<Kamikaze::KamikazeControl *>::VectorClass(int, Kamikaze::KamikazeControl * *)
template VectorClass<Kamikaze::KamikazeControl *>::VectorClass(int, Kamikaze::KamikazeControl * *);

#include "platform/com.h"
#include "runtime/fixes.h"
#include "swizzle/swizzlemanagerclass.h"

#include <cstdint>
#include <new>

namespace {

// A pointer as the four bytes a saved game holds (the low 32 bits of the
// address, little-endian; the swizzle manager replaces it after a load).
void PutPointer(unsigned char * bytes, void const * pointer)
{
	std::uint32_t const value = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(pointer));
	for (int i = 0; i < 4; ++i) {
		bytes[i] = static_cast<unsigned char>(value >> (8 * i));
	}
}

template<class T>
T * GetPointer(unsigned char const * bytes)
{
	std::uint32_t value = 0;
	for (int i = 0; i < 4; ++i) {
		value |= static_cast<std::uint32_t>(bytes[i]) << (8 * i);
	}
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(value));
}

} // namespace

// gamemd 0x54E750 Kamikaze::Save(IStream*)
long Kamikaze::Save(IStream * stream)
{
	int const count = Nodes.Count; // +0x1C
	long result = stream->Write(&count, 4, nullptr); // slot +0x10
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		// The node's 8 bytes as they are: the aircraft, then the cell.
		unsigned char bytes[8];
		PutPointer(bytes, Nodes.Items[i]->Item);     // +0x10
		PutPointer(bytes + 4, Nodes.Items[i]->Cell);
		result = stream->Write(bytes, 8, nullptr);
		if (static_cast<int>(result) < 0) {
			break;
		}
	}
	return result;
}

// gamemd 0x54E7B0 Kamikaze::Load(IStream*)
long Kamikaze::Load(IStream * stream)
{
	// Modelling: the executable reads into an uninitialised word, so a
	// stream that delivers fewer than 4 bytes leaves whatever the stack
	// held (garbage C++ cannot reproduce); the count stays 0 here.
	int count = 0;
	long result = stream->Read(&count, 4, nullptr); // slot +0x0C
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		// The stream is read straight into an unchecked new block of 8
		// bytes (0x7C8E17), kept when the read fails (a leak). Modelling:
		// the read goes through a buffer of the two 32-bit words, so a
		// failed allocation faults at the first store here rather than in
		// the read.
		KamikazeControl * node = nullptr;
		if constexpr (Fixes::Enabled) {
			// FIX KamikazeLoadNoMemory: the executable reads into the new
			// node unchecked, through null when the allocation fails (a
			// fault); this throws std::bad_alloc instead.
			node = new KamikazeControl{nullptr, nullptr};
		} else {
			node = new (std::nothrow) KamikazeControl{nullptr, nullptr};
		}
		unsigned char bytes[8] = {};
		result = stream->Read(bytes, 8, nullptr);
		if (static_cast<int>(result) < 0) {
			if constexpr (Fixes::Enabled) {
				// FIX KamikazeLoadLeak: the executable keeps the node of a
				// failed read (8 bytes lost); this frees it.
				delete node;
			}
			return result;
		}
		node->Item = GetPointer<AircraftClass>(bytes);
		node->Cell = GetPointer<CellClass>(bytes + 4);
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&node->Item)); // 0x6CF240 on 0xB0C110
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&node->Cell));
		// Inline AddItem. A node the list cannot take is lost, as in the
		// executable: not freed, since the swizzle manager will still write
		// its two pointers.
		Nodes.AddItem(node); // +0x0C
	}
	return result;
}
