#include "runtime/storageclass.h"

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
void StorageClass::RemoveAmount(float amount, int index)
{
	// Unchecked index, as in the original.
	float & held = Tiberiums[index];
	if (held < amount) {
		// Written as held - held rather than 0 so a NaN propagates like the
		// original's.
		held = static_cast<float>(static_cast<double>(held) - static_cast<double>(held));
		return;
	}
	held = static_cast<float>(static_cast<double>(held) - static_cast<double>(amount));
}

// gamemd 0x6C9600 StorageClass::GetTotalValue() const
int StorageClass::GetTotalValue() const
{
	// Types with nothing (or a negative amount) held do not count. The value
	// is Value * amount + total in double, truncated toward zero per type.
	int total = 0;
	for (int i = 0; i < TiberiumCount; ++i) {
		if (Tiberiums[i] > 0.0f) {
			TiberiumClass const * type = TiberiumClass::ArrayItems[i];
			total = static_cast<int>(static_cast<double>(type->Value) * static_cast<double>(Tiberiums[i])
				+ static_cast<double>(total));
		}
	}
	return total;
}
