#include "movie/moviehandle.h"

#include "graphics/surface.h"
#include "movie/binkmoviehandle.h"
#include "movie/binkplayer.h"
#include "movie/movie.h"
#include "movie/vqmoviehandle.h"
#include "movie/vqaplayer.h"
#include "runtime/vectorclass.h"

#include "platform/stricmp.h"

#include <cstring>
#include <new>

// gamemd 0x5C07D0 OwnerDraw::InitMovieHandle(const char*, DSurface*, RectangleStruct*)
MovieHandle * OwnerDraw::InitMovieHandle(char const * name, Surface * surface, RectangleStruct * rect)
{
	if (surface == nullptr) {
		return nullptr;
	}
	char file[0xC8]{}; // the file name found (the original's stack buffer)
	if (!Game::FindMovieFile(name, file, 1)) { // 0x5C0640
		return nullptr;
	}
	RectangleStruct area;
	if (rect != nullptr) {
		area = *rect;
	} else {
		RectangleStruct bounds;
		area = *surface->GetRect(&bounds); // slot 30
	}
	char const * const extension = std::strrchr(file, '.'); // 0x7C8DF0
	if (extension != nullptr && Platform_Stricmp(extension, ".BIK") == 0) { // 0x7C8D20, 0x82D9CC
		// The log line (0x4068E0, 0x82D9B4) is dropped.
		BinkPlayer * const player = new (std::nothrow) BinkPlayer(file, surface); // 0x34 bytes; 0x4326C0
		// FIX BinkHandleNoMovie: the handle's constructor (in line) reads
		// the player's movie unchecked, through null when the Bink file did
		// not open (or the player could not be made); this leaves the size
		// 0 then.
		return new (std::nothrow) BinkMovieHandle(player); // 0x14 bytes; 0x5C0510 in line
	}
	VQAPlayer * const player = VQAPlayer::Create(file, surface, RectangleStruct{0, 0, 0, 0}, area, 0xFF, 0); // 0x5BFAA0
	if (player == nullptr) {
		return nullptr;
	}
	return new (std::nothrow) VQMovieHandle(player); // 0x18 bytes; 0x5C0240 in line; the player leaks when this fails
}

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
