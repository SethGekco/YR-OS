// The vector of rectangles the shell's engine keeps its dirty rectangles in
// (MSEngine::DirtyRects, vtable 0x7ED970) and its DynamicVectorClass
// (vtable 0x7ED99C; 0x59AD10 of the map generator has one on its stack).
// The executable's element is TRect<int>, the rectangle RectangleStruct is.
//
// Each function is the template body of runtime/vectorclass.h again with a
// 16-byte element, the four fields copied one by one and compared all four
// (the rectangle comparison is in shell/msengine.h): ledger/vectors.tsv
// names the converted instantiation each one's normalized pseudocode
// matches (the pointer instantiation at 0x40B640 .. 0x40BC60, BaseNodeClass's
// SetCapacity pair 0x42F9C0 and 0x42F4F0), or "differs" where only the
// element's comparison or copy makes the difference. Wave 17b, middle range.
#include "shell/msengine.h"

// gamemd 0x5ADA40 VectorClass<RectangleStruct>::VectorClass(int, RectangleStruct *)
template VectorClass<RectangleStruct>::VectorClass(int, RectangleStruct *);
// gamemd 0x5AD4D0 VectorClass<RectangleStruct>::~VectorClass() (deleting)
// gamemd 0x5AD520 DynamicVectorClass<RectangleStruct>::~DynamicVectorClass() (deleting)
template VectorClass<RectangleStruct>::~VectorClass();
// gamemd 0x5ACCC0 VectorClass<RectangleStruct>::operator==(VectorClass<RectangleStruct> const &) const
template bool VectorClass<RectangleStruct>::operator==(VectorClass<RectangleStruct> const &) const;
// gamemd 0x5ACD30 VectorClass<RectangleStruct>::SetCapacity(int, RectangleStruct *)
template bool VectorClass<RectangleStruct>::SetCapacity(int, RectangleStruct *);
// gamemd 0x5ACED0 DynamicVectorClass<RectangleStruct>::SetCapacity(int, RectangleStruct *)
template bool DynamicVectorClass<RectangleStruct>::SetCapacity(int, RectangleStruct *);
// gamemd 0x5ACE20 VectorClass<RectangleStruct>::Clear()
template void VectorClass<RectangleStruct>::Clear();
// gamemd 0x5AC520 DynamicVectorClass<RectangleStruct>::Clear()
template void DynamicVectorClass<RectangleStruct>::Clear();
// gamemd 0x5ACE50 VectorClass<RectangleStruct>::FindItemIndex(RectangleStruct const &) const
template int VectorClass<RectangleStruct>::FindItemIndex(RectangleStruct const &) const;
// gamemd 0x5ACFC0 DynamicVectorClass<RectangleStruct>::FindItemIndex(RectangleStruct const &) const
template int DynamicVectorClass<RectangleStruct>::FindItemIndex(RectangleStruct const &) const;
// gamemd 0x5ACEB0 VectorClass<RectangleStruct>::GetItemIndex(RectangleStruct const *) const
// gamemd 0x5AC550 VectorClass<RectangleStruct>::GetItemIndex(RectangleStruct const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<RectangleStruct>::GetItemIndex(RectangleStruct const *) const;
// gamemd 0x5AC570 VectorClass<RectangleStruct>::GetItem(int) const
template RectangleStruct VectorClass<RectangleStruct>::GetItem(int) const;
