// The vectors of pointers that the random-map generator and the load/save
// dialog it is built on (LoadOptionsClass, MapSeedClass's base) keep: the
// map's regions, the files a search found, and the dialog's file entries.
// None of the element types is converted yet; each is only pointed to.
//
// Each function is the template body of runtime/vectorclass.h again:
// tools/vectors.py compared its normalized pseudocode with a converted
// instantiation, which ledger/vectors.tsv names (the pointer instantiation
// at 0x40B640 .. 0x40BC60).
#include "runtime/vectorclass.h"

class FileEntryClass;
class MapRegionClass;
struct _WIN32_FIND_DATAA;

// gamemd 0x5AD390 VectorClass<MapRegionClass *>::~VectorClass() (deleting)
// gamemd 0x5AD3E0 DynamicVectorClass<MapRegionClass *>::~DynamicVectorClass() (deleting)
template VectorClass<MapRegionClass *>::~VectorClass();
// gamemd 0x5AC6A0 VectorClass<MapRegionClass *>::operator==(VectorClass<MapRegionClass *> const &) const
template bool VectorClass<MapRegionClass *>::operator==(VectorClass<MapRegionClass *> const &) const;
// gamemd 0x5AC6E0 VectorClass<MapRegionClass *>::SetCapacity(int, MapRegionClass * *)
template bool VectorClass<MapRegionClass *>::SetCapacity(int, MapRegionClass * *);
// gamemd 0x5AC820 DynamicVectorClass<MapRegionClass *>::SetCapacity(int, MapRegionClass * *)
template bool DynamicVectorClass<MapRegionClass *>::SetCapacity(int, MapRegionClass * *);
// gamemd 0x5AC790 VectorClass<MapRegionClass *>::Clear()
template void VectorClass<MapRegionClass *>::Clear();
// gamemd 0x5AC3A0 DynamicVectorClass<MapRegionClass *>::Clear()
template void DynamicVectorClass<MapRegionClass *>::Clear();
// gamemd 0x5AC7C0 VectorClass<MapRegionClass *>::FindItemIndex(MapRegionClass * const &) const
template int VectorClass<MapRegionClass *>::FindItemIndex(MapRegionClass * const &) const;
// gamemd 0x5AC8D0 DynamicVectorClass<MapRegionClass *>::FindItemIndex(MapRegionClass * const &) const
template int DynamicVectorClass<MapRegionClass *>::FindItemIndex(MapRegionClass * const &) const;
// gamemd 0x5AC800 VectorClass<MapRegionClass *>::GetItemIndex(MapRegionClass * const *) const
// gamemd 0x5AC3D0 VectorClass<MapRegionClass *>::GetItemIndex(MapRegionClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<MapRegionClass *>::GetItemIndex(MapRegionClass * const *) const;
// gamemd 0x5AC3F0 VectorClass<MapRegionClass *>::GetItem(int) const
template MapRegionClass * VectorClass<MapRegionClass *>::GetItem(int) const;
// gamemd 0x5AD790 DynamicVectorClass<MapRegionClass *>::RemoveItem(int)
template bool DynamicVectorClass<MapRegionClass *>::RemoveItem(int);

