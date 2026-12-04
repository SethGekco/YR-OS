// The chat lobby's whole-list user sorts (wol/usersort.h), wave 24w
// (fork G).

#include "wol/usersort.h"

#include "runtime/dictionary.h"
#include "runtime/fixes.h"
#include "runtime/qsort.h"
#include "runtime/wstring.h"
#include "text/stricmp.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"

#include <cstring>
#include <new>

namespace {

using WOL::TUser;
using WOL::Users;

using KeyEntry = WOL::UserSortKey;
using RungEntry = WOL::UserSortRung;

// The operators first: -1 when only `left` is one, 1 when only `right` is
// (neg, sbb, and 0xFE, inc). Called only when the bits differ.
int Operator_Order(int leftOperator)
{
	return leftOperator != 0 ? -1 : 1;
}

// The names of the users at `left` and `right` in Users compared without
// case. Each is copied into a zeroed record (27 words), only while its
// place is in range, so an empty name stands in for a place out of range.
int Compare_Names(int left, int right)
{
	TUser first{};
	TUser second{};
	if (left >= 0 && left < Users.Count) { // 0xB77900
		first = Users.Items[left];          // 0xB77908
	}
	if (right >= 0 && right < Users.Count) {
		second = Users.Items[right];
	}
	return Game_stricmp(first.name, second.name); // 0x7C8D20
}

// The clan comparators' shared order (0x7835C0 and 0x7836E0 differ only
// in the order of the _stricmp of two clans): the operators first, then a
// clan before none; two clans by _stricmp (its answer when not 0); the
// names otherwise.
int Clan_Order(KeyEntry const * a, KeyEntry const * b, bool ascending)
{
	if (a->Operator != b->Operator) {
		return Operator_Order(a->Operator);
	}
	int const leftLength = static_cast<int>(std::strlen(a->Key));  // repnz scasb
	int const rightLength = static_cast<int>(std::strlen(b->Key));
	if (leftLength == 0) {
		if (rightLength > 0) {
			return 1;
		}
	} else if (rightLength == 0) {
		if (leftLength > 0) {
			return -1;
		}
	} else {
		int const order = ascending ? Game_stricmp(a->Key, b->Key) : Game_stricmp(b->Key, a->Key); // 0x7C8D20
		if (order != 0) {
			return order;
		}
	}
	return Compare_Names(a->Index, b->Index);
}

// A key's copy (operator new of 10 bytes; null when it fails): the text
// copied with strcpy.
char * Copy_Key(char const * text)
{
	auto * const key = static_cast<char *>(::operator new(10, std::nothrow)); // 0x7C8E17
	if (key == nullptr) {
		return nullptr;
	}
	if constexpr (Fixes::Enabled) {
		// FIX UserSortKeyBound: the executable strcpy's the name or clan
		// (TUser's 10-byte fields, from the server) into the 10 bytes
		// unbounded; an unterminated field runs on into the next fields
		// and past the copy. This copies at most 9 characters and ends the
		// copy.
		std::strncpy(key, text, 9);
		key[9] = '\0';
		return key;
	}
	std::strcpy(key, text);
	return key;
}

// The local list freed as the executable does on every way out: Count 0,
// the block deleted (List has no destructor).
void Free_List(WOL::List<TUser> & list)
{
	list.Count = 0;
	::operator delete(static_cast<void *>(list.Items)); // 0x7C8B3D
	list.Items = nullptr;
}

// The users put back into Users from `kept` in the table's order (the
// inline List::Insert at Users' end: Grow 0x7AD9D0 twice, 27 words). An
// entry whose place is out of `kept`'s range puts the previous user in
// again (the record is refreshed only in range).
template<class Entry>
void Put_Back(WOL::List<TUser> const & kept, Entry const * entries, int count)
{
	TUser user{};
	for (int i = 0; i < count; ++i) {
		kept.Get(&user, entries[i].Index); // in line: the 27 words while in range
		Users.Insert(user, Users.Count);
	}
}

// The name and clan sorts (0x781D20, 0x783800): `field` picks the key
// (the name or the clan abbreviation); `emptyFirst` empties Users before
// the sort (the name sort) instead of after it (the clan sort).
void Sort_By_Key(char (TUser::*field)[10], bool emptyFirst, int (*compare)(void const *, void const *))
{
	int const count = Users.Count; // 0xB77900, read once
	WOL::List<TUser> kept;
	auto * const entries = static_cast<KeyEntry *>(
		::operator new(static_cast<std::size_t>(count) * sizeof(KeyEntry), std::nothrow)); // 0x7C8E17
	if (entries == nullptr) {
		Free_List(kept);
		return;
	}
	TUser user{}; // zeroed (rep stosd, 0x1B words)
	for (int i = 0; i < count; ++i) {
		Users.Get(&user, i); // in line: the 27 words while i is in range
		entries[i].Index = i;
		entries[i].Key = Copy_Key(user.*field);
		if (entries[i].Key == nullptr) {
			Free_List(kept); // the table and the keys made so far leaked
			return;
		}
		entries[i].Operator = static_cast<int>(user.flags & 1);
		kept.Insert(user, kept.Count); // 0x7ACA00
	}
	if (emptyFirst) {
		Users.Count = 0; // the block kept
	}
	CRT_qsort(entries, static_cast<std::size_t>(count), sizeof(KeyEntry), compare); // 0x7C8B48
	if (!emptyFirst) {
		Users.Count = 0;
	}
	Put_Back(kept, entries, count);
	for (int i = 0; i < count; ++i) {
		if (entries[i].Key != nullptr) {
			::operator delete(static_cast<void *>(entries[i].Key)); // 0x7C8B3D
		}
	}
	::operator delete(static_cast<void *>(entries));
	Free_List(kept);
}

} // namespace

