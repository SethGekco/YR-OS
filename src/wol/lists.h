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
#include "runtime/fixes.h"
#include "session/wol.h"

#include <cstring>
#include <new>

namespace WOL {

// (?) A name's scalar deleting destructor (0x7AD2F0, 0x7AD310, 0x7AD330,
// 0x7AD350 and 0x7AED20, five identical 30-byte copies, a __thiscall with
// the flag on the stack): ~Wstring (0x7B46F0), then operator delete
// (0x7C8B3D) when bit 0 of `flags` is set. The executable's inlined
// List<Wstring> code calls a copy with 0 to destroy an element;
// Destroy_Element below does so for every List<Wstring>. The answer is
// `name`. Wave 23w. Named by behavior.
Wstring * Destroy_Name(Wstring * name, unsigned flags);

// Not a game function: how a List destroys an element (its destructor;
// for a Wstring the executable's out-of-line Destroy_Name with 0).
template<class T>
inline void Destroy_Element(T & item)
{
	item.~T();
}
inline void Destroy_Element(Wstring & item)
{
	Destroy_Name(&item, 0);
}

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
		// The executable takes a negative index as it is and moves and
		// writes the elements from before the block (see FIX
		// WOLListInsertNegative in lists.cpp, 0x7ACA00).
		if constexpr (Fixes::Enabled) {
			if (index < 0) {
				index = 0;
			}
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

	// (?) The address of element `index` into `*out`: true; false (`*out`
	// left as it was) for an index outside 0 to Count - 1. Named by
	// behavior. (Wave 23w.)
	bool Peek(T ** out, int index) const
	{
		if (index < 0 || index >= Count) {
			return false;
		}
		*out = Items + index;
		return true;
	}

	// (?) Each element destroyed in turn and Count 0; the block and
	// Capacity stay. Named by behavior.
	void Clear()
	{
		for (int i = 0; i < Count; ++i) {
			Destroy_Element(Items[i]);
		}
		Count = 0;
	}

	// (?) Element `index` (clamped to 0 to Count - 1) destroyed and the ones
	// behind it moved down (memmove), Count one less: true; false for an
	// empty list. When three times the new Count is at most Capacity, the
	// block shrinks (Shrink). Named by behavior.
	bool Remove(int index)
	{
		if (Count == 0) {
			return false;
		}
		if (index < 0) {
			index = 0;
		}
		if (index >= Count) {
			index = Count - 1;
		}
		Destroy_Element(Items[index]);
		std::memmove(static_cast<void *>(Items + index), static_cast<void const *>(Items + index + 1),
			static_cast<std::size_t>(Count - (index + 1)) * sizeof(T)); // 0x7CA090
		--Count;
		Shrink(); // inline in the executable's Remove
		return true;
	}

	// (?) Nothing (false) while three times Count is above Capacity;
	// otherwise the block shrinks to half of Capacity (rounded toward zero,
	// at least 10; false when that is not smaller): a new block (not
	// zeroed), the Count elements copied into it as bytes and the old one
	// freed: true. Named by behavior.
	bool Shrink()
	{
		if (Count * 3 > Capacity) {
			return false;
		}
		int size = Capacity / 2;
		if (size < 10) {
			size = 10;
		}
		if (size >= Capacity) {
			return false;
		}
		T * const block = static_cast<T *>(::operator new(static_cast<std::size_t>(size) * sizeof(T))); // 0x7C8E17
		if (Items != nullptr) {
			std::memcpy(static_cast<void *>(block), static_cast<void const *>(Items),
				static_cast<std::size_t>(Count) * sizeof(T)); // rep movsd
		}
		::operator delete(static_cast<void *>(Items)); // 0x7C8B3D
		Items = block;
		Capacity = size;
		return true;
	}

	// The globals' atexit destructors (each element destroyed, Count 0,
	// the block freed) are GlobalList's (below, wave 26); a List itself
	// stays trivially destructible, its block freed by whoever owns it.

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

// (?) A List the executable keeps as a global (wave 26, w26b12): its
// atexit destructor destroys each element (~Wstring 0x7B46F0 for a
// Wstring, nothing for the others: no loop is emitted), sets Count to 0
// and frees the block (operator delete 0x7C8B3D, also of null); Items and
// Capacity keep their values. A test that stages a global with a block of
// its own leaves Items null and Count 0. Not copied; a List can be
// assigned to it (the base's assignment, the block not freed). Named by
// behavior.
template<class T>
struct GlobalList : List<T>
{
	GlobalList() = default;
	GlobalList(GlobalList const &) = delete;
	GlobalList & operator=(GlobalList const &) = delete;
	using List<T>::operator=;

	~GlobalList()
	{
		for (int index = 0; index < this->Count; ++index) {
			this->Items[index].~T(); // ~Wstring (0x7B46F0) called directly
		}
		this->Count = 0;
		::operator delete(static_cast<void *>(this->Items)); // 0x7C8B3D
	}
};

// (?) The users the chat object last listed (0xB77900; zeroed by the
// start-up initializer 0x77B9C0). Named by behavior.
extern GlobalList<TUser> Users; // 0xB77900

// (?) The player's buddies' names (0xB73AA8; zeroed by the start-up
// initializer 0x77C8E0). Shows_Talk_From reads it. Named by behavior.
extern GlobalList<Wstring> Buddies; // 0xB73AA8

// (?) The names whose teams (0xB777A0) and locales (0xB765F8) the pump
// asks the chat object for, at most ten at a time from the back (zeroed
// by the start-up initializers 0x77C350 and 0x77C580), and the times it
// last asked (0xB76180, 0xB7617C). Named by behavior.
extern GlobalList<Wstring> TeamQueries;   // 0xB777A0
extern GlobalList<Wstring> LocaleQueries; // 0xB765F8
extern int LastTeamQueryTime;       // 0xB76180
extern int LastLocaleQueryTime;     // 0xB7617C

// (?) The buddies still to be looked for (0xB76980; zeroed by the
// start-up initializer 0x77C940): Find_Next_Buddy fills it from Buddies
// and asks for them one at a time from the front. Wave 23w. Named by
// behavior.
extern GlobalList<Wstring> BuddyFinds; // 0xB76980

// (?) The servers the chat object last listed (0xB778D8, TServer
// records; zeroed by the start-up initializer 0x77B900, its atexit
// destructor 0x77B920 not converted): the server list's sink fills it,
// the login picks ServerIndex from it. Named by behavior. (Wave 23w.)
extern GlobalList<TServer> Servers; // 0xB778D8

// (?) The channel list types asked of the chat object, oldest first
// (0xB76520; zeroed by the start-up initializer 0x77BA00):
// Request_Channel_List appends; the chat sink's OnChannelList (0x7AA870,
// not converted) reads them. Named by behavior.
extern GlobalList<int> ChannelListRequests; // 0xB76520

// (?) The channels the chat object last listed (0xB76AE0, TChannel
// elements of 0x10C bytes; zeroed by the start-up initializer 0x77B980).
// Refresh_Channel_List shows them. Named by behavior.
extern GlobalList<TChannel> Channels; // 0xB76AE0

// (?) The quick lobbies the chat object listed (0xB73E10; zeroed by the
// start-up initializer 0x77B940); WOL::LobbyNames follows it in the
// executable. Choose_Best_Lobby picks from them. Named by behavior.
extern GlobalList<TChannel> LobbyChannels; // 0xB73E10

// (?) The copy First_Flagged_User leaves (0xB777B0, 0x6C bytes). Named by
// behavior.
extern TUser FlaggedUser; // 0xB777B0

// (?) The first of Users with bit 0 of its flags set: each user in turn is
// copied into FlaggedUser and tested there, so FlaggedUser is the one
// found (answered) or, with none, the last user (null answered; FlaggedUser
// untouched for an empty list). Named by behavior.
TUser * First_Flagged_User();

} // namespace WOL
