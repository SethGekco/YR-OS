// The online code's growable arrays (wol/lists.h), wave 20a (WOL pass).

#include "wol/lists.h"

#include "runtime/lowervectors.h"
#include "runtime/vectorclass.h"

// The start-up initializers (wave 21w): the three words zeroed and the
// destructor registered (atexit 0x7C978A).
// gamemd 0x77B9C0 WOL::Users initializer (?)
// gamemd 0x77B9E0 WOL::Users exit routine (?)
WOL::GlobalList<WOL::TUser> WOL::Users;  // 0xB77900
WOL::TUser WOL::FlaggedUser;       // 0xB777B0
// gamemd 0x77C8E0 WOL::Buddies initializer (?)
// gamemd 0x77C900 WOL::Buddies exit routine (?)
WOL::GlobalList<Wstring> WOL::Buddies;   // 0xB73AA8
// gamemd 0x77C350 WOL::TeamQueries initializer (?)
// gamemd 0x77C370 WOL::TeamQueries exit routine (?)
WOL::GlobalList<Wstring> WOL::TeamQueries;   // 0xB777A0
// gamemd 0x77C580 WOL::LocaleQueries initializer (?)
// gamemd 0x77C5A0 WOL::LocaleQueries exit routine (?)
WOL::GlobalList<Wstring> WOL::LocaleQueries; // 0xB765F8
// gamemd 0x77BA00 WOL::ChannelListRequests initializer (?)
// gamemd 0x77BA20 WOL::ChannelListRequests exit routine (?)
WOL::GlobalList<int> WOL::ChannelListRequests; // 0xB76520
// gamemd 0x77B980 WOL::Channels initializer (?)
// gamemd 0x77B9A0 WOL::Channels exit routine (?)
WOL::GlobalList<WOL::TChannel> WOL::Channels; // 0xB76AE0
// gamemd 0x77B940 WOL::LobbyChannels initializer (?)
// gamemd 0x77B960 WOL::LobbyChannels exit routine (?)
WOL::GlobalList<WOL::TChannel> WOL::LobbyChannels; // 0xB73E10
// gamemd 0x77C940 WOL::BuddyFinds initializer (?)
// gamemd 0x77C960 WOL::BuddyFinds exit routine (?)
WOL::GlobalList<Wstring> WOL::BuddyFinds; // 0xB76980
// gamemd 0x77B900 WOL::Servers initializer (?)
// gamemd 0x77B920 WOL::Servers exit routine (?)
WOL::GlobalList<WOL::TServer> WOL::Servers; // 0xB778D8
int WOL::LastTeamQueryTime = 0;        // 0xB76180
int WOL::LastLocaleQueryTime = 0;      // 0xB7617C

