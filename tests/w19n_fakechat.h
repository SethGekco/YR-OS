#pragma once

// A stand-in for WOLAPI's chat object (WOL::IChat, session/wol.h) for the
// tests: every slot answers E_NOTIMPL (0x80004001) but the ones the
// converted code calls, which record what they were asked: PumpMessages
// counts, RequestFind keeps the name, RequestUnicodePage the name and the
// message.
#include "session/wol.h"

#include <string>
#include <utility>
#include <vector>

struct W19nFakeChat : WOL::IChat
{
	static constexpr long NotImplemented = static_cast<long>(0x80004001u);

	int Pumps = 0;
	std::vector<std::string> Finds;
	std::vector<std::pair<std::string, std::u16string>> Pages;

	long QueryInterface(void const *, void **) override { return NotImplemented; }
	unsigned long AddRef() override { return 1; }
	unsigned long Release() override { return 1; }
	long PumpMessages() override
	{
		++Pumps;
		return 0;
	}
	long RequestServerList(unsigned long, unsigned long, char *, char *, int) override { return NotImplemented; }
	long RequestConnection(WOL::TServer *, int, int) override { return NotImplemented; }
	long RequestChannelList(int, int) override { return NotImplemented; }
	long RequestChannelCreate(WOL::TChannel *) override { return NotImplemented; }
	long RequestChannelJoin(WOL::TChannel *) override { return NotImplemented; }
	long RequestChannelLeave() override { return NotImplemented; }
	long RequestUserList() override { return NotImplemented; }
	long RequestPublicMessage(char *) override { return NotImplemented; }
	long RequestPrivateMessage(WOL::TUser *, char *) override { return NotImplemented; }
	long RequestLogout() override { return NotImplemented; }
	long RequestPrivateGameOptions(WOL::TUser *, char *) override { return NotImplemented; }
	long RequestPublicGameOptions(char *) override { return NotImplemented; }
	long RequestPublicAction(char *) override { return NotImplemented; }
	long RequestPrivateAction(WOL::TUser *, char *) override { return NotImplemented; }
	long RequestGameStart(WOL::TUser *) override { return NotImplemented; }
	long RequestChannelTopic(char *) override { return NotImplemented; }
	long GetVersion(unsigned long *) override { return NotImplemented; }
	long RequestUserKick(WOL::TUser *) override { return NotImplemented; }
	long RequestUserIP(WOL::TUser *) override { return NotImplemented; }
	long GetGametypeInfo(unsigned, int, unsigned char **, int *, char **, char **) override { return NotImplemented; }
	long RequestFind(WOL::TUser * user) override
	{
		Finds.emplace_back(user->name);
		return 0;
	}
	long RequestPage(WOL::TUser *, char *) override { return NotImplemented; }
	long SetFindPage(int, int) override { return NotImplemented; }
	long SetSquelch(WOL::TUser *, int) override { return NotImplemented; }
	long GetSquelch(WOL::TUser *) override { return NotImplemented; }
	long SetChannelFilter(int) override { return NotImplemented; }
	long RequestGameEnd() override { return NotImplemented; }
	long SetLangFilter(int) override { return NotImplemented; }
	long RequestChannelBan(char *, int) override { return NotImplemented; }
	long GetGametypeList(char **) override { return NotImplemented; }
	long GetHelpURL(char **) override { return NotImplemented; }
	long SetProductSKU(unsigned long) override { return NotImplemented; }
	long GetNick(int, char **, char **) override { return NotImplemented; }
	long SetNick(int, char *, char *, int) override { return NotImplemented; }
	long GetLobbyCount(int *) override { return NotImplemented; }
	long RequestRawMessage(char *) override { return NotImplemented; }
	long GetAttributeValue(char *, char **) override { return NotImplemented; }
	long SetAttributeValue(char *, char *) override { return NotImplemented; }
	long SetChannelExInfo(char *) override { return NotImplemented; }
	long StopAutoping() override { return NotImplemented; }
	long RequestSquadInfo(unsigned long) override { return NotImplemented; }
	long RequestSetTeam(int) override { return NotImplemented; }
	long RequestSetLocale(int) override { return NotImplemented; }
	long RequestUserLocale(WOL::TUser *) override { return NotImplemented; }
	long RequestUserTeam(WOL::TUser *) override { return NotImplemented; }
	long GetNickLocale(int, int *) override { return NotImplemented; }
	long SetNickLocale(int, int) override { return NotImplemented; }
	long GetLocaleString(char **, int) override { return NotImplemented; }
	long GetLocaleCount(int *) override { return NotImplemented; }
	long SetClientVersion(unsigned long) override { return NotImplemented; }
	long SetCodepageFilter(int) override { return NotImplemented; }
	long RequestBuddyList() override { return NotImplemented; }
	long RequestBuddyAdd(WOL::TUser *) override { return NotImplemented; }
	long RequestBuddyDelete(WOL::TUser *) override { return NotImplemented; }
	long RequestPublicUnicodeMessage(WideChar *) override { return NotImplemented; }
	long RequestPrivateUnicodeMessage(WOL::TUser *, WideChar *) override { return NotImplemented; }
	long RequestPublicUnicodeAction(WideChar *) override { return NotImplemented; }
	long RequestPrivateUnicodeAction(WOL::TUser *, WideChar *) override { return NotImplemented; }
	long RequestUnicodePage(WOL::TUser * user, WideChar * message) override
	{
		Pages.emplace_back(user->name, std::u16string(reinterpret_cast<char16_t const *>(message)));
		return 0;
	}
};
