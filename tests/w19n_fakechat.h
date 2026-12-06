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

	long OPENYR_SYSTEM_CALL QueryInterface(void const *, void **) override { return NotImplemented; }
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return 1; }
	unsigned long OPENYR_SYSTEM_CALL Release() override { return 1; }
	long OPENYR_SYSTEM_CALL PumpMessages() override
	{
		++Pumps;
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestServerList(unsigned long, unsigned long, char *, char *, int) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestConnection(WOL::TServer *, int, int) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestChannelList(int, int) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestChannelCreate(WOL::TChannel *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestChannelJoin(WOL::TChannel *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestChannelLeave() override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestUserList() override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestPublicMessage(char *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestPrivateMessage(WOL::TUser *, char *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestLogout() override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestPrivateGameOptions(WOL::TUser *, char *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestPublicGameOptions(char *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestPublicAction(char *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestPrivateAction(WOL::TUser *, char *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestGameStart(WOL::TUser *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestChannelTopic(char *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL GetVersion(unsigned long *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestUserKick(WOL::TUser *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestUserIP(WOL::TUser *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL GetGametypeInfo(unsigned, int, unsigned char **, int *, char **, char **) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestFind(WOL::TUser * user) override
	{
		Finds.emplace_back(user->name);
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestPage(WOL::TUser *, char *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL SetFindPage(int, int) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL SetSquelch(WOL::TUser *, int) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL GetSquelch(WOL::TUser *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL SetChannelFilter(int) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestGameEnd() override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL SetLangFilter(int) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestChannelBan(char *, int) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL GetGametypeList(char **) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL GetHelpURL(char **) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL SetProductSKU(unsigned long) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL GetNick(int, char **, char **) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL SetNick(int, char *, char *, int) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL GetLobbyCount(int *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestRawMessage(char *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL GetAttributeValue(char *, char **) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL SetAttributeValue(char *, char *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL SetChannelExInfo(char *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL StopAutoping() override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestSquadInfo(unsigned long) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestSetTeam(int) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestSetLocale(int) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestUserLocale(WOL::TUser *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestUserTeam(WOL::TUser *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL GetNickLocale(int, int *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL SetNickLocale(int, int) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL GetLocaleString(char **, int) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL GetLocaleCount(int *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL SetClientVersion(unsigned long) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL SetCodepageFilter(int) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestBuddyList() override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestBuddyAdd(WOL::TUser *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestBuddyDelete(WOL::TUser *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestPublicUnicodeMessage(WideChar *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestPrivateUnicodeMessage(WOL::TUser *, WideChar *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestPublicUnicodeAction(WideChar *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestPrivateUnicodeAction(WOL::TUser *, WideChar *) override { return NotImplemented; }
	long OPENYR_SYSTEM_CALL RequestUnicodePage(WOL::TUser * user, WideChar * message) override
	{
		Pages.emplace_back(user->name, std::u16string(reinterpret_cast<char16_t const *>(message)));
		return 0;
	}
};
