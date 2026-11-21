#pragma once

// The online event sinks with their slots that are not converted yet
// filled (wave 20a, WOL pass; the slot rule's fakes, kept here and not in
// tests/fakes.h: MERGE into fakes.h at the reconciliation). Each filled
// slot answers 0x7FFFFFFF and counts the call, so a test sees that none
// of them was reached. The objects are made with new (Release frees them
// with operator delete) and have no members of their own to destroy.
#include "wol/eventsinks.h"

namespace W20wSinks {

inline int & Unconverted()
{
	static int calls = 0;
	return calls;
}

inline long Stub()
{
	++Unconverted();
	return 0x7FFFFFFF;
}

class ChatSink final : public WOL::ChatEventSinkObject
{
public:
	long OnServerList(int, WOL::TServer *) override { return Stub(); }
	long OnUpdateList(int, WOL::TUpdate *) override { return Stub(); }
	long OnConnection(int, char *) override { return Stub(); }
	long OnChannelList(int, WOL::TChannel *) override { return Stub(); }
	long OnChannelCreate(int, WOL::TChannel *) override { return Stub(); }
	long OnChannelJoin(int, WOL::TChannel *, WOL::TUser *) override { return Stub(); }
	long OnChannelLeave(int, WOL::TChannel *, WOL::TUser *) override { return Stub(); }
	long OnPrivateAction(int, WOL::TUser *, char *) override { return Stub(); }
	long OnPublicAction(int, WOL::TChannel *, WOL::TUser *, char *) override { return Stub(); }
	long OnUserList(int, WOL::TChannel *, WOL::TUser *) override { return Stub(); }
	long OnPublicMessage(int, WOL::TChannel *, WOL::TUser *, char *) override { return Stub(); }
	long OnPrivateMessage(int, WOL::TUser *, char *) override { return Stub(); }
	long OnNetStatus(int) override { return Stub(); }
	long OnLogout(int, WOL::TUser *) override { return Stub(); }
	long OnPrivateGameOptions(int, WOL::TUser *, char *) override { return Stub(); }
	long OnPublicGameOptions(int, WOL::TChannel *, WOL::TUser *, char *) override { return Stub(); }
	long OnGameStart(int, WOL::TChannel *, WOL::TUser *, int) override { return Stub(); }
	long OnUserKick(int, WOL::TChannel *, WOL::TUser *, WOL::TUser *) override { return Stub(); }
	long OnFind(int, WOL::TChannel *) override { return Stub(); }
	long OnPaged(int, WOL::TUser *, char *) override { return Stub(); }
	long OnServerBannedYou(int, int) override { return Stub(); }
	long OnUserFlags(int, char *, unsigned, unsigned) override { return Stub(); }
	long OnSquadInfo(int, unsigned, WOL::TSquad *) override { return Stub(); }
	long OnUserLocale(int, WOL::TUser *) override { return Stub(); }
	long OnUserTeam(int, WOL::TUser *) override { return Stub(); }
	long OnBuddyList(int, WOL::TUser *) override { return Stub(); }
	long OnPublicUnicodeMessage(int, WOL::TChannel *, WOL::TUser *, WideChar *) override { return Stub(); }
	long OnPrivateUnicodeMessage(int, WOL::TUser *, WideChar *) override { return Stub(); }
	long OnPrivateUnicodeAction(int, WOL::TUser *, WideChar *) override { return Stub(); }
	long OnPublicUnicodeAction(int, WOL::TChannel *, WOL::TUser *, WideChar *) override { return Stub(); }
	long OnPagedUnicode(int, WOL::TUser *, WideChar *) override { return Stub(); }
};

class NetUtilSink final : public WOL::NetUtilEventSinkObject
{
public:
	long OnPing(int, int, unsigned, int) override { return Stub(); }
	long OnLadderList(int, WOL::TLadder *, int, int, int) override { return Stub(); }
	long OnNewNick(int, char *, char *, char *) override { return Stub(); }
	long OnWDTState(int, unsigned char *, int) override { return Stub(); }
};

} // namespace W20wSinks
