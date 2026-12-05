#include "runtime/vectorclass.h"

// The templates above are header-only; these instantiations put the
// converted members into the library so they compile with it.
// The executable's own copies for HWND__ * (UI::ModelessDialogs, ui/ui.cpp,
// vtables 0x7EECAC and 0x7EEC8C) are these, marked here (wave 22a) since
// the whole class is instantiated here once.
// gamemd 0x5D56E0 VectorClass<HWND__ *>::~VectorClass() (deleting)
// gamemd 0x5D5150 VectorClass<HWND__ *>::operator==(VectorClass<HWND__ *> const &) const
// gamemd 0x5D5190 VectorClass<HWND__ *>::SetCapacity(int, HWND__ * *)
// gamemd 0x5D5240 VectorClass<HWND__ *>::Clear()
// gamemd 0x5D5270 VectorClass<HWND__ *>::FindItemIndex(HWND__ * const &) const
// gamemd 0x5D52B0 VectorClass<HWND__ *>::GetItemIndex(HWND__ * const *) const
// gamemd 0x5D50B0 VectorClass<HWND__ *>::GetItemIndex(HWND__ * const *) const (the DynamicVectorClass vtable copy)
// gamemd 0x5D50D0 VectorClass<HWND__ *>::GetItem(int) const
template class VectorClass<void *>;
// gamemd 0x5D5730 DynamicVectorClass<HWND__ *>::~DynamicVectorClass() (deleting)
// gamemd 0x5D52D0 DynamicVectorClass<HWND__ *>::SetCapacity(int, HWND__ * *)
// gamemd 0x5D5080 DynamicVectorClass<HWND__ *>::Clear()
// gamemd 0x5D5380 DynamicVectorClass<HWND__ *>::FindItemIndex(HWND__ * const &) const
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
// (Vtable 0x7E5C24; the colour scheme tables' name lists start with it.)
// gamemd 0x5AD6F0 VectorClass<char *>::VectorClass(int, char * *)
template VectorClass<char *>::VectorClass(int, char * *);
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
// (The type selection's lists, wave 19a: the techno list Game::TypeSelect
// 0x732950 collects into and the name list of Game::SelectedTypeNames
// 0x732D10, both made with operator new.)
// gamemd 0x7342D0 DynamicVectorClass<TechnoClass *>::DynamicVectorClass(int, TechnoClass * *)
template DynamicVectorClass<TechnoClass *>::DynamicVectorClass(int, TechnoClass * *);
// gamemd 0x7343E0 VectorClass<char const *>::VectorClass(int, char const * *)
template VectorClass<char const *>::VectorClass(int, char const * *);
// (?) no caller in the executable: the AddItem of the name list, which
// Game::SelectedTypeNames fills through its own copy in line.
// gamemd 0x734390 DynamicVectorClass<char const *>::AddItem(char const * const &) (as 0x477EC0) (?)
template bool DynamicVectorClass<char const *>::AddItem(char const * const &);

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

// gamemd 0x49FA70 CounterClass::Decrement(int) (?)
int CounterClass::Decrement(int index)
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
	--Items[index];
	--Total;
	return Items[index];
}

#include "platform/com.h"
#include "trigger/triggerimage.h"

// gamemd 0x49F9B0 CounterClass::CounterClass(NoInit) (?)
void CounterClass::ConstructNoInit()
{
	Items = nullptr;       // +0x04
	Capacity = 0;          // +0x08
	IsInitialized = true;  // +0x0C
	IsAllocated = false;   // +0x0D
	Total = 0;             // +0x10
}

// gamemd 0x49FB70 CounterClass::Save(IStream *) const (?)
long CounterClass::Save(IStream * stream) const
{
	unsigned char word[4];
	TriggerImage::Put32(word, 0, static_cast<unsigned>(Total)); // +0x10
	long result = stream->Write(word, 4, nullptr);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The capacity goes through the stack word of the stream argument,
	// from which the loop takes its count.
	int const count = Capacity; // +0x08
	TriggerImage::Put32(word, 0, static_cast<unsigned>(count));
	result = stream->Write(word, 4, nullptr);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		TriggerImage::Put32(word, 0, static_cast<unsigned>(Items[i]));
		result = stream->Write(word, 4, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
	}
	return 0;
}