// gamemd 0x5AD430 VectorClass<_WIN32_FIND_DATAA *>::~VectorClass() (deleting)
// gamemd 0x5AD480 DynamicVectorClass<_WIN32_FIND_DATAA *>::~DynamicVectorClass() (deleting)
template VectorClass<_WIN32_FIND_DATAA *>::~VectorClass();
// gamemd 0x5ACA60 VectorClass<_WIN32_FIND_DATAA *>::operator==(VectorClass<_WIN32_FIND_DATAA *> const &) const
template bool VectorClass<_WIN32_FIND_DATAA *>::operator==(VectorClass<_WIN32_FIND_DATAA *> const &) const;
// gamemd 0x5ACAA0 VectorClass<_WIN32_FIND_DATAA *>::SetCapacity(int, _WIN32_FIND_DATAA * *)
template bool VectorClass<_WIN32_FIND_DATAA *>::SetCapacity(int, _WIN32_FIND_DATAA * *);
// gamemd 0x5ACBE0 DynamicVectorClass<_WIN32_FIND_DATAA *>::SetCapacity(int, _WIN32_FIND_DATAA * *)
template bool DynamicVectorClass<_WIN32_FIND_DATAA *>::SetCapacity(int, _WIN32_FIND_DATAA * *);
// gamemd 0x5ACB50 VectorClass<_WIN32_FIND_DATAA *>::Clear()
template void VectorClass<_WIN32_FIND_DATAA *>::Clear();
// gamemd 0x5AC4C0 DynamicVectorClass<_WIN32_FIND_DATAA *>::Clear()
template void DynamicVectorClass<_WIN32_FIND_DATAA *>::Clear();
// gamemd 0x5ACB80 VectorClass<_WIN32_FIND_DATAA *>::FindItemIndex(_WIN32_FIND_DATAA * const &) const
template int VectorClass<_WIN32_FIND_DATAA *>::FindItemIndex(_WIN32_FIND_DATAA * const &) const;
// gamemd 0x5ACC90 DynamicVectorClass<_WIN32_FIND_DATAA *>::FindItemIndex(_WIN32_FIND_DATAA * const &) const
template int DynamicVectorClass<_WIN32_FIND_DATAA *>::FindItemIndex(_WIN32_FIND_DATAA * const &) const;
// gamemd 0x5ACBC0 VectorClass<_WIN32_FIND_DATAA *>::GetItemIndex(_WIN32_FIND_DATAA * const *) const
// gamemd 0x5AC4F0 VectorClass<_WIN32_FIND_DATAA *>::GetItemIndex(_WIN32_FIND_DATAA * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<_WIN32_FIND_DATAA *>::GetItemIndex(_WIN32_FIND_DATAA * const *) const;
// gamemd 0x5AC510 VectorClass<_WIN32_FIND_DATAA *>::GetItem(int) const
template _WIN32_FIND_DATAA * VectorClass<_WIN32_FIND_DATAA *>::GetItem(int) const;

// gamemd 0x55A410 VectorClass<FileEntryClass *>::~VectorClass() (deleting)
// gamemd 0x55A460 DynamicVectorClass<FileEntryClass *>::~DynamicVectorClass() (deleting)
template VectorClass<FileEntryClass *>::~VectorClass();
// gamemd 0x55A1B0 VectorClass<FileEntryClass *>::operator==(VectorClass<FileEntryClass *> const &) const
template bool VectorClass<FileEntryClass *>::operator==(VectorClass<FileEntryClass *> const &) const;
// gamemd 0x55A1F0 VectorClass<FileEntryClass *>::SetCapacity(int, FileEntryClass * *)
template bool VectorClass<FileEntryClass *>::SetCapacity(int, FileEntryClass * *);
// gamemd 0x55A330 DynamicVectorClass<FileEntryClass *>::SetCapacity(int, FileEntryClass * *)
template bool DynamicVectorClass<FileEntryClass *>::SetCapacity(int, FileEntryClass * *);
// gamemd 0x55A2A0 VectorClass<FileEntryClass *>::Clear()
template void VectorClass<FileEntryClass *>::Clear();
// gamemd 0x55A150 DynamicVectorClass<FileEntryClass *>::Clear()
template void DynamicVectorClass<FileEntryClass *>::Clear();
// gamemd 0x55A2D0 VectorClass<FileEntryClass *>::FindItemIndex(FileEntryClass * const &) const
template int VectorClass<FileEntryClass *>::FindItemIndex(FileEntryClass * const &) const;
// gamemd 0x55A3E0 DynamicVectorClass<FileEntryClass *>::FindItemIndex(FileEntryClass * const &) const
template int DynamicVectorClass<FileEntryClass *>::FindItemIndex(FileEntryClass * const &) const;
// gamemd 0x55A310 VectorClass<FileEntryClass *>::GetItemIndex(FileEntryClass * const *) const
// gamemd 0x55A180 VectorClass<FileEntryClass *>::GetItemIndex(FileEntryClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<FileEntryClass *>::GetItemIndex(FileEntryClass * const *) const;
// gamemd 0x55A1A0 VectorClass<FileEntryClass *>::GetItem(int) const
template FileEntryClass * VectorClass<FileEntryClass *>::GetItem(int) const;