// The operators first, then the names ascending.
// gamemd 0x781CC0 WOL::Name_Ascending(void const *, void const *) (?)
int WOL::Name_Ascending(void const * left, void const * right)
{
	auto const * const a = static_cast<KeyEntry const *>(left);
	auto const * const b = static_cast<KeyEntry const *>(right);
	if (a->Operator != b->Operator) {
		return Operator_Order(a->Operator);
	}
	return Game_stricmp(a->Key, b->Key); // 0x7C8D20
}

// The same, the names descending.
// gamemd 0x781CF0 WOL::Name_Descending(void const *, void const *) (?)
int WOL::Name_Descending(void const * left, void const * right)
{
	auto const * const a = static_cast<KeyEntry const *>(left);
	auto const * const b = static_cast<KeyEntry const *>(right);
	if (a->Operator != b->Operator) {
		return Operator_Order(a->Operator);
	}
	return Game_stricmp(b->Key, a->Key);
}

// The operators first. By rung ascending, -1 after every other
// rung (the lower of two rungs comes first unless it is -1; the higher one
// comes second unless the lower is -1). The names break ties.
// gamemd 0x7830C0 WOL::Rung_Ascending(void const *, void const *) (?)
int WOL::Rung_Ascending(void const * left, void const * right)
{
	auto const * const a = static_cast<RungEntry const *>(left);
	auto const * const b = static_cast<RungEntry const *>(right);
	if (a->Operator != b->Operator) {
		return Operator_Order(a->Operator);
	}
	if (a->Rung < b->Rung) {
		return a->Rung != -1 ? -1 : 1; // inc, neg, sbb, and 0xFE, inc
	}
	if (a->Rung > b->Rung) {
		return b->Rung != -1 ? 1 : -1; // inc, neg, sbb, and 2, dec
	}
	return Compare_Names(a->Index, b->Index);
}

// The operators first, then by rung descending; the names break ties
// (the name compare is the body's tail, which Ghidra split off at its
// rep movsd as 0x783230).
// gamemd 0x7831A0 WOL::Rung_Descending(void const *, void const *) (?)
// gamemd 0x783230 WOL::Rung_Descending(void const *, void const *) (?) (no function starts there: part of 0x7831A0)
int WOL::Rung_Descending(void const * left, void const * right)
{
	auto const * const a = static_cast<RungEntry const *>(left);
	auto const * const b = static_cast<RungEntry const *>(right);
	if (a->Operator != b->Operator) {
		return Operator_Order(a->Operator);
	}
	if (a->Rung > b->Rung) {
		return -1;
	}
	if (a->Rung < b->Rung) {
		return 1;
	}
	return Compare_Names(a->Index, b->Index);
}

// The clans ascending.
// gamemd 0x7835C0 WOL::Clan_Ascending(void const *, void const *) (?)
int WOL::Clan_Ascending(void const * left, void const * right)
{
	return Clan_Order(static_cast<KeyEntry const *>(left), static_cast<KeyEntry const *>(right), true);
}