// gamemd 0x49FBE0 CounterClass::Load(IStream *) (?)
long CounterClass::Load(IStream * stream)
{
	// The loading constructor's work in line (the original tests `this`
	// for null first; dropped).
	ConstructNoInit();
	unsigned char word[4];
	long result = stream->Read(word, 4, nullptr); // into +0x10
	if (static_cast<int>(result) < 0) {
		return result;
	}
	Total = static_cast<int>(TriggerImage::Get32(word, 0));
	// The capacity is read into the stack word of the stream argument; a
	// failed read leaves that word alone, and the answer is then the
	// failure anyway.
	result = stream->Read(word, 4, nullptr);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	int const count = static_cast<int>(TriggerImage::Get32(word, 0));
	// Quirk kept: a capacity of 0 makes SetCapacity call Clear through the
	// vtable, which is CounterClass's, so the Total just read goes back to
	// 0.
	if (!SetCapacity(count, nullptr)) { // slot 2
		return 8; // quirk kept: 8, not an HRESULT
	}
	for (int i = 0; i < count; ++i) {
		result = stream->Read(word, 4, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
		Items[i] = static_cast<int>(TriggerImage::Get32(word, 0));
	}
	return 0;
}

// The vector functions the executable holds for DynamicVectorClass<char *> *:
// each is a template body of runtime/vectorclass.h again (tools/vectors.py
// compared its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x49EFF0 VectorClass<DynamicVectorClass<char *> *>::~VectorClass() (deleting)
// gamemd 0x49F040 DynamicVectorClass<DynamicVectorClass<char *> *>::~DynamicVectorClass() (deleting)
template VectorClass<DynamicVectorClass<char *> *>::~VectorClass();
// gamemd 0x49EB50 VectorClass<DynamicVectorClass<char *> *>::operator==(VectorClass<DynamicVectorClass<char *> *> const &) const
template bool VectorClass<DynamicVectorClass<char *> *>::operator==(VectorClass<DynamicVectorClass<char *> *> const &) const;
// gamemd 0x49EB90 VectorClass<DynamicVectorClass<char *> *>::SetCapacity(int, DynamicVectorClass<char *> * *)
template bool VectorClass<DynamicVectorClass<char *> *>::SetCapacity(int, DynamicVectorClass<char *> * *);
// gamemd 0x49ED30 DynamicVectorClass<DynamicVectorClass<char *> *>::SetCapacity(int, DynamicVectorClass<char *> * *)
template bool DynamicVectorClass<DynamicVectorClass<char *> *>::SetCapacity(int, DynamicVectorClass<char *> * *);
// gamemd 0x49EC40 VectorClass<DynamicVectorClass<char *> *>::Clear()
template void VectorClass<DynamicVectorClass<char *> *>::Clear();
// gamemd 0x49E9B0 DynamicVectorClass<DynamicVectorClass<char *> *>::Clear()
template void DynamicVectorClass<DynamicVectorClass<char *> *>::Clear();
// gamemd 0x49EC70 VectorClass<DynamicVectorClass<char *> *>::FindItemIndex(DynamicVectorClass<char *> * const &) const
template int VectorClass<DynamicVectorClass<char *> *>::FindItemIndex(DynamicVectorClass<char *> * const &) const;
// gamemd 0x49EDE0 DynamicVectorClass<DynamicVectorClass<char *> *>::FindItemIndex(DynamicVectorClass<char *> * const &) const
template int DynamicVectorClass<DynamicVectorClass<char *> *>::FindItemIndex(DynamicVectorClass<char *> * const &) const;
// gamemd 0x49ECB0 VectorClass<DynamicVectorClass<char *> *>::GetItemIndex(DynamicVectorClass<char *> * const *) const
// gamemd 0x49E9E0 VectorClass<DynamicVectorClass<char *> *>::GetItemIndex(DynamicVectorClass<char *> * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<DynamicVectorClass<char *> *>::GetItemIndex(DynamicVectorClass<char *> * const *) const;
// gamemd 0x49EA00 VectorClass<DynamicVectorClass<char *> *>::GetItem(int) const
template DynamicVectorClass<char *> * VectorClass<DynamicVectorClass<char *> *>::GetItem(int) const;

// The vector functions the executable holds for bool: each is a template body
// of runtime/vectorclass.h again (tools/vectors.py compared its normalized
// pseudocode with a converted instantiation, which ledger/vectors.tsv names).
// gamemd 0x510360 VectorClass<bool>::~VectorClass() (deleting)
// gamemd 0x5103B0 DynamicVectorClass<bool>::~DynamicVectorClass() (deleting)
template VectorClass<bool>::~VectorClass();

// The vector functions the executable holds for char *: each is a template
// body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x49EFA0 VectorClass<char *>::~VectorClass() (deleting)
// gamemd 0x49EE10 DynamicVectorClass<char *>::~DynamicVectorClass() (deleting)
template VectorClass<char *>::~VectorClass();
// gamemd 0x49EA30 VectorClass<char *>::operator==(VectorClass<char *> const &) const
template bool VectorClass<char *>::operator==(VectorClass<char *> const &) const;
// gamemd 0x49EE60 VectorClass<char *>::SetCapacity(int, char * *)
template bool VectorClass<char *>::SetCapacity(int, char * *);
// gamemd 0x49EA70 DynamicVectorClass<char *>::SetCapacity(int, char * *)
template bool DynamicVectorClass<char *>::SetCapacity(int, char * *);
// gamemd 0x49EF10 VectorClass<char *>::Clear()
template void VectorClass<char *>::Clear();
// gamemd 0x49E950 DynamicVectorClass<char *>::Clear()
template void DynamicVectorClass<char *>::Clear();
// gamemd 0x49EF40 VectorClass<char *>::FindItemIndex(char * const &) const
template int VectorClass<char *>::FindItemIndex(char * const &) const;
// gamemd 0x49EB20 DynamicVectorClass<char *>::FindItemIndex(char * const &) const
template int DynamicVectorClass<char *>::FindItemIndex(char * const &) const;
// gamemd 0x49EF80 VectorClass<char *>::GetItemIndex(char * const *) const
// gamemd 0x49E980 VectorClass<char *>::GetItemIndex(char * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<char *>::GetItemIndex(char * const *) const;
// gamemd 0x49E9A0 VectorClass<char *>::GetItem(int) const
template char * VectorClass<char *>::GetItem(int) const;

// The vector functions the executable holds for char const *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x5C0D30 VectorClass<char const *>::~VectorClass() (deleting)
// gamemd 0x5C0D80 DynamicVectorClass<char const *>::~DynamicVectorClass() (deleting)
template VectorClass<char const *>::~VectorClass();
// gamemd 0x5C0AD0 VectorClass<char const *>::operator==(VectorClass<char const *> const &) const
template bool VectorClass<char const *>::operator==(VectorClass<char const *> const &) const;
// gamemd 0x5C0B10 VectorClass<char const *>::SetCapacity(int, char const * *)
template bool VectorClass<char const *>::SetCapacity(int, char const * *);
// gamemd 0x5C0C50 DynamicVectorClass<char const *>::SetCapacity(int, char const * *)
template bool DynamicVectorClass<char const *>::SetCapacity(int, char const * *);
// gamemd 0x5C0BC0 VectorClass<char const *>::Clear()
template void VectorClass<char const *>::Clear();
// gamemd 0x5C0A70 DynamicVectorClass<char const *>::Clear()
template void DynamicVectorClass<char const *>::Clear();
// gamemd 0x5C0BF0 VectorClass<char const *>::FindItemIndex(char const * const &) const
template int VectorClass<char const *>::FindItemIndex(char const * const &) const;
// gamemd 0x5C0D00 DynamicVectorClass<char const *>::FindItemIndex(char const * const &) const
template int DynamicVectorClass<char const *>::FindItemIndex(char const * const &) const;
// gamemd 0x5C0C30 VectorClass<char const *>::GetItemIndex(char const * const *) const
// gamemd 0x5C0AA0 VectorClass<char const *>::GetItemIndex(char const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<char const *>::GetItemIndex(char const * const *) const;
// gamemd 0x5C0AC0 VectorClass<char const *>::GetItem(int) const
template char const * VectorClass<char const *>::GetItem(int) const;

// The vector functions the executable holds for double: each is a template
// body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x5AD5C0 VectorClass<double>::~VectorClass() (deleting)
// gamemd 0x5AD610 DynamicVectorClass<double>::~DynamicVectorClass() (deleting)
template VectorClass<double>::~VectorClass();
// gamemd 0x5AD1F0 VectorClass<double>::Clear()
template void VectorClass<double>::Clear();
// gamemd 0x5AC5F0 DynamicVectorClass<double>::Clear()
template void DynamicVectorClass<double>::Clear();
// gamemd 0x5AD270 VectorClass<double>::GetItemIndex(double const *) const
// gamemd 0x5AC620 VectorClass<double>::GetItemIndex(double const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<double>::GetItemIndex(double const *) const;
// gamemd 0x5AD130 VectorClass<double>::SetCapacity(int, double *)
template bool VectorClass<double>::SetCapacity(int, double *);
// gamemd 0x5AD290 DynamicVectorClass<double>::SetCapacity(int, double *)
template bool DynamicVectorClass<double>::SetCapacity(int, double *);

// The vector functions the executable holds for int: each is a template body
// of runtime/vectorclass.h again (tools/vectors.py compared its normalized
// pseudocode with a converted instantiation, which ledger/vectors.tsv names).
// gamemd 0x478630 VectorClass<int>::~VectorClass() (deleting)
// gamemd 0x477B10 DynamicVectorClass<int>::~DynamicVectorClass() (deleting)
// gamemd 0x477990 TypeList<int>::~TypeList() (deleting)
template VectorClass<int>::~VectorClass();
// gamemd 0x477840 DynamicVectorClass<int>::Clear()
template void DynamicVectorClass<int>::Clear();
// gamemd 0x477F10 DynamicVectorClass<int>::FindItemIndex(int const &) const
template int DynamicVectorClass<int>::FindItemIndex(int const &) const;
// gamemd 0x477870 VectorClass<int>::GetItemIndex(int const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<int>::GetItemIndex(int const *) const;

// The vector functions the executable holds for unsigned char: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x74BFA0 VectorClass<unsigned char>::~VectorClass() (deleting)
template VectorClass<unsigned char>::~VectorClass();
// gamemd 0x74C0E0 VectorClass<unsigned char>::Clear()
template void VectorClass<unsigned char>::Clear();
// The rest of its vtable (0x7F65F4, wave 24a), the same bodies as bool's
// (ledger/vectors.tsv: references 0x50F9A0, 0x50F9E0, 0x50FAC0, 0x50E730,
// 0x50E750).
// gamemd 0x74BFF0 VectorClass<unsigned char>::operator==(VectorClass<unsigned char> const &) const
template bool VectorClass<unsigned char>::operator==(VectorClass<unsigned char> const &) const;
// gamemd 0x74C030 VectorClass<unsigned char>::SetCapacity(int, unsigned char *)
template bool VectorClass<unsigned char>::SetCapacity(int, unsigned char *);
// gamemd 0x74C110 VectorClass<unsigned char>::FindItemIndex(unsigned char const &) const
template int VectorClass<unsigned char>::FindItemIndex(unsigned char const &) const;
// gamemd 0x74C150 VectorClass<unsigned char>::GetItemIndex(unsigned char const *) const
template int VectorClass<unsigned char>::GetItemIndex(unsigned char const *) const;
// gamemd 0x74BF90 VectorClass<unsigned char>::GetItem(int) const
template unsigned char VectorClass<unsigned char>::GetItem(int) const;

// The vector functions the executable holds for unsigned char *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x7B4580 VectorClass<unsigned char *>::~VectorClass() (deleting)
// gamemd 0x7B45D0 DynamicVectorClass<unsigned char *>::~DynamicVectorClass() (deleting)
template VectorClass<unsigned char *>::~VectorClass();
// gamemd 0x7B4320 VectorClass<unsigned char *>::operator==(VectorClass<unsigned char *> const &) const
template bool VectorClass<unsigned char *>::operator==(VectorClass<unsigned char *> const &) const;
// gamemd 0x7B4360 VectorClass<unsigned char *>::SetCapacity(int, unsigned char * *)
template bool VectorClass<unsigned char *>::SetCapacity(int, unsigned char * *);
// gamemd 0x7B44A0 DynamicVectorClass<unsigned char *>::SetCapacity(int, unsigned char * *)
template bool DynamicVectorClass<unsigned char *>::SetCapacity(int, unsigned char * *);
// gamemd 0x7B4410 VectorClass<unsigned char *>::Clear()
template void VectorClass<unsigned char *>::Clear();
// gamemd 0x7B42C0 DynamicVectorClass<unsigned char *>::Clear()
template void DynamicVectorClass<unsigned char *>::Clear();
// gamemd 0x7B4440 VectorClass<unsigned char *>::FindItemIndex(unsigned char * const &) const
template int VectorClass<unsigned char *>::FindItemIndex(unsigned char * const &) const;
// gamemd 0x7B4550 DynamicVectorClass<unsigned char *>::FindItemIndex(unsigned char * const &) const
template int DynamicVectorClass<unsigned char *>::FindItemIndex(unsigned char * const &) const;
// gamemd 0x7B4480 VectorClass<unsigned char *>::GetItemIndex(unsigned char * const *) const
// gamemd 0x7B42F0 VectorClass<unsigned char *>::GetItemIndex(unsigned char * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<unsigned char *>::GetItemIndex(unsigned char * const *) const;
// gamemd 0x7B4310 VectorClass<unsigned char *>::GetItem(int) const
template unsigned char * VectorClass<unsigned char *>::GetItem(int) const;

// The vector functions the executable holds for unsigned int: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x42DB10 VectorClass<unsigned int>::~VectorClass() (deleting)
// gamemd 0x42DB60 DynamicVectorClass<unsigned int>::~DynamicVectorClass() (deleting)
template VectorClass<unsigned int>::~VectorClass();
// gamemd 0x42D600 VectorClass<unsigned int>::operator==(VectorClass<unsigned int> const &) const
template bool VectorClass<unsigned int>::operator==(VectorClass<unsigned int> const &) const;
// gamemd 0x42D640 VectorClass<unsigned int>::SetCapacity(int, unsigned int *)
template bool VectorClass<unsigned int>::SetCapacity(int, unsigned int *);
// gamemd 0x42D780 DynamicVectorClass<unsigned int>::SetCapacity(int, unsigned int *)
template bool DynamicVectorClass<unsigned int>::SetCapacity(int, unsigned int *);
// gamemd 0x42D6F0 VectorClass<unsigned int>::Clear()
template void VectorClass<unsigned int>::Clear();
// gamemd 0x42D540 DynamicVectorClass<unsigned int>::Clear()
template void DynamicVectorClass<unsigned int>::Clear();
// gamemd 0x42D720 VectorClass<unsigned int>::FindItemIndex(unsigned int const &) const
template int VectorClass<unsigned int>::FindItemIndex(unsigned int const &) const;
// gamemd 0x42D880 DynamicVectorClass<unsigned int>::FindItemIndex(unsigned int const &) const
template int DynamicVectorClass<unsigned int>::FindItemIndex(unsigned int const &) const;
// gamemd 0x42D760 VectorClass<unsigned int>::GetItemIndex(unsigned int const *) const
// gamemd 0x42D570 VectorClass<unsigned int>::GetItemIndex(unsigned int const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<unsigned int>::GetItemIndex(unsigned int const *) const;
// gamemd 0x42D590 VectorClass<unsigned int>::GetItem(int) const
template unsigned int VectorClass<unsigned int>::GetItem(int) const;

// The vector functions the executable holds for unsigned long: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x6C6480 VectorClass<unsigned long>::~VectorClass() (deleting)
// gamemd 0x6C64D0 DynamicVectorClass<unsigned long>::~DynamicVectorClass() (deleting)
template VectorClass<unsigned long>::~VectorClass();
// gamemd 0x6C61D0 VectorClass<unsigned long>::operator==(VectorClass<unsigned long> const &) const
template bool VectorClass<unsigned long>::operator==(VectorClass<unsigned long> const &) const;
// gamemd 0x6C6210 VectorClass<unsigned long>::SetCapacity(int, unsigned long *)
template bool VectorClass<unsigned long>::SetCapacity(int, unsigned long *);
// gamemd 0x6C6350 DynamicVectorClass<unsigned long>::SetCapacity(int, unsigned long *)
template bool DynamicVectorClass<unsigned long>::SetCapacity(int, unsigned long *);
// gamemd 0x6C62C0 VectorClass<unsigned long>::Clear()
template void VectorClass<unsigned long>::Clear();
// gamemd 0x6BED50 DynamicVectorClass<unsigned long>::Clear()
template void DynamicVectorClass<unsigned long>::Clear();
// gamemd 0x6C62F0 VectorClass<unsigned long>::FindItemIndex(unsigned long const &) const
template int VectorClass<unsigned long>::FindItemIndex(unsigned long const &) const;
// gamemd 0x6C6450 DynamicVectorClass<unsigned long>::FindItemIndex(unsigned long const &) const
template int DynamicVectorClass<unsigned long>::FindItemIndex(unsigned long const &) const;
// gamemd 0x6C6330 VectorClass<unsigned long>::GetItemIndex(unsigned long const *) const
// gamemd 0x6BED80 VectorClass<unsigned long>::GetItemIndex(unsigned long const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<unsigned long>::GetItemIndex(unsigned long const *) const;
// gamemd 0x6BEDA0 VectorClass<unsigned long>::GetItem(int) const
template unsigned long VectorClass<unsigned long>::GetItem(int) const;

// The vector functions the executable holds for unsigned short: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x42DBB0 VectorClass<unsigned short>::~VectorClass() (deleting)
// gamemd 0x42DC00 DynamicVectorClass<unsigned short>::~DynamicVectorClass() (deleting)
template VectorClass<unsigned short>::~VectorClass();
// gamemd 0x42D8F0 VectorClass<unsigned short>::SetCapacity(int, unsigned short *)
template bool VectorClass<unsigned short>::SetCapacity(int, unsigned short *);
// gamemd 0x42DA30 DynamicVectorClass<unsigned short>::SetCapacity(int, unsigned short *)
template bool DynamicVectorClass<unsigned short>::SetCapacity(int, unsigned short *);
// gamemd 0x42D9A0 VectorClass<unsigned short>::Clear()
template void VectorClass<unsigned short>::Clear();
// gamemd 0x42D5A0 DynamicVectorClass<unsigned short>::Clear()
template void DynamicVectorClass<unsigned short>::Clear();
// gamemd 0x42DA10 VectorClass<unsigned short>::GetItemIndex(unsigned short const *) const
// gamemd 0x42D5D0 VectorClass<unsigned short>::GetItemIndex(unsigned short const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<unsigned short>::GetItemIndex(unsigned short const *) const;
// The four below over 2-byte items (vectors.tsv: "differs" by the element
// size only; read in the disassembly, wave 15b): the item comparisons are
// 16-bit, GetItem reads a word.
// gamemd 0x42D8B0 VectorClass<unsigned short>::operator==(VectorClass<unsigned short> const &) const
template bool VectorClass<unsigned short>::operator==(VectorClass<unsigned short> const &) const;
// gamemd 0x42D9D0 VectorClass<unsigned short>::FindItemIndex(unsigned short const &) const
template int VectorClass<unsigned short>::FindItemIndex(unsigned short const &) const;
// gamemd 0x42DAE0 DynamicVectorClass<unsigned short>::FindItemIndex(unsigned short const &) const
template int DynamicVectorClass<unsigned short>::FindItemIndex(unsigned short const &) const;
// gamemd 0x42D5F0 VectorClass<unsigned short>::GetItem(int) const
template unsigned short VectorClass<unsigned short>::GetItem(int) const;

// The vector functions the executable holds for unsigned short *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x54A710 VectorClass<unsigned short *>::~VectorClass() (deleting)
// gamemd 0x54A760 DynamicVectorClass<unsigned short *>::~DynamicVectorClass() (deleting)
template VectorClass<unsigned short *>::~VectorClass();
// gamemd 0x54A250 VectorClass<unsigned short *>::operator==(VectorClass<unsigned short *> const &) const
template bool VectorClass<unsigned short *>::operator==(VectorClass<unsigned short *> const &) const;
// gamemd 0x54A290 VectorClass<unsigned short *>::SetCapacity(int, unsigned short * *)
template bool VectorClass<unsigned short *>::SetCapacity(int, unsigned short * *);
// gamemd 0x54A3D0 DynamicVectorClass<unsigned short *>::SetCapacity(int, unsigned short * *)
template bool DynamicVectorClass<unsigned short *>::SetCapacity(int, unsigned short * *);
// gamemd 0x54A340 VectorClass<unsigned short *>::Clear()
template void VectorClass<unsigned short *>::Clear();
// gamemd 0x54A190 DynamicVectorClass<unsigned short *>::Clear()
template void DynamicVectorClass<unsigned short *>::Clear();
// gamemd 0x54A370 VectorClass<unsigned short *>::FindItemIndex(unsigned short * const &) const
template int VectorClass<unsigned short *>::FindItemIndex(unsigned short * const &) const;
// gamemd 0x54A480 DynamicVectorClass<unsigned short *>::FindItemIndex(unsigned short * const &) const
template int DynamicVectorClass<unsigned short *>::FindItemIndex(unsigned short * const &) const;
// gamemd 0x54A3B0 VectorClass<unsigned short *>::GetItemIndex(unsigned short * const *) const
// gamemd 0x54A1C0 VectorClass<unsigned short *>::GetItemIndex(unsigned short * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<unsigned short *>::GetItemIndex(unsigned short * const *) const;
// gamemd 0x54A1E0 VectorClass<unsigned short *>::GetItem(int) const
template unsigned short * VectorClass<unsigned short *>::GetItem(int) const;

// The vector functions the executable holds for unsigned short const *: each
// is a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x5584A0 VectorClass<unsigned short const *>::~VectorClass() (deleting)
// gamemd 0x558130 DynamicVectorClass<unsigned short const *>::~DynamicVectorClass() (deleting)
template VectorClass<unsigned short const *>::~VectorClass();
// gamemd 0x558240 VectorClass<unsigned short const *>::operator==(VectorClass<unsigned short const *> const &) const
template bool VectorClass<unsigned short const *>::operator==(VectorClass<unsigned short const *> const &) const;
// gamemd 0x4B5830 VectorClass<unsigned short const *>::operator=(VectorClass<unsigned short const *> const &)
template VectorClass<unsigned short const *> & VectorClass<unsigned short const *>::operator=(VectorClass<unsigned short const *> const &);
// gamemd 0x558280 VectorClass<unsigned short const *>::SetCapacity(int, unsigned short const * *)
template bool VectorClass<unsigned short const *>::SetCapacity(int, unsigned short const * *);
// gamemd 0x5583C0 DynamicVectorClass<unsigned short const *>::SetCapacity(int, unsigned short const * *)
template bool DynamicVectorClass<unsigned short const *>::SetCapacity(int, unsigned short const * *);
// gamemd 0x558330 VectorClass<unsigned short const *>::Clear()
template void VectorClass<unsigned short const *>::Clear();
// gamemd 0x5581E0 DynamicVectorClass<unsigned short const *>::Clear()
template void DynamicVectorClass<unsigned short const *>::Clear();
// gamemd 0x558360 VectorClass<unsigned short const *>::FindItemIndex(unsigned short const * const &) const
template int VectorClass<unsigned short const *>::FindItemIndex(unsigned short const * const &) const;
// gamemd 0x558470 DynamicVectorClass<unsigned short const *>::FindItemIndex(unsigned short const * const &) const
template int DynamicVectorClass<unsigned short const *>::FindItemIndex(unsigned short const * const &) const;
// gamemd 0x5583A0 VectorClass<unsigned short const *>::GetItemIndex(unsigned short const * const *) const
// gamemd 0x558210 VectorClass<unsigned short const *>::GetItemIndex(unsigned short const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<unsigned short const *>::GetItemIndex(unsigned short const * const *) const;
// gamemd 0x558230 VectorClass<unsigned short const *>::GetItem(int) const
template unsigned short const * VectorClass<unsigned short const *>::GetItem(int) const;

#include "map/mapclass.h"

// The zone code's connection list (MapClass 0x581F90 and after clear it):
// the template's body again (tools/vectors.py matched it with 0x40BA50).
// gamemd 0x40B270 VectorClass<SubzoneConnectionStruct>::Clear()
template void VectorClass<SubzoneConnectionStruct>::Clear();

// gamemd 0x49FC80 CounterClass::Reserve(int) (?)
bool CounterClass_Reserve(CounterClass & counter, int index)
{
	int count = counter.Capacity; // +0x08
	if (index < count) {
		return true;
	}
	if (!counter.SetCapacity(index + 10, nullptr)) { // slot 2
		return false;
	}
	for (; count < counter.Capacity; ++count) {
		counter.Items[count] = 0; // +0x04
	}
	return true;
}
