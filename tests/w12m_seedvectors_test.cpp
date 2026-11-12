// VERIFIES 0x5AD390 (VectorClass<MapRegionClass *>::~VectorClass(), deleting)
// VERIFIES 0x5AD3E0 (DynamicVectorClass<MapRegionClass *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x5AC6A0 (VectorClass<MapRegionClass *>::operator==(VectorClass<MapRegionClass *> const &) const)
// VERIFIES 0x5AC6E0 (VectorClass<MapRegionClass *>::SetCapacity(int, MapRegionClass * *))
// VERIFIES 0x5AC820 (DynamicVectorClass<MapRegionClass *>::SetCapacity(int, MapRegionClass * *))
// VERIFIES 0x5AC790 (VectorClass<MapRegionClass *>::Clear())
// VERIFIES 0x5AC3A0 (DynamicVectorClass<MapRegionClass *>::Clear())
// VERIFIES 0x5AC7C0 (VectorClass<MapRegionClass *>::FindItemIndex(MapRegionClass * const &) const)
// VERIFIES 0x5AC8D0 (DynamicVectorClass<MapRegionClass *>::FindItemIndex(MapRegionClass * const &) const)
// VERIFIES 0x5AC800 (VectorClass<MapRegionClass *>::GetItemIndex(MapRegionClass * const *) const)
// VERIFIES 0x5AC3D0 (VectorClass<MapRegionClass *>::GetItemIndex(MapRegionClass * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x5AC3F0 (VectorClass<MapRegionClass *>::GetItem(int) const)
// VERIFIES 0x5AD430 (VectorClass<_WIN32_FIND_DATAA *>::~VectorClass(), deleting)
// VERIFIES 0x5AD480 (DynamicVectorClass<_WIN32_FIND_DATAA *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x5ACA60 (VectorClass<_WIN32_FIND_DATAA *>::operator==(VectorClass<_WIN32_FIND_DATAA *> const &) const)
// VERIFIES 0x5ACAA0 (VectorClass<_WIN32_FIND_DATAA *>::SetCapacity(int, _WIN32_FIND_DATAA * *))
// VERIFIES 0x5ACBE0 (DynamicVectorClass<_WIN32_FIND_DATAA *>::SetCapacity(int, _WIN32_FIND_DATAA * *))
// VERIFIES 0x5ACB50 (VectorClass<_WIN32_FIND_DATAA *>::Clear())
// VERIFIES 0x5AC4C0 (DynamicVectorClass<_WIN32_FIND_DATAA *>::Clear())
// VERIFIES 0x5ACB80 (VectorClass<_WIN32_FIND_DATAA *>::FindItemIndex(_WIN32_FIND_DATAA * const &) const)
// VERIFIES 0x5ACC90 (DynamicVectorClass<_WIN32_FIND_DATAA *>::FindItemIndex(_WIN32_FIND_DATAA * const &) const)
// VERIFIES 0x5ACBC0 (VectorClass<_WIN32_FIND_DATAA *>::GetItemIndex(_WIN32_FIND_DATAA * const *) const)
// VERIFIES 0x5AC4F0 (VectorClass<_WIN32_FIND_DATAA *>::GetItemIndex(_WIN32_FIND_DATAA * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x5AC510 (VectorClass<_WIN32_FIND_DATAA *>::GetItem(int) const)
// VERIFIES 0x55A410 (VectorClass<FileEntryClass *>::~VectorClass(), deleting)
// VERIFIES 0x55A460 (DynamicVectorClass<FileEntryClass *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x55A1B0 (VectorClass<FileEntryClass *>::operator==(VectorClass<FileEntryClass *> const &) const)
// VERIFIES 0x55A1F0 (VectorClass<FileEntryClass *>::SetCapacity(int, FileEntryClass * *))
// VERIFIES 0x55A330 (DynamicVectorClass<FileEntryClass *>::SetCapacity(int, FileEntryClass * *))
// VERIFIES 0x55A2A0 (VectorClass<FileEntryClass *>::Clear())
// VERIFIES 0x55A150 (DynamicVectorClass<FileEntryClass *>::Clear())
// VERIFIES 0x55A2D0 (VectorClass<FileEntryClass *>::FindItemIndex(FileEntryClass * const &) const)
// VERIFIES 0x55A3E0 (DynamicVectorClass<FileEntryClass *>::FindItemIndex(FileEntryClass * const &) const)
// VERIFIES 0x55A310 (VectorClass<FileEntryClass *>::GetItemIndex(FileEntryClass * const *) const)
// VERIFIES 0x55A180 (VectorClass<FileEntryClass *>::GetItemIndex(FileEntryClass * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x55A1A0 (VectorClass<FileEntryClass *>::GetItem(int) const)
//
// The random-map generator's and the load/save dialog's vector functions
// claimed in wave 12b (middle range), by tools/vectors.py's showing: each is
// the template body of runtime/vectorclass.h again (ledger/vectors.tsv names
// the converted instantiation its normalized pseudocode equals). The checks
// are the shared ones of w9v_vectors.h, by hand from the template bodies;
// the comment above each call lists the addresses it pins.
#include "w9v_vectors.h"

class FileEntryClass;
class MapRegionClass;
struct _WIN32_FIND_DATAA;

int main()
{
	using namespace w9v;

	// 0x5AC3F0, 0x5AC6A0, 0x5AC6E0, 0x5AC790, 0x5AC7C0, 0x5AC800, 0x5AD390
	TestVector<MapRegionClass *>("MapRegionClass *");
	// 0x5AC3A0, 0x5AC3D0, 0x5AC820, 0x5AC8D0, 0x5AD3E0
	TestDynamic<MapRegionClass *>("MapRegionClass *");
	// 0x5AC510, 0x5ACA60, 0x5ACAA0, 0x5ACB50, 0x5ACB80, 0x5ACBC0, 0x5AD430
	TestVector<_WIN32_FIND_DATAA *>("_WIN32_FIND_DATAA *");
	// 0x5AC4C0, 0x5AC4F0, 0x5ACBE0, 0x5ACC90, 0x5AD480
	TestDynamic<_WIN32_FIND_DATAA *>("_WIN32_FIND_DATAA *");
	// 0x55A1A0, 0x55A1B0, 0x55A1F0, 0x55A2A0, 0x55A2D0, 0x55A310, 0x55A410
	TestVector<FileEntryClass *>("FileEntryClass *");
	// 0x55A150, 0x55A180, 0x55A330, 0x55A3E0, 0x55A460
	TestDynamic<FileEntryClass *>("FileEntryClass *");
	return Finish();
}
