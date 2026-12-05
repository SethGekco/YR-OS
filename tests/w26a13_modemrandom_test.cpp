// Wave 26 (w26a13, middle range): the modem host's random map
// (ModemHost::Select_Random_Map, 0x5B9C90, the modem's copy of
// NetShare::Choose_Random_Map), with the random map dialog staged by
// W23dStage as tests/w23m_rmgdialog_test.cpp stages it (a string table
// without labels, the lent input manager). Expected values by hand from the
// disassembly: cancelled, nothing but PreviewReady (set on the way out);
// accepted, a new mission at the old count chosen (ScenarioIndex,
// ScenarioFilename and the scenario's FileName), the settings saved, a new
// preview and WM_PAINT posted, OptionsChanged; accepted again, the mission
// found takes the new description and digest.
// VERIFIES 0x5B9C90
#include "w24u_b_standins.h"
#include "w23d_stage.h"
#include "w13s_ddraw.h"

#include "convert/bytepalette.h"
#include "drawing/drawing.h"
#include "file/rawfileclass.h"
#include "game/game.h"
#include "game/mainloop.h"
#include "graphics/surface.h"
#include "ipx/modemlobby.h"
#include "mapseed/mapseedclass.h"
#include "mapseed/rmgcells.h"
#include "mapseed/rmgdialog.h"
#include "platform/ddraw.h"
#include "runtime/pending.h"
#include "runtime/randomizer.h"
#include "runtime/refcountptr.h"
#include "scenario/previewclass.h"
#include "scenario/scenarioclass.h"
#include "session/multimission.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/dialogshims.h"
#include "ui/netshare.h"
#include "ui/wwmouseclass.h"
#include "wol/sinkoptions.h"
#include "wol/wdt.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include "ipx/modemlobby.h"
#include "lobby/lobby.h"
#include "platform/postmessage.h"

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

bool (*SeenService)() = nullptr;
char hostWindow = 0;
std::vector<unsigned> Posted;

void Test_Select_Random_Map()
{
	MapSeedClass & seed = MapSeedClass::Instance;
	SessionClass & session = SessionClass::Instance;
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	Platform::PostMessageHandler = [](void * window, unsigned message, std::uintptr_t, std::intptr_t) {
		if (window == &hostWindow) {
			Posted.push_back(message);
		}
		return 1;
	};
	ModemHost host;
	host.Window = &hostWindow;
	int const count = session.MultiMission.Count;
	auto * const old = new PreviewClass();
	ModemLobby::Preview = old;

	// Cancelled.
	W23dStage::Install([](int round) {
		if (round == 0) {
			SeenService = RMG::IdleCallBack;
			*W23dStage::Answer_Of() = 2;
		}
	});
	WOL::PreviewReady = false;
	host.OptionsChanged = false;
	host.Select_Random_Map();
	Check("cancelled: the modem's service", SeenService == &ModemHost::Lobby_Service);
	Check("cancelled: PreviewReady set on the way out", WOL::PreviewReady);
	Check("cancelled: nothing else", !host.OptionsChanged && session.MultiMission.Count == count
		&& ModemLobby::Preview == old && Posted.empty());
	W23dStage::Remove();

	// Accepted: every pump answers 1.
	W23dStage::Install([](int) {
		if (int * const answer = W23dStage::Answer_Of()) {
			*answer = 1;
		}
	});
	std::u16string const text = u"A map";
	std::memcpy(seed.DescriptionBuffer, text.c_str(), (text.size() + 1) * sizeof(WideChar));
	char * const hash = NetShare::Settings_Hash_Text();
	std::string const digest = hash;
	::operator delete(hash);
	session.Config.ScenarioIndex = -5;
	host.Select_Random_Map();
	Check("accepted: a new mission at the old count", session.MultiMission.Count == count + 1);
	if (session.MultiMission.Count == count + 1) {
		::MultiMission const & mission = *session.MultiMission.Items[count];
		Check("accepted: the mission", std::strcmp(mission.FileName, "RandMap.Sed") == 0
			&& std::u16string(mission.Description) == text && digest == mission.Digest
			&& mission.MinPlayers == 2 && mission.MaxPlayers == 4);
	}
	Check("accepted: chosen", session.Config.ScenarioIndex == count
		&& std::strcmp(session.ScenarioFilename, "RandMap.Sed") == 0
		&& std::strcmp(scenario.FileName, "RandMap.Sed") == 0);
	RawFileClass saved("RandMap.Sed");
	Check("accepted: the settings saved", saved.Exists(false));
	Check("accepted: a new preview, WM_PAINT posted", ModemLobby::Preview != nullptr && Posted.size() == 1
		&& Posted[0] == 0xF);
	Check("accepted: PreviewReady, OptionsChanged", WOL::PreviewReady && host.OptionsChanged);

	// Again: the mission found takes the new description.
	std::u16string const other = u"Other";
	std::memcpy(seed.DescriptionBuffer, other.c_str(), (other.size() + 1) * sizeof(WideChar));
	host.OptionsChanged = false;
	session.Config.ScenarioIndex = -5;
	host.Select_Random_Map();
	Check("again: found, not added", session.MultiMission.Count == count + 1
		&& std::u16string(session.MultiMission.Items[count]->Description) == other
		&& session.Config.ScenarioIndex == count && host.OptionsChanged && Posted.size() == 2);
	W23dStage::Remove();

	delete session.MultiMission.Items[count];
	session.MultiMission.Count = count;
	delete ModemLobby::Preview;
	ModemLobby::Preview = nullptr;
	std::remove("RandMap.Sed");
	Platform::PostMessageHandler = nullptr;
	ScenarioClass::Instance = nullptr;
}

} // namespace

int main()
{
	mkdir("w26a13_modemrandom.d", 0755);
	if (chdir("w26a13_modemrandom.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	StringTable::IsLoaded = true;
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;
	DSurface::WindowedMode = true;
	SessionClass::Instance.GameMode = 1; // a modem game
	Game::InMainLoop = true;

	Test_Select_Random_Map();

	Game::InMainLoop = false;
	if (chdir("..") != 0) {
		std::printf("FAIL no way back\n");
		return 1;
	}
	if (failures == 0) {
		std::printf("w26a13_modemrandom: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
