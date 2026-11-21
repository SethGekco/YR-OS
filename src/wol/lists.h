#pragma once

// The online code's growable arrays (wave 20a, WOL pass): a count, a
// capacity and one block of operator new holding the elements (0xC bytes,
// no vtable; the same shape as KeptResultsList). The executable has one
// out-of-line copy of each member per element type; the template's
// explicit instantiations in wol/lists.cpp carry their markers. Elements
// are moved as raw bytes (the block copied, then freed without
// destructors), as the executable does; a slot is constructed in place by
// Insert and destroyed by Clear.
#include "runtime/wstring.h"
#include "session/wol.h"

#include <cstring>
#include <new>

namespace WOL {

template<class T>
struct List
{
	int Count = 0;       // +0x00
	int Capacity = 0;    // +0x04
	T * Items = nullptr; // +0x08

	// (?) Nothing (false) while Count is below Capacity; otherwise a new
	// zeroed block of twice Count elements (at least 10), the Count
	// elements copied into it as bytes, the old block freed (operator
	// delete, also of null) and Capacity the new size: true. Named by
	// behavior.
	bool Grow()
	{
		if (Count < Capacity) {
			return false;
		}
		Regrow();
		return true;
	}

	// (?) `item` copied in at `index` (at most Count): the block grown as
	// Grow does when it is full (the executable tests twice: when Capacity
	// is at most both the index and Count, then when it is at most Count),
	// the elements from `index` moved up one (memmove) and the slot
	// copy-constructed; Count one more. True. Named by behavior.
	bool Insert(T const & item, int index)
	{
		if (index > Count) {
			index = Count;
		}
		// Deliberate change: a negative index is taken as 0 (the executable
		// moves and writes the elements from one before the block).
		if (index < 0) {
			index = 0;
		}
		if (Capacity <= index && Capacity <= Count) {
			Regrow();
		}
		if (Capacity <= Count) {
			Regrow();
		}
		if (index < Count) {
			std::memmove(static_cast<void *>(Items + index + 1), static_cast<void const *>(Items + index),
				static_cast<std::size_t>(Count - index) * sizeof(T)); // 0x7CA090
		}
		new (static_cast<void *>(Items + index)) T(item);
		++Count;
		return true;
	}

	// (?) Element `index` assigned to `*out` (T's operator=): true; false
	// for an index outside 0 to Count - 1. Named by behavior.
	bool Get(T * out, int index) const
	{
		if (index < 0 || index >= Count) {
			return false;
		}
		*out = Items[index];
		return true;
	}

	// (?) Each element destroyed in turn and Count 0; the block and
	// Capacity stay. Named by behavior.
	void Clear()
	{
		for (int i = 0; i < Count; ++i) {
			Items[i].~T();
		}
		Count = 0;
	}

private:
	void Regrow()
	{
		int size = Count * 2;
		if (size < 10) {
			size = 10;
		}
		std::size_t const bytes = static_cast<std::size_t>(size) * sizeof(T);
		T * const block = static_cast<T *>(::operator new(bytes)); // 0x7C8E17
		std::memset(static_cast<void *>(block), 0, bytes); // rep stosd
		if (Items != nullptr) {
			std::memcpy(static_cast<void *>(block), static_cast<void const *>(Items),
				static_cast<std::size_t>(Count) * sizeof(T)); // rep movsd
		}
		::operator delete(static_cast<void *>(Items)); // 0x7C8B3D
		Items = block;
		Capacity = size;
	}
};

// (?) The users the chat object last listed (0xB77900; zeroed by the
// start-up initializer 0x77B9C0, not converted: InitialValues lists it as
// an unnamed class). Named by behavior.
extern List<TUser> Users; // 0xB77900

// (?) The player's buddies' names (0xB73AA8; zeroed by the start-up
// initializer 0x77C8E0, not converted). Shows_Talk_From reads it. Named by
// behavior.
extern List<Wstring> Buddies; // 0xB73AA8

// (?) The copy First_Flagged_User leaves (0xB777B0, 0x6C bytes). Named by
// behavior.
extern TUser FlaggedUser; // 0xB777B0

// (?) The first of Users with bit 0 of its flags set: each user in turn is
// copied into FlaggedUser and tested there, so FlaggedUser is the one
// found (answered) or, with none, the last user (null answered; FlaggedUser
// untouched for an empty list). Named by behavior.
TUser * First_Flagged_User();

} // namespace WOL
