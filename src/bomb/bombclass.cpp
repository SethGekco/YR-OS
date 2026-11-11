#include "bomb/bombclass.h"
#include "object/objectclass.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"  // ClassID

// gamemd 0x4389F0 BombClass::IsDeathBomb() const
bool BombClass::IsDeathBomb() const
{
	// The executable returns the BOOL itself; a caller tests it for zero.
	return DeathBomb != 0;
}

// gamemd 0x438A70 BombClass::TimeToExplode() const
bool BombClass::TimeToExplode() const
{
	// The detonation frame must lie strictly before the current one.
	if (DeathBomb == 0 && DetonationFrame < Unsorted::CurrentFrame) {
		return !Harmless;
	}
	return false;
}

// gamemd 0x438A00 BombClass::GetCurrentFlickerFrame() const
int BombClass::GetCurrentFlickerFrame() const
{
	// Only the value 1 counts as a death bomb here (IsDeathBomb tests for
	// non-zero).
	if (DeathBomb == 1) {
		return 12;
	}
	RulesClass const & rules = *RulesClass::Instance;
	// Integer divisions as in the original: an IvanTimedDelay below 6 or an
	// IvanIconFlickerRate of 0 divides by zero there as well.
	int frame = ((Unsorted::CurrentFrame - PlantingFrame) / (rules.IvanTimedDelay / 6)) * 2;
	if (rules.IvanIconFlickerRate <= Unsorted::CurrentFrame % (rules.IvanIconFlickerRate * 2)) {
		frame += 1;
	}
	if (frame > 11) {
		frame = 11;
	}
	return frame;
}

// gamemd 0x438B00 BombClass::GetClassID(ClassID *) const
long BombClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x0679E983, 0x11D3AD9D, 0x100016BE, 0x6CA1624B.
	*id = ClassID{0x0679E983, 0xAD9D, 0x11D3, {0xBE, 0x16, 0x00, 0x10, 0x4B, 0x62, 0xA1, 0x6C}};
	return 0;
}

// gamemd 0x438A90 BombClass::ComputeCRC(CRCEngine &) const
void BombClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
	// The house (+0x28) goes in before the planter (+0x24).
	if (OwnerHouse != nullptr) {
		crc(OwnerHouse->Fetch_ID());
	}
	if (Owner != nullptr) {
		crc(Owner->Fetch_ID());
	}
	if (Target != nullptr) {
		crc(Target->Fetch_ID());
	}
	crc(Harmless);
}

// gamemd 0x4389B0 BombClass::Disarm()
void BombClass::Disarm()
{
	if (Target != nullptr) {
		Target->AttachedBomb = nullptr;
		Target->BombVisible = false;
	}
	Harmless = true;
	Owner = nullptr;
	Target = nullptr;
	OwnerHouse = nullptr;
	Audio.End();
	ShouldPlayTickingSound = 0;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for BombClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x40BBC0 VectorClass<BombClass *>::~VectorClass() (deleting)
// gamemd 0x40BC10 DynamicVectorClass<BombClass *>::~DynamicVectorClass() (deleting)
template VectorClass<BombClass *>::~VectorClass();
// gamemd 0x40B700 VectorClass<BombClass *>::operator==(VectorClass<BombClass *> const &) const
template bool VectorClass<BombClass *>::operator==(VectorClass<BombClass *> const &) const;
// gamemd 0x40B740 VectorClass<BombClass *>::SetCapacity(int, BombClass * *)
template bool VectorClass<BombClass *>::SetCapacity(int, BombClass * *);
// gamemd 0x40B880 DynamicVectorClass<BombClass *>::SetCapacity(int, BombClass * *)
template bool DynamicVectorClass<BombClass *>::SetCapacity(int, BombClass * *);
// gamemd 0x40B7F0 VectorClass<BombClass *>::Clear()
template void VectorClass<BombClass *>::Clear();
// gamemd 0x40B820 VectorClass<BombClass *>::FindItemIndex(BombClass * const &) const
template int VectorClass<BombClass *>::FindItemIndex(BombClass * const &) const;
// gamemd 0x40B930 DynamicVectorClass<BombClass *>::FindItemIndex(BombClass * const &) const
template int DynamicVectorClass<BombClass *>::FindItemIndex(BombClass * const &) const;
// gamemd 0x40B860 VectorClass<BombClass *>::GetItemIndex(BombClass * const *) const
// gamemd 0x40B670 VectorClass<BombClass *>::GetItemIndex(BombClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<BombClass *>::GetItemIndex(BombClass * const *) const;
// gamemd 0x40B690 VectorClass<BombClass *>::GetItem(int) const
template BombClass * VectorClass<BombClass *>::GetItem(int) const;
