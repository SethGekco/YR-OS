// The session's constructor (wave 19a, network pass): the static Instance
// gets the executable's defaults before main, a session made later the
// same ones, and the globals the constructor writes (the online code's
// mangler lists, MaxAhead, FrameSendRate, the record bits, the debug flags)
// are set again. Expected values by hand from the disassembly of 0x6970A0.
// VERIFIES 0x6970A0
#include "game/globals.h"
#include "ipx/ipxconnclass.h"
#include "session/sessionclass.h"
#include "session/wol.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool IsBroadcast(IPXAddressClass const & address)
{
	for (unsigned char const byte : address.NetworkNumber) {
		if (byte != 0xFF) {
			return false;
		}
	}
	for (unsigned char const byte : address.NodeAddress) {
		if (byte != 0xFF) {
			return false;
		}
	}
	return true;
}

bool IsZero(IPXAddressClass const & address)
{
	for (unsigned char const byte : address.NetworkNumber) {
		if (byte != 0) {
			return false;
		}
	}
	for (unsigned char const byte : address.NodeAddress) {
		if (byte != 0) {
			return false;
		}
	}
	return true;
}

// The values every session starts with.
void CheckDefaults(char const * which, SessionClass const & session)
{
	char what[160];
	auto check = [&](char const * field, bool ok) {
		std::snprintf(what, sizeof(what), "%s: %s", which, field);
		Check(what, ok);
	};
	check("game mode, protocol", session.GameMode == 0 && session.MPGameMode == nullptr && session.CommProtocol == 2
		&& session.unknown_0C == 0 && session.unknown_10 == 0);
	SessionOptionsClass const * const sets[3] = {&session.Skirmish, &session.LAN, &session.WOL};
	for (SessionOptionsClass const * const set : sets) {
		bool slots = true;
		for (auto const & slot : set->SlotData) {
			slots = slots && slot[0] == 0 && slot[1] == 0 && slot[2] == 0;
		}
		check("an option set", set->MPGameMode == 0 && set->ScenIndex == 0 && set->GameSpeed == 1
			&& set->Credits == 10000 && set->UnitCount == 10 && set->ShortGame && set->SuperWeaponsAllowed
			&& set->BuildOffAlly && set->MCVRepacks && set->CratesAppear && slots);
	}
	GameOptionsType const & config = session.Config;
	check("config", config.ScenarioIndex == 0 && config.Bases && config.Money == 0 && !config.BridgeDestruction
		&& !config.Crates && !config.ShortGame && !config.SWAllowed && !config.BuildOffAlly && config.GameSpeed == 0
		&& !config.MultiEngineer && !config.unknown_1D && config.UnitCount == 0 && config.AIPlayers == 0
		&& config.AIDifficulty == 1 && !config.AlliesAllowed && !config.HarvesterTruce && !config.CaptureTheFlag
		&& !config.FogOfWar && !config.MCVRedeploy);
	bool slots = true;
	for (int i = 0; i < 8; ++i) {
		slots = slots && config.AISlots.Countries[i] == -1 && config.AISlots.Colors[i] == -1;
	}
	check("the AI slots' countries and colours", slots);
	check("side and colour", session.idxSide == 0 && session.idxSide2 == -1 && session.PlayerColor == 2
		&& session.unknown_160 == -1 && session.Side == 0 && session.Side2 == -1 && session.Color == 2
		&& session.Color2 == -1 && session.UniqueID == 0 && session.Handle[0] == 0);
	check("chat", session.WOLTaunts && session.LANTaunts && session.AnimateInternetMessages
		&& session.AnimateLanMessages && session.LastMessage[0] == 0 && (session.unknown_1FBC & 1) == 0);
	bool ports = true;
	for (unsigned short const port : session.Ports) {
		ports = ports && port == 0;
	}
	check("ports", ports);
	check("players", session.MultiplayerObserver == 0 && session.Unknown_304 == 0 && session.LastNickSlot == -1
		&& !session.WOLLimitResolution && session.MPlayerMax == 8 && session.MPlayerCount == 0
		&& session.MaxMaxAhead == 15 && session.PrecalcMaxAhead == 0 && session.PrecalcDesiredFrameRate == 0);
	bool name = true;
	for (WideChar const unit : session.MasterPlayerName) {
		name = name && unit == 0;
	}
	check("master", name && session.MasterPlayerID == -1);
	check("route server", session.UseRouter && !session.ChoosingHost && session.unknown_308C == 0
		&& session.unknown_3094 == -1 && session.unknown_30A0 == 0
		&& session.unknown_30A4 == 0 && session.unknown_30A8 == -1);
	check("game state", !session.field_688 && !session.SawCompletion && !session.OutOfSync && session.LoadGame == 0
		&& session.SaveGame == 0 && session.HasDestNet == 0 && !session.InLobby && session.Suspended == 0);
	bool stats = true;
	for (SessionClass::MPStatsType const & entry : session.MPStats) {
		stats = stats && entry.Name[0] == 0 && entry.MaxRoundTrip == 0 && entry.Resends == 0 && entry.Lost == 0
			&& entry.PercentLost == 0 && entry.MaxAvgRoundTrip == 0 && entry.FrameSyncStalls == 0
			&& entry.CommandCoundStalls == 0 && IsZero(entry.Address);
	}
	check("statistics zeroed, their addresses too", stats);
	bool addresses = IsBroadcast(session.RouterAddress) && IsBroadcast(session.DestNet)
		&& IsBroadcast(session.unknown_1EC4) && IsBroadcast(session.GlobalReceiveAddress)
		&& IsBroadcast(session.unknown_2988);
	for (IPXAddressClass const & address : session.unknown_2994) {
		addresses = addresses && IsBroadcast(address);
	}
	check("the other addresses broadcast", addresses);
	check("the record file", session.RecordFile.GetFileName() != nullptr
		&& std::strcmp(session.RecordFile.GetFileName(), "RECORD.BIN") == 0);
	bool words = true;
	for (int const word : session.unknown_908) {
		words = words && word == 0;
	}
	for (int const word : session.unknown_928) {
		words = words && word == -1;
	}
	check("the word runs", words);
	check("bytes and words", !session.unknown_23D4 && session.unknown_23D5
		&& session.GlobalReceiveProductID == 0 && session.PacketBufferLength == 0x22E && !session.unknown_2878 && !session.unknown_2F48
		&& session.unknown_2FF0 == 0x4E2 && session.unknown_2FF4 == 0 && session.unknown_3018
		&& session.unknown_301C == 0 && !session.unknown_306C && session.unknown_306E == 0
		&& session.unknown_3070 == 0 && !session.unknown_3078 && session.unknown_30AC == 0x7FFFFFFF
		&& session.unknown_30B0 == 0 && session.unknown_30B4 == 0 && session.unknown_30B8[0] == 0
		&& session.unknown_30B8[1] == 0 && session.unknown_30B8[2] == 0 && !session.unknown_30C8
		&& session.unknown_30CC == 0 && session.unknown_30D0 == 0 && session.PrintCRCFrame == 0);
	check("the serial defaults", (session.ModemFlags & 1) != 0 && session.PhoneIndex == 0
		&& session.SerialDefaults.Port == 0x2F8 && session.SerialDefaults.IRQ == 3
		&& session.SerialDefaults.Baud == 9600 && session.SerialDefaults.DialMethod == 0
		&& session.SerialDefaults.InitStringIndex == -1 && session.SerialDefaults.CallWaitStringIndex == 0
		&& session.SerialDefaults.CallWaitString[0] == 0 && session.unknown_28F8 == 0);
	check("the scenario", session.ScenarioFilename[0] == 0 && session.unknown_8CC == 0 && !session.unknown_8D0
		&& session.ScenarioMaxPlayers == 0);
	bool vectors = session.MultiMission.Count == 0 && session.MultiMission.CapacityIncrement == 10
		&& session.unknown_vector_8F0.Count == 0 && session.unknown_vector_280C.Count == 0
		&& session.unknown_vector_2824.Count == 0 && session.PhoneBook.Count == 0 && session.InitStrings.Count == 0
		&& session.WaitTexts.Count == 0;
	check("the vectors empty", vectors);
}

