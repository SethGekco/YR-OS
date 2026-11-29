#pragma once

// The chat lobby's whole-list user sorts (wave 24w, fork G): what the
// lobby's procedure (0x78AC10, wol/lobbyproc.cpp) does when a column header of
// the user list is clicked. Each one toggles UserSortMode (0xB77E48)
// first: the name header 0 -> 1 (descending) or anything else -> 0
// (ascending), the rung header 2 -> 3 (descending) or else -> 2, the
// clan header 4 -> 5 (descending) or else -> 4. The single-user inserts
// that keep the order afterwards are WOL::Add_User_Sorted,
// Add_User_By_Rung and Add_User_By_Clan (wol/channelusers.h).
//
// The three share one shape, a __fastcall with `ascending` in CL:
//  - A table of Users.Count entries of 12 bytes (operator new 0x7C8E17):
//    the user's place, its sort key, its flags' bit 0 (an operator).
//  - Each user copied in turn (27 words, refreshed while the index is in
//    range) into a local List<TUser> (List::Insert 0x7ACA00 at its end).
//  - The table sorted with the CRT qsort (0x7C8B48) and one of two
//    comparators (not ledger functions), then Users emptied (only its
//    Count; the block is kept) and each user put back from the local list
//    in the table's order (List::Insert in line).
//  - The keys, the table and the local list's block freed (0x7C8B3D).
// When an allocation fails the function returns at once: Users is as it
// was and the table and the keys made so far are leaked (the executable's
// fault, kept).
//
// Each comparator puts the operators first. Inside the groups, ties are
// broken by the users' names (_stricmp 0x7C8D20), always ascending, read
// from the users' entries in Users through the table's places, or from a
// zeroed record for a place out of range.
namespace WOL {

// (?) Users sorted by name (0x781D20): the operators first, each group
// by name without case, ascending or descending.
//  - The key is a copy of the name (10 bytes, strcpy).
//  - Users is emptied before the sort here; the comparators (0x781CC0
//    ascending, 0x781CF0 descending) read only the table.
// Named by behavior.
void Sort_Users_By_Name(bool ascending);

// (?) Users sorted by ladder rung (0x783270): the operators first.
//  - Each user's rung is the one in ActiveLadders' record (0xB77E0C;
//    FindValue 0x7ADC60, the record's rung at +0x1C) of the name
//    lowered (a Wstring: Set 0x7B5A40, ToLower 0x7B5B30). It is -1
//    without a table or a record, and 0 for a record found with no value.
//  - Ascending (0x7830C0): by rung, the users with -1 last.
//  - Descending (0x7831A0): by rung from the highest; -1 is the lowest,
//    so last again.
//  - Each rung's users are in name order.
//  - Users is emptied after the sort; the comparators read the names in
//    it.
// Named by behavior.
void Sort_Users_By_Rung(bool ascending);

// (?) Users sorted by clan (0x783800): the operators first.
//  - The key is a copy of the clan abbreviation (+0x57; 10 bytes,
//    strcpy).
//  - The users with one come first, in that order without case,
//    ascending (0x7835C0) or descending (0x7836E0). Those without one
//    follow.
//  - Each clan's users, and those without one, are in name order.
//  - Users is emptied after the sort; the comparators read the names in
//    it.
// Named by behavior.
void Sort_Users_By_Clan(bool ascending);

} // namespace WOL
