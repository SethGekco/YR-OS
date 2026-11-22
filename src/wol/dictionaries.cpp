// The online code's dictionaries (wol/dictionaries.h), wave 20a (WOL pass).

#include "wol/dictionaries.h"

#include "ui/netshare.h"

// The start-up constructors: 128 buckets and NetShare::HashName (0x5E2620)
// each, as the template's constructor builds them (their atexit
// destructors 0x77C450, 0x77C220 and 0x77C050 are not converted).
// gamemd 0x77C3B0 WOL::Locales initializer (?)
Dictionary<Wstring, int> WOL::Locales(0x80, &NetShare::HashName); // 0xB76530
// gamemd 0x77C180 WOL::Teams initializer (?)
Dictionary<Wstring, int> WOL::Teams(0x80, &NetShare::HashName); // 0xB76680
// gamemd 0x77BFB0 WOL::Highscores initializer (?)
Dictionary<Wstring, WOL::THighscore> WOL::Highscores(0x80, &NetShare::HashName); // 0xB76640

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
void WOL::Shrink_Table(Dictionary<Wstring, int> & table)
{
	GuardedShrink(table);
}

// gamemd 0x7AEF50 WOL::Shrink_Table(Dictionary<Wstring, THighscore> &) (?)
void WOL::Shrink_Table(Dictionary<Wstring, THighscore> & table)
{
	GuardedShrink(table);
}