void TestStatic()
{
	// Before anything here changed it: the executable's defaults and the
	// globals the constructor set.
	CheckDefaults("static", SessionClass::Instance);
	Check("static: MaxAhead and FrameSendRate", Game::Network::MaxAhead == 15 && Game::Network::FrameSendRate == 5);
	Check("static: the network globals", Game::Network::LatencyFudge == 1 && Game::Network::RouteResponse == 20);
	Check("static: the countdowns run on the system clock", SessionClass::Instance.unknown_2F8C[0].StartTime != -1
		&& SessionClass::Instance.unknown_2F8C[7].TimeLeft == 0);
}

void TestNew()
{
	// The globals the constructor writes, changed first.
	std::memset(WOL::ManglerHosts, 'x', sizeof(WOL::ManglerHosts));
	for (int & port : WOL::ManglerPorts) {
		port = 4005;
	}
	Game::Network::MaxAhead = 3;
	Game::Network::FrameSendRate = 1;
	Game::Network::LatencyFudge = 7;
	Game::Network::UseRouteServer = true;
	Game::Network::RouteResponse = 99;
	Game::NetworkText[0] = u'x';
	Game::NetworkText[1] = u'y';
	RouteServer::OwnPort = 0x12345678;
	Unsorted::RecordingFlag = 0xF;
	Unsorted::EnableMPDebug = true;
	Unsorted::DrawMPDebugStats = true;
	SessionClass * const session = new SessionClass();
	CheckDefaults("new", *session);
	bool hosts = true;
	for (auto const & host : WOL::ManglerHosts) {
		for (char const c : host) {
			hosts = hosts && c == 0;
		}
	}
	bool ports = true;
	for (int const port : WOL::ManglerPorts) {
		ports = ports && port == 0;
	}
	Check("new: the mangler lists cleared", hosts && ports);
	Check("new: MaxAhead 15, FrameSendRate 5", Game::Network::MaxAhead == 15 && Game::Network::FrameSendRate == 5);
	Check("new: the record bits cleared, the others kept", Unsorted::RecordingFlag == 8);
	Check("new: the debug flags cleared", !Unsorted::EnableMPDebug && !Unsorted::DrawMPDebugStats);
	Check("new: the network globals", Game::Network::LatencyFudge == 1 && !Game::Network::UseRouteServer
		&& Game::Network::RouteResponse == 20 && Game::NetworkText[0] == 0 && Game::NetworkText[1] == u'y'
		&& RouteServer::OwnPort == 0x12340000);
	delete session;
}

} // namespace

int main()
{
	TestStatic();
	TestNew();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
