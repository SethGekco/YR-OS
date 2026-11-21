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

} // namespace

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
