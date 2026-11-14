#include "movie/moviehandle.h"

#include "runtime/vectorclass.h"

// The vector functions the executable holds for MovieHandle * (the list of
// in-game movies, Game::InGameMovies): each is a template body of
// runtime/vectorclass.h again (tools/vectors.py compared its normalized
// pseudocode with a converted instantiation, which ledger/vectors.tsv
// names).
// gamemd 0x75A6F0 VectorClass<MovieHandle *>::~VectorClass() (deleting)
// gamemd 0x75A740 DynamicVectorClass<MovieHandle *>::~DynamicVectorClass() (deleting)
template VectorClass<MovieHandle *>::~VectorClass();
// gamemd 0x75A490 VectorClass<MovieHandle *>::operator==(VectorClass<MovieHandle *> const &) const
template bool VectorClass<MovieHandle *>::operator==(VectorClass<MovieHandle *> const &) const;
// gamemd 0x75A4D0 VectorClass<MovieHandle *>::SetCapacity(int, MovieHandle * *)
template bool VectorClass<MovieHandle *>::SetCapacity(int, MovieHandle * *);
// gamemd 0x75A610 DynamicVectorClass<MovieHandle *>::SetCapacity(int, MovieHandle * *)
template bool DynamicVectorClass<MovieHandle *>::SetCapacity(int, MovieHandle * *);
// gamemd 0x75A580 VectorClass<MovieHandle *>::Clear()
template void VectorClass<MovieHandle *>::Clear();
// gamemd 0x75A430 DynamicVectorClass<MovieHandle *>::Clear()
template void DynamicVectorClass<MovieHandle *>::Clear();
// gamemd 0x75A5B0 VectorClass<MovieHandle *>::FindItemIndex(MovieHandle * const &) const
template int VectorClass<MovieHandle *>::FindItemIndex(MovieHandle * const &) const;
// gamemd 0x75A6C0 DynamicVectorClass<MovieHandle *>::FindItemIndex(MovieHandle * const &) const
template int DynamicVectorClass<MovieHandle *>::FindItemIndex(MovieHandle * const &) const;
// gamemd 0x75A5F0 VectorClass<MovieHandle *>::GetItemIndex(MovieHandle * const *) const
// gamemd 0x75A460 VectorClass<MovieHandle *>::GetItemIndex(MovieHandle * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<MovieHandle *>::GetItemIndex(MovieHandle * const *) const;
// gamemd 0x75A480 VectorClass<MovieHandle *>::GetItem(int) const
template MovieHandle * VectorClass<MovieHandle *>::GetItem(int) const;
