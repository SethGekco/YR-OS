#include "wave/waveclass.h"

#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "layer/logicclass.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "techno/technoclass.h"

#include <cstdint>

DynamicVectorClass<WaveClass *> WaveClass::Array; // 0xA8EC38

bool WaveClass::TablesMade = false;               // 0xB725CC
short WaveClass::DistanceTable[300][300] = {};    // 0xB4669C
short WaveClass::SineTable[500] = {};             // 0xB46254
short WaveClass::SlowSineTable[496] = {};         // 0xB45E68
int WaveClass::RadiusTable[13] = {};              // 0xB46648

namespace {

// sin(i * step) * 12 + 0.49 on the x87 (0x7ED8D8, 0x7EDB10), truncated
// to a short (_ftol, mov %ax).
short Wobble(int i, double step)
{
	double const angle = FPU::Chop_Multiply(static_cast<double>(i), step);
	return static_cast<short>(FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::sin(angle), 12.0), 0.49)));
}

} // namespace

// gamemd 0x75F020 WaveClass::MakeTables() (?)
void WaveClass::MakeTables()
{
	TablesMade = true;
	for (int y = 0; y < 300; ++y) {
		for (int x = 0; x < 300; ++x) {
			// imul / add in 32 bits, then fild: exact.
			DistanceTable[y][x] = static_cast<short>(FPU::Ftol(Math::sqrt(static_cast<double>(x * x + y * y)))); // 0x4CAC40
		}
	}
	for (int i = 0; i < 500; ++i) {
		SineTable[i] = Wobble(i, 0.125); // 0x7F6DE0
	}
	for (int i = 0; i < 496; ++i) {
		SlowSineTable[i] = Wobble(i, 0.1); // 0x7E3860
	}
	for (int i = 0; i < 13; ++i) {
		RadiusTable[i] = 110 + 8 * i; // 0x6E, step 8, below 0xD6
	}
}

// gamemd 0x763200 WaveClass::~WaveClass() (deleting)
WaveClass::~WaveClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true);
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	WaveClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	Cells.Clear(); // slot 3
	// Cells' destructor (inlined in the original), then
	// ObjectClass::~ObjectClass (0x5F3B80).
}

// gamemd 0x75F840 WaveClass::GetClassID(CLSID *) const
long WaveClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 0E272DCD, 11D19C0F, A00009B7, D1AFDD24.
	*id = ClassID{0x0E272DCDu, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return 0;
}

// gamemd 0x75F7D0 WaveClass::Save(IStream *, BOOL)
long WaveClass::Save(IStream * stream, int clearDirty)
{
	Internal_Save(stream, clearDirty); // 0x410320; the answer is dropped
	// The count, then every cell pointer: four bytes each (a pointer
	// travels as the low 32 bits of the host address). The stream is not
	// checked for null in the original; without one nothing is written
	// here and the answer is E_POINTER.
	if (stream == nullptr) {
		return static_cast<long>(static_cast<int>(0x80004003u));
	}
	int const count = Cells.Count; // +0x200
	long result = stream->Write(&count, 4, nullptr);
	if (static_cast<int>(result) >= 0) {
		for (int i = 0; i < count; ++i) {
			unsigned const id = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(Cells.Items[i])); // +0x1F4
			result = stream->Write(&id, 4, nullptr);
			if (static_cast<int>(result) < 0) {
				break;
			}
		}
	}
	return result;
}

// gamemd 0x75F610 WaveClass::PointerExpired(AbstractClass *, bool)
void WaveClass::PointerExpired(AbstractClass * object, bool removed)
{
	ObjectClass::PointerExpired(object, removed); // 0x5F5230
	if (static_cast<AbstractClass *>(Owner) == object) { // +0x1D4
		Owner = nullptr;
	}
	if (Target == object) { // +0xAC
		Target = nullptr;
	}
}

// gamemd 0x75F980 WaveClass::Limbo()
bool WaveClass::Limbo()
{
	if (!Game::IsActive || InLimbo) { // 0xA8E9A0; +0x81
		return false;
	}
	Disappear(true);                        // slot 55
	Mark(MarkType::Up);                     // slot 73
	DisplayClass::Instance.Remove(this);    // 0x4A9770
	LogicClass::Instance.RemoveObject(this); // 0x55BAE0
	Undiscover();                           // slot 71
	InLimbo = true;
	NeedsRedraw = false; // +0x80
	return true;
}

// gamemd 0x75F8B0 WaveClass::Unlimbo(CoordStruct const &, DirType)
bool WaveClass::Unlimbo(CoordStruct const & coords, DirType facing)
{
	(void)facing;
	if (!Game::IsActive || !InLimbo || IsOnMap) { // +0x74
		return false;
	}
	if (Unsorted::ScenarioInit == 0) { // 0xA8E7AC
		CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y});
		if (IsCellOccupied(cell, static_cast<FacingType>(-1), coords.Z, nullptr, true) != 0) { // slot 107
			return false;
		}
	}
	InLimbo = false;
	NeedsRedraw = false;
	SetLocation(coords); // slot 109
	if (!Mark(MarkType::Down)) { // slot 73
		return false;
	}
	if (IsAlive) { // +0x90
		if (InWhichLayer() != Layer::None) { // slot 30
			DisplayClass::Instance.Submit(this); // 0x4A9720
		}
		LogicClass::Instance.AddObject(this, false); // 0x55BAA0
	}
	return true;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for WaveClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4EFC10 VectorClass<WaveClass *>::~VectorClass() (deleting)
// gamemd 0x4EFC60 DynamicVectorClass<WaveClass *>::~DynamicVectorClass() (deleting)
template VectorClass<WaveClass *>::~VectorClass();
// gamemd 0x4EADA0 VectorClass<WaveClass *>::operator==(VectorClass<WaveClass *> const &) const
template bool VectorClass<WaveClass *>::operator==(VectorClass<WaveClass *> const &) const;
// gamemd 0x4EADE0 VectorClass<WaveClass *>::SetCapacity(int, WaveClass * *)
template bool VectorClass<WaveClass *>::SetCapacity(int, WaveClass * *);
// gamemd 0x4EAF20 DynamicVectorClass<WaveClass *>::SetCapacity(int, WaveClass * *)
template bool DynamicVectorClass<WaveClass *>::SetCapacity(int, WaveClass * *);
// gamemd 0x4EAE90 VectorClass<WaveClass *>::Clear()
template void VectorClass<WaveClass *>::Clear();
// gamemd 0x4E86C0 DynamicVectorClass<WaveClass *>::Clear()
template void DynamicVectorClass<WaveClass *>::Clear();
// gamemd 0x4EAEC0 VectorClass<WaveClass *>::FindItemIndex(WaveClass * const &) const
template int VectorClass<WaveClass *>::FindItemIndex(WaveClass * const &) const;
// gamemd 0x4EAFD0 DynamicVectorClass<WaveClass *>::FindItemIndex(WaveClass * const &) const
template int DynamicVectorClass<WaveClass *>::FindItemIndex(WaveClass * const &) const;
// gamemd 0x4EAF00 VectorClass<WaveClass *>::GetItemIndex(WaveClass * const *) const
// gamemd 0x4E86F0 VectorClass<WaveClass *>::GetItemIndex(WaveClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<WaveClass *>::GetItemIndex(WaveClass * const *) const;
// gamemd 0x4E8710 VectorClass<WaveClass *>::GetItem(int) const
template WaveClass * VectorClass<WaveClass *>::GetItem(int) const;
