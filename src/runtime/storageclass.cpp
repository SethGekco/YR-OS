#include "runtime/storageclass.h"

#include "runtime/fpu.h"
#include "types/tiberiumclass.h"

// gamemd 0x6C95E0 StorageClass::StorageClass()
StorageClass::StorageClass()
	: Tiberiums{0.0f, 0.0f, 0.0f, 0.0f}
{
}

// gamemd 0x6C9650 StorageClass::GetTotalAmount() const
float StorageClass::GetTotalAmount() const
{
	// Quirk: the running total is an int; each amount is added to it in
	// double and the sum truncated toward zero (the _ftol at 0x7C5F00), so
	// fractions are lost at every step. The int is then returned as a float.
	int total = 0;
	for (int i = 0; i < TiberiumCount; ++i) {
		total = static_cast<int>(static_cast<double>(total) + static_cast<double>(Tiberiums[i]));
	}
	return static_cast<float>(total);
}

// gamemd 0x6C9680 StorageClass::GetAmount(int index) const
float StorageClass::GetAmount(int index) const
{
	// Unchecked index, as in the original.
	return Tiberiums[index];
}

// gamemd 0x6C9690 StorageClass::AddAmount(float amount, int index)
void StorageClass::AddAmount(float amount, int index)
{
	// Unchecked index, as in the original. The sum is formed in double and
	// stored as a float.
	Tiberiums[index] = static_cast<float>(static_cast<double>(amount) + static_cast<double>(Tiberiums[index]));
}

// gamemd 0x6C96B0 StorageClass::RemoveAmount(float amount, int index)
float StorageClass::RemoveAmount(float amount, int index)
{
	// Unchecked index, as in the original.
	float & held = Tiberiums[index];
	// fcomp, then the carry flag alone: "less" and "unordered" both empty
	// the slot.
	if (!(held >= amount)) {
		// Written as held - held rather than 0 so a NaN propagates like the
		// original's. What was held stays on the x87 stack as the result.
		float const removed = held;
		held = static_cast<float>(static_cast<double>(held) - static_cast<double>(held));
		return removed;
	}
	held = static_cast<float>(static_cast<double>(held) - static_cast<double>(amount));
	return amount;
}

// gamemd 0x6C9820 StorageClass::FirstUsedSlot() const (?)
int StorageClass::FirstUsedSlot() const
{
	for (int i = 0; i < TiberiumCount; ++i) {
		if (Tiberiums[i] > 0.0f) {
			return i;
		}
	}
	return -1;
}

// gamemd 0x6C9600 StorageClass::GetTotalValue() const
int StorageClass::GetTotalValue() const
{
	// Types with nothing (or a negative amount) held do not count. The value
	// is Value * amount + total in double, truncated toward zero per type.
	int total = 0;
	for (int i = 0; i < TiberiumCount; ++i) {
		if (Tiberiums[i] > 0.0f) {
			TiberiumClass const * type = TiberiumClass::Array.Items[i];
			total = static_cast<int>(static_cast<double>(type->Value) * static_cast<double>(Tiberiums[i])
				+ static_cast<double>(total));
		}
	}
	return total;
}

// gamemd 0x6C9740 StorageClass::Add(StorageClass *, StorageClass const *) (?)
StorageClass * StorageClass::Add(StorageClass * result, StorageClass const * other)
{
	// fld / fadd / fstp of floats: each sum is made on the x87 (chopped)
	// and stored as a float (chopped again).
	for (int i = 0; i < TiberiumCount; ++i) {
		Tiberiums[i] = FPU::Chop_To_Float(FPU::Chop_Add(other->Tiberiums[i], Tiberiums[i]));
	}
	for (int i = 0; i < TiberiumCount; ++i) {
		result->Tiberiums[i] = Tiberiums[i];
	}
	return result;
}

// gamemd 0x6C96E0 StorageClass::Sum(StorageClass *, StorageClass const *) const (?)
StorageClass * StorageClass::Sum(StorageClass * result, StorageClass const * other) const
{
	// The sums go to a zeroed local first (fld other, fadd this, fstp:
	// chopped twice), then the local to `result`.
	StorageClass local;
	for (int i = 0; i < TiberiumCount; ++i) {
		local.Tiberiums[i] = FPU::Chop_To_Float(FPU::Chop_Add(other->Tiberiums[i], Tiberiums[i]));
	}
	for (int i = 0; i < TiberiumCount; ++i) {
		result->Tiberiums[i] = local.Tiberiums[i];
	}
	return result;
}

// gamemd 0x6C9780 StorageClass::Difference(StorageClass *, StorageClass const *) const (?)
StorageClass * StorageClass::Difference(StorageClass * result, StorageClass const * other) const
{
	// fld this, fsub other, fstp into a zeroed local, then to `result`.
	StorageClass local;
	for (int i = 0; i < TiberiumCount; ++i) {
		local.Tiberiums[i] = FPU::Chop_To_Float(FPU::Chop_Subtract(Tiberiums[i], other->Tiberiums[i]));
	}
	for (int i = 0; i < TiberiumCount; ++i) {
		result->Tiberiums[i] = local.Tiberiums[i];
	}
	return result;
}

// gamemd 0x6C97E0 StorageClass::Subtract(StorageClass *, StorageClass const *) (?)
StorageClass * StorageClass::Subtract(StorageClass * result, StorageClass const * other)
{
	// fld / fsub / fstp of floats: each difference is made on the x87
	// (chopped) and stored as a float (chopped again).
	for (int i = 0; i < TiberiumCount; ++i) {
		Tiberiums[i] = FPU::Chop_To_Float(FPU::Chop_Subtract(Tiberiums[i], other->Tiberiums[i]));
	}
	for (int i = 0; i < TiberiumCount; ++i) {
		result->Tiberiums[i] = Tiberiums[i];
	}
	return result;
}
