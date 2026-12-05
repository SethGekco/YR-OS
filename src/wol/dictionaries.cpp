// The online code's dictionaries (wol/dictionaries.h), wave 20a (WOL pass).

#include "wol/dictionaries.h"

#include "ui/netshare.h"

// The start-up constructors: 128 buckets and NetShare::HashName (0x5E2620)
// each, as the template's constructor builds them (their atexit
// destructors 0x77C450, 0x77C220 and 0x77C050 are ~Dictionary, marked on
// the definitions in wave 26, as are 0x77CB00 and 0x77CCD0).
// gamemd 0x77C3B0 WOL::Locales initializer (?)
// gamemd 0x77C450 WOL::Locales exit routine (?)
Dictionary<Wstring, int> WOL::Locales(0x80, &NetShare::HashName); // 0xB76530
// gamemd 0x77C180 WOL::Teams initializer (?)
// gamemd 0x77C220 WOL::Teams exit routine (?)
Dictionary<Wstring, int> WOL::Teams(0x80, &NetShare::HashName); // 0xB76680
// gamemd 0x77BFB0 WOL::Highscores initializer (?)
// gamemd 0x77C050 WOL::Highscores exit routine (?)
Dictionary<Wstring, WOL::THighscore> WOL::Highscores(0x80, &NetShare::HashName); // 0xB76640
// gamemd 0x77CA60 WOL::BuddyStates initializer (?)
// gamemd 0x77CB00 WOL::BuddyStates exit routine (?)
Dictionary<Wstring, int> WOL::BuddyStates(0x80, &NetShare::HashName); // 0xB76990
// gamemd 0x77CC30 WOL::BuddyChannels initializer (?)
// gamemd 0x77CCD0 WOL::BuddyChannels exit routine (?)
Dictionary<Wstring, WOL::TChannel> WOL::BuddyChannels(0x80, &NetShare::HashName); // 0xB76608

// The tables' out-of-line Expand copies (the KeepSize test first; the
// node's next field at +0x70, +0x08 and +0x48).
// gamemd 0x7AE020 Dictionary<Wstring, TLadder>::Expand() (?)
template void Dictionary<Wstring, WOL::TLadder>::Expand();
// gamemd 0x7AE510 Dictionary<Wstring, int>::Expand() (?)
template void Dictionary<Wstring, int>::Expand();
// gamemd 0x7AE0E0 Dictionary<Wstring, THighscore>::Expand() (?)
template void Dictionary<Wstring, WOL::THighscore>::Expand();

// The ladder table's out-of-line lookups (Ladders, TournamentLadders and
// the table the pointer at 0xB77E0C chooses): the bucket (KeyHash) and the
// split find (the node's next field at +0x70, the value at +0x04).
// gamemd 0x7AE0C0 Dictionary<Wstring, TLadder>::KeyHash(Wstring const &) const (?)
template unsigned Dictionary<Wstring, WOL::TLadder>::KeyHash(Wstring const &) const;
// gamemd 0x7ADC60 Dictionary<Wstring, TLadder>::FindValue(Wstring const &, TLadder * *) (?)
template bool Dictionary<Wstring, WOL::TLadder>::FindValue(Wstring const &, WOL::TLadder **);
// gamemd 0x7ADCD0 Dictionary<Wstring, TLadder>::Remove(Wstring const &, TLadder *) (?)
template bool Dictionary<Wstring, WOL::TLadder>::Remove(Wstring const &, WOL::TLadder *);