// The clans descending.
// gamemd 0x7836E0 WOL::Clan_Descending(void const *, void const *) (?)
int WOL::Clan_Descending(void const * left, void const * right)
{
	return Clan_Order(static_cast<KeyEntry const *>(left), static_cast<KeyEntry const *>(right), false);
}

// (?) Two clan texts compared as the clan comparators compare them,
// without the operators and the names (no caller: the executable keeps
// this copy of the comparators' middle out of line): a text before an
// empty one, two texts by _stricmp, 0 for two empty ones.
// gamemd 0x783520 WOL::Clan_Text_Ascending(char const *, char const *) (?)
int WOL::Clan_Text_Ascending(char const * left, char const * right)
{
	int const leftLength = static_cast<int>(std::strlen(left)); // repnz scasb
	int const rightLength = static_cast<int>(std::strlen(right));
	if (leftLength != 0) {
		if (rightLength != 0) {
			return Game_stricmp(left, right); // 0x7C8D20
		}
		if (leftLength > 0) {
			return -1;
		}
	}
	return rightLength > 0 ? 1 : 0;
}

// (?) The same, two clan texts in the other order (_stricmp of `right`
// and `left`; no caller).
// gamemd 0x783570 WOL::Clan_Text_Descending(char const *, char const *) (?)
int WOL::Clan_Text_Descending(char const * left, char const * right)
{
	int const leftLength = static_cast<int>(std::strlen(left)); // repnz scasb
	int const rightLength = static_cast<int>(std::strlen(right));
	if (leftLength != 0) {
		if (rightLength != 0) {
			return Game_stricmp(right, left); // 0x7C8D20
		}
		if (leftLength > 0) {
			return -1;
		}
	}
	return rightLength > 0 ? 1 : 0;
}

// gamemd 0x781D20 WOL::Sort_Users_By_Name(bool) (?)
void WOL::Sort_Users_By_Name(bool ascending)
{
	Sort_By_Key(&TUser::name, true, ascending ? &Name_Ascending : &Name_Descending); // 0x781CC0 / 0x781CF0; +0x24
}

// gamemd 0x783270 WOL::Sort_Users_By_Rung(bool) (?)
void WOL::Sort_Users_By_Rung(bool ascending)
{
	int const count = Users.Count; // 0xB77900, read once
	List<TUser> kept;
	auto * const entries = static_cast<RungEntry *>(
		::operator new(static_cast<std::size_t>(count) * sizeof(RungEntry), std::nothrow)); // 0x7C8E17
	if (entries == nullptr) {
		Free_List(kept);
		return;
	}
	TUser user{}; // zeroed (rep stosd, 0x1B words)
	for (int i = 0; i < count; ++i) {
		Users.Get(&user, i); // in line: the 27 words while i is in range
		entries[i].Index = i;
		entries[i].Rung = -1;
		Wstring key;      // 0x7B4620
		TLadder ladder{}; // zeroed (0x1B words)
		key.Set(user.name); // 0x7B5A40
		key.ToLower();      // 0x7B5B30
		Dictionary<Wstring, TLadder> * const table = ActiveLadders; // 0xB77E0C
		if (table != nullptr) {
			TLadder * found = nullptr;
			if (table->FindValue(key, &found)) { // 0x7ADC60
				if (found != nullptr) {
					ladder = *found; // rep movsd
				}
				entries[i].Rung = static_cast<int>(ladder.rung); // +0x1C
			}
		}
		entries[i].Operator = static_cast<int>(user.flags & 1);
		kept.Insert(user, kept.Count); // 0x7ACA00
	} // ~Wstring 0x7B46F0
	CRT_qsort(entries, static_cast<std::size_t>(count), sizeof(RungEntry),
		ascending ? &Rung_Ascending : &Rung_Descending); // 0x7C8B48; 0x7830C0 / 0x7831A0
	Users.Count = 0; // the block kept
	Put_Back(kept, entries, count);
	kept.Count = 0;
	::operator delete(static_cast<void *>(entries)); // 0x7C8B3D
	Free_List(kept);
}

// gamemd 0x783800 WOL::Sort_Users_By_Clan(bool) (?)
void WOL::Sort_Users_By_Clan(bool ascending)
{
	Sort_By_Key(&TUser::squadabbrev, false, ascending ? &Clan_Ascending : &Clan_Descending); // 0x7835C0 / 0x7836E0; +0x57
}
