#include "runtime/vectorclass.h"

// The templates above are header-only; these instantiations put the
// converted members into the library so they compile with it.
template class VectorClass<void *>;
template class DynamicVectorClass<void *>;

// Instantiations the executable holds as functions of their own; the bodies
// are the templates' (the element types are forward declarations, which is
// all a vector of pointers needs).
class AbstractClass;
class AnimTypeClass;
class FootClass;
class ParticleSystemTypeClass;
class TechnoClass;

// gamemd 0x4E0E80 VectorClass<AbstractClass *>::VectorClass(int, AbstractClass * *)
template VectorClass<AbstractClass *>::VectorClass(int, AbstractClass * *);
// gamemd 0x4E0410 VectorClass<AbstractClass *>::Clear()
template void VectorClass<AbstractClass *>::Clear();
// gamemd 0x45A270 VectorClass<ParticleSystemTypeClass const *>::Clear()
template void VectorClass<ParticleSystemTypeClass const *>::Clear();
// gamemd 0x5251C0 VectorClass<AnimTypeClass const *>::Clear()
template void VectorClass<AnimTypeClass const *>::Clear();
// (FootClass::Array's; the FootClass destructor calls it.)
// gamemd 0x4E0ED0 DynamicVectorClass<FootClass *>::RemoveItem(int)
template bool DynamicVectorClass<FootClass *>::RemoveItem(int);
// (AircraftTrackerClass::CurrentVector's; the selection code at 0x732280
// and after shares the same body.)
// gamemd 0x413A70 DynamicVectorClass<TechnoClass *>::AddItem(TechnoClass * const &)
template bool DynamicVectorClass<TechnoClass *>::AddItem(TechnoClass * const &);

// (The list MapClass::DamageArea collects its victims in; the element is a
// pointer, so the type itself is not needed here.)
struct DamageGroup;
// gamemd 0x48B070 VectorClass<DamageGroup *>::VectorClass(int, DamageGroup * *)
template VectorClass<DamageGroup *>::VectorClass(int, DamageGroup * *);
// (The path finder's word lists; the one instantiation with a two-byte
// element: the block is capacity * 2 bytes.)
// gamemd 0x42DD60 VectorClass<unsigned short>::VectorClass(int, unsigned short *)
template VectorClass<unsigned short>::VectorClass(int, unsigned short *);

// gamemd 0x49FB40 CounterClass::Clear()
void CounterClass::Clear()
{
	for (int i = 0; i < Capacity; ++i) {
		Items[i] = 0;
	}
	Total = 0;
}

// gamemd 0x49FAE0 CounterClass::GetItemCount(int)
int CounterClass::GetItemCount(int index)
{
	int count = Capacity;
	if (count <= index) {
		if (!SetCapacity(index + 10, nullptr)) { // slot 2
			return 0;
		}
		// The counts the growth added start at zero.
		for (; count < Capacity; ++count) {
			Items[count] = 0;
		}
	}
	// Unchecked below 0, as in the original.
	return Items[index];
}

// gamemd 0x49FA00 CounterClass::Increment(int)
int CounterClass::Increment(int index)
{
	int count = Capacity;
	if (count <= index) {
		if (!SetCapacity(index + 10, nullptr)) { // slot 2
			return 0;
		}
		for (; count < Capacity; ++count) {
			Items[count] = 0;
		}
	}
	++Items[index];
	++Total;
	return Items[index];
}