// The executable's out-of-line copies: of TUser (0x6C bytes), Wstring and
// a 4-byte element (an int: the caller 0x7AA870 tests it against 0).
// gamemd 0x7AD9D0 List<TUser>::Grow() (?)
template bool WOL::List<WOL::TUser>::Grow();
// gamemd 0x7ACA00 List<TUser>::Insert(TUser const &, int) (?)
// FIX WOLListInsertNegative: the executable's insert (here, 0x7AE5D0,
// 0x7ADB00, 0x7AD790 and the inline copies) takes a negative index as it
// is and moves and writes elements before the block; this takes it as 0.
template bool WOL::List<WOL::TUser>::Insert(WOL::TUser const &, int);
// gamemd 0x7ACB90 List<TUser>::Get(TUser *, int) const (?)
template bool WOL::List<WOL::TUser>::Get(WOL::TUser *, int) const;
// gamemd 0x7AE5D0 List<Wstring>::Insert(Wstring const &, int) (?)
template bool WOL::List<Wstring>::Insert(Wstring const &, int);
// gamemd 0x7ACE30 List<Wstring>::Get(Wstring *, int) const (?)
template bool WOL::List<Wstring>::Get(Wstring *, int) const;
// gamemd 0x7ACD30 List<Wstring>::Clear() (?)
template void WOL::List<Wstring>::Clear();
// gamemd 0x7ACD60 List<Wstring>::Remove(int) (?)
template bool WOL::List<Wstring>::Remove(int);
// gamemd 0x7AEE90 List<int>::Get(int *, int) const (?)
template bool WOL::List<int>::Get(int *, int) const;
// gamemd 0x7AF000 List<int>::Grow() (?)
// gamemd 0x7AEEC0 List<int>::Grow() (?) (the second copy)
// The second copy is byte for byte the first; Lobby_Proc's in-line
// insertions into ChannelListRequests call it (wave 26, w26b14).
template bool WOL::List<int>::Grow();
// gamemd 0x7ADB00 List<int>::Insert(int const &, int) (?)
template bool WOL::List<int>::Insert(int const &, int);
// gamemd 0x7AE730 List<int>::Shrink() (?)
template bool WOL::List<int>::Shrink();
// Wave 22u: ChannelListRequests' Remove and Clear (0x780110 empties it),
// the TChannel copies (Channels and LobbyChannels: the chat sink's
// OnChannelList 0x7AA870 inserts, 0x7A5890 shrinks the quick lobbies) and
// the user list's Shrink (0x7A3100).
// gamemd 0x7AEDD0 List<int>::Remove(int) (?)
template bool WOL::List<int>::Remove(int);
// gamemd 0x7ACBD0 List<int>::Clear() (?)
template void WOL::List<int>::Clear();
// gamemd 0x7AD790 List<TChannel>::Insert(TChannel const &, int) (?)
template bool WOL::List<WOL::TChannel>::Insert(WOL::TChannel const &, int);
// gamemd 0x7AD930 List<TChannel>::Shrink() (?)
template bool WOL::List<WOL::TChannel>::Shrink();
// gamemd 0x7ADA70 List<TUser>::Shrink() (?)
template bool WOL::List<WOL::TUser>::Shrink();

// gamemd 0x7931A0 WOL::First_Flagged_User() (?)
WOL::TUser * WOL::First_Flagged_User()
{
	for (int i = 0; i < Users.Count; ++i) { // 0xB77900
		Users.Get(&FlaggedUser, i); // inline: the 0x1B words copied
		if ((FlaggedUser.flags & 1) != 0) {
			return &FlaggedUser;
		}
	}
	return nullptr;
}

// gamemd 0x7AD2F0 WOL::Destroy_Name(Wstring *, unsigned) (?)
// gamemd 0x7AD310 WOL::Destroy_Name(Wstring *, unsigned) (?)
// gamemd 0x7AD330 WOL::Destroy_Name(Wstring *, unsigned) (?)
// gamemd 0x7AD350 WOL::Destroy_Name(Wstring *, unsigned) (?)
// gamemd 0x7AED20 WOL::Destroy_Name(Wstring *, unsigned) (?)
// Five byte-identical copies (different users' COMDATs, not folded; the
// fifth, wave 24w, is the one the net-util sink's OnHighscore 0x7A3B30
// destroys a replaced high-score key with).
Wstring * WOL::Destroy_Name(Wstring * name, unsigned flags)
{
	name->~Wstring(); // 0x7B46F0
	if ((flags & 1) != 0) {
		::operator delete(static_cast<void *>(name)); // 0x7C8B3D
	}
	return name;
}

// gamemd 0x7AC9D0 List<TServer>::Peek(TServer **, int) const (?)
template bool WOL::List<WOL::TServer>::Peek(WOL::TServer **, int) const;
// Wave 24w: the server list's growth (the chat sink's OnServerList
// 0x7A41C0 inserts into Servers) and the start's connection vector (the
// (int, T *) template body with VectorClass<tConnInfoStruct *>'s vtable
// 0x7F78A4; 0x795650 makes one).
// gamemd 0x7AED40 List<TServer>::Grow() (?)
template bool WOL::List<WOL::TServer>::Grow();
// gamemd 0x7AECD0 VectorClass<tConnInfoStruct *>::VectorClass(int, tConnInfoStruct * *)
template VectorClass<tConnInfoStruct *>::VectorClass(int, tConnInfoStruct * *);