// Wave 22u: the other out-of-line members. The int tables have two copies
// of some members, byte for byte the same but for their jumps (the
// original's value types differed: Locales 0xB76530 holds locales,
// BuddyStates 0xB76990 buddy states); the second copy is a second marker
// above the same instantiation. The channel table is BuddyChannels
// 0xB76608 (the node's next field at +0x110), the ladder Remove's callers
// TournamentLadders 0xB768C0 and the quick-match table 0xB73AF8.
// gamemd 0x7AE5B0 Dictionary<Wstring, int>::KeyHash(Wstring const &) const (?)
template unsigned Dictionary<Wstring, int>::KeyHash(Wstring const &) const;
// gamemd 0x7AE180 Dictionary<Wstring, int>::FindValue(Wstring const &, int * *) (?)
// gamemd 0x7AE7C0 Dictionary<Wstring, int>::FindValue(Wstring const &, int * *) (?) (the BuddyStates copy)
template bool Dictionary<Wstring, int>::FindValue(Wstring const &, int **);
// gamemd 0x7ACBE0 Dictionary<Wstring, int>::Insert(Wstring const &, int const &) (?)
template bool Dictionary<Wstring, int>::Insert(Wstring const &, int const &);
// gamemd 0x7AE1F0 Dictionary<Wstring, int>::Remove(Wstring const &, int *) (?)
template bool Dictionary<Wstring, int>::Remove(Wstring const &, int *);
// gamemd 0x7AECB0 Dictionary<Wstring, TChannel>::KeyHash(Wstring const &) const (?)
template unsigned Dictionary<Wstring, WOL::TChannel>::KeyHash(Wstring const &) const;
// gamemd 0x7AE8E0 Dictionary<Wstring, TChannel>::FindValue(Wstring const &, TChannel * *) (?)
template bool Dictionary<Wstring, WOL::TChannel>::FindValue(Wstring const &, WOL::TChannel **);
// gamemd 0x7AE950 Dictionary<Wstring, TChannel>::Remove(Wstring const &, TChannel *) (?)
template bool Dictionary<Wstring, WOL::TChannel>::Remove(Wstring const &, WOL::TChannel *);

namespace {

template<class V>
void GuardedShrink(Dictionary<Wstring, V> & table)
{
	// cmp TableSize, MinTableSize (unsigned, jbe); cmp byte KeepSize, 1.
	if (table.TableSize <= static_cast<unsigned>(table.MinTableSize) || table.KeepSize) {
		return;
	}
	table.Shrink();
}

template<class V>
void ClearTable(Dictionary<Wstring, V> & table)
{
	for (unsigned i = 0; i < table.TableSize; ++i) { // read each round
		typename Dictionary<Wstring, V>::Node * node = table.Table[i];
		while (node != nullptr) {
			typename Dictionary<Wstring, V>::Node * const next = node->Next;
			delete node; // ~Wstring 0x7B46F0, then 0x7C8B3D
			node = next;
		}
		table.Table[i] = nullptr;
	}
	table.Count = 0;
	// cmp MinTableSize, TableSize (unsigned); the KeepSize byte tested for
	// nonzero before each halving.
	while (static_cast<unsigned>(table.MinTableSize) < table.TableSize) {
		if (table.KeepSize) {
			return;
		}
		table.Shrink();
	}
}

} // namespace

// gamemd 0x7AEC00 WOL::Shrink_Table(Dictionary<Wstring, TChannel> &) (?)
void WOL::Shrink_Table(Dictionary<Wstring, TChannel> & table)
{
	GuardedShrink(table);
}

// gamemd 0x7ACE60 WOL::Clear_Table(Dictionary<Wstring, int> &) (?)
void WOL::Clear_Table(Dictionary<Wstring, int> & table)
{
	ClearTable(table);
}

// gamemd 0x7ACF70 WOL::Clear_Table(Dictionary<Wstring, TChannel> &) (?)
void WOL::Clear_Table(Dictionary<Wstring, TChannel> & table)
{
	ClearTable(table);
}

// gamemd 0x7ADF70 WOL::Shrink_Table(Dictionary<Wstring, TLadder> &) (?)
void WOL::Shrink_Table(Dictionary<Wstring, TLadder> & table)
{
	GuardedShrink(table);
}

// gamemd 0x7AE460 WOL::Shrink_Table(Dictionary<Wstring, int> &) (?)
// gamemd 0x7AE830 WOL::Shrink_Table(Dictionary<Wstring, int> &) (?) (the BuddyStates copy)
void WOL::Shrink_Table(Dictionary<Wstring, int> & table)
{
	GuardedShrink(table);
}

// gamemd 0x7AEF50 WOL::Shrink_Table(Dictionary<Wstring, THighscore> &) (?)
void WOL::Shrink_Table(Dictionary<Wstring, THighscore> & table)
{
	GuardedShrink(table);
}
