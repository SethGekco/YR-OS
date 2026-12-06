#pragma once

// The online objects for the wave 21w (WOL pass) tests: a chat object that
// records the requests the pump and the game start make (the users'
// teams and locales asked, the channel's extra information, the product
// number, the public game options, the channel left, the pumps), a utility object recording pings,
// world domination state requests and pumps (average pings from a table),
// and a download object counting its pumps. Each installs itself in its
// WOL global for its life.
#include "session/wol.h"
#include "w19n_fakechat.h"

#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace W21w {

// The names of a chain of users (TUser::next).
inline std::vector<std::string> Names(WOL::TUser const * user)
{
	std::vector<std::string> names;
	for (; user != nullptr; user = user->next) {
		names.emplace_back(user->name);
	}
	return names;
}

struct Chat : W19nFakeChat
{
	std::vector<std::vector<std::string>> TeamAsks;
	std::vector<std::vector<std::string>> LocaleAsks;
	std::vector<std::string> ExInfos;
	std::vector<unsigned long> SKUs;
	std::vector<std::string> PublicOptions;
	int Leaves = 0;
	WOL::IChat * Earlier = nullptr;

	Chat() : Earlier(WOL::Chat) { WOL::Chat = this; }
	~Chat() { WOL::Chat = Earlier; }
	Chat(Chat const &) = delete;
	Chat & operator=(Chat const &) = delete;

	long OPENYR_SYSTEM_CALL RequestUserTeam(WOL::TUser * users) override
	{
		TeamAsks.push_back(Names(users));
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestUserLocale(WOL::TUser * users) override
	{
		LocaleAsks.push_back(Names(users));
		return 0;
	}
	long OPENYR_SYSTEM_CALL SetChannelExInfo(char * info) override
	{
		ExInfos.emplace_back(info);
		return 0;
	}
	long OPENYR_SYSTEM_CALL SetProductSKU(unsigned long sku) override
	{
		SKUs.push_back(sku);
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestChannelLeave() override
	{
		++Leaves;
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestPublicGameOptions(char * options) override
	{
		PublicOptions.emplace_back(options);
		return 0;
	}
	std::vector<std::string> Kicks;
	long OPENYR_SYSTEM_CALL RequestUserKick(WOL::TUser * user) override
	{
		Kicks.emplace_back(user->name);
		return 0;
	}
	std::vector<std::pair<int, int>> ListAsks;
	long ListResult = 0;
	long OPENYR_SYSTEM_CALL RequestChannelList(int type, int autoping) override
	{
		ListAsks.emplace_back(type, autoping);
		return ListResult;
	}
};

struct NetUtil : WOL::INetUtil
{
	struct State
	{
		std::string Host;
		int Port;
		unsigned Request;
	};
	std::vector<std::string> Pings;
	std::vector<State> States;
	std::map<unsigned long, int> Averages; // GetAvgPing's answers by address
	std::vector<unsigned long> AverageAsks;
	int Pumps = 0;
	WOL::INetUtil * Earlier = nullptr;

	NetUtil() : Earlier(WOL::NetUtil) { WOL::NetUtil = this; }
	~NetUtil() { WOL::NetUtil = Earlier; }
	NetUtil(NetUtil const &) = delete;
	NetUtil & operator=(NetUtil const &) = delete;

	long OPENYR_SYSTEM_CALL QueryInterface(void const *, void **) override { return 0; }
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return 1; }
	unsigned long OPENYR_SYSTEM_CALL Release() override { return 1; }
	long OPENYR_SYSTEM_CALL RequestGameresSend(char const *, int, unsigned char *, int) override { return 0; }
	long OPENYR_SYSTEM_CALL RequestLadderSearch(char const *, int, char const *, unsigned long, int, int, int, int, int) override
	{
		return 0;
	}
	// The ladder requests as "host:port keys sku team cond sort" and
	// "host:port keys sku".
	std::vector<std::string> LadderLists;
	std::vector<std::string> Highscores;
	long OPENYR_SYSTEM_CALL RequestLadderList(char const * host, int port, char const * keys, unsigned long sku, int team, int cond,
		int sort) override
	{
		LadderLists.push_back(std::string(host) + ":" + std::to_string(port) + " " + keys + " "
			+ std::to_string(sku) + " " + std::to_string(team) + " " + std::to_string(cond) + " "
			+ std::to_string(sort));
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestHighscore(char * host, int port, char * keys, unsigned long sku) override
	{
		Highscores.push_back(std::string(host) + ":" + std::to_string(port) + " " + keys + " " + std::to_string(sku));
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestPing(char const * host, int timeout, int * handle) override
	{
		Pings.push_back(std::string(host) + "/" + std::to_string(timeout));
		if (handle != nullptr) {
			*handle = static_cast<int>(Pings.size());
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL PumpMessages() override
	{
		++Pumps;
		return 0;
	}
	long OPENYR_SYSTEM_CALL GetAvgPing(unsigned long ip, int * avg) override
	{
		AverageAsks.push_back(ip);
		auto const found = Averages.find(ip);
		if (found != Averages.end()) {
			*avg = found->second;
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestWDTState(char * host, int port, unsigned char request) override
	{
		States.push_back(State{host, port, request});
		return 0;
	}
};

struct Download : WOL::IDownload
{
	int Pumps = 0;
	WOL::IDownload * Earlier = nullptr;

	Download() : Earlier(WOL::Download) { WOL::Download = this; }
	~Download() { WOL::Download = Earlier; }
	Download(Download const &) = delete;
	Download & operator=(Download const &) = delete;

	long OPENYR_SYSTEM_CALL QueryInterface(void const *, void **) override { return 0; }
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return 1; }
	unsigned long OPENYR_SYSTEM_CALL Release() override { return 1; }
	long OPENYR_SYSTEM_CALL DownloadFile(char *, char *, char *, char *, char *, char *) override { return 0; }
	long OPENYR_SYSTEM_CALL Abort() override { return 0; }
	long OPENYR_SYSTEM_CALL PumpMessages() override
	{
		++Pumps;
		return 0;
	}
};

// A user of the channel list: `name` (strcpy), flags, squad and address.
inline WOL::TUser User(char const * name, unsigned flags = 0, unsigned squad = 0, unsigned ip = 0)
{
	WOL::TUser user;
	std::strncpy(user.name, name, sizeof(user.name) - 1);
	user.flags = flags;
	user.squadID = squad;
	user.ipaddr = ip;
	return user;
}

} // namespace W21w
