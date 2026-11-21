// The constructors of the vectors the random-map generator builds on its
// stack and in its objects (VectorClass's (capacity, items) constructor,
// each with its own instantiation's vtable): its regions (0x58D620,
// 0x594B50), the cells it marks (0x59B740), the files a search found
// (0x595CE0) and a list of doubles (0x5A23A0). None of the element types
// but double is converted yet; each is only pointed to.
//
// Each is the template body of runtime/vectorclass.h again: the given
// items, else a new block of `capacity` elements counted as owned even when
// the allocator returned null. Wave 17b, middle range.
#include "runtime/vectorclass.h"

class CellClass;
class MapRegionClass;
struct _WIN32_FIND_DATAA;

// gamemd 0x5AD740 VectorClass<MapRegionClass *>::VectorClass(int, MapRegionClass * *)
template VectorClass<MapRegionClass *>::VectorClass(int, MapRegionClass * *);
// gamemd 0x5AD820 VectorClass<CellClass *>::VectorClass(int, CellClass * *)
template VectorClass<CellClass *>::VectorClass(int, CellClass * *);
// gamemd 0x5AD9F0 VectorClass<_WIN32_FIND_DATAA *>::VectorClass(int, _WIN32_FIND_DATAA * *)
template VectorClass<_WIN32_FIND_DATAA *>::VectorClass(int, _WIN32_FIND_DATAA * *);
// gamemd 0x5ADAB0 VectorClass<double>::VectorClass(int, double *)
template VectorClass<double>::VectorClass(int, double *);

// The double vector's slots no other file instantiates (wave 20a): the
// template bodies again, as for the rest of VectorClass<double> in
// runtime/vectorclass.cpp.
// gamemd 0x5AD0F0 VectorClass<double>::operator==(VectorClass<double> const &) const
template bool VectorClass<double>::operator==(VectorClass<double> const &) const;
// gamemd 0x5AD220 VectorClass<double>::FindItemIndex(double const &) const
template int VectorClass<double>::FindItemIndex(double const &) const;
// gamemd 0x5AD350 DynamicVectorClass<double>::FindItemIndex(double const &) const
template int DynamicVectorClass<double>::FindItemIndex(double const &) const;
// gamemd 0x5AC640 VectorClass<double>::GetItem(int) const
template double VectorClass<double>::GetItem(int) const;
