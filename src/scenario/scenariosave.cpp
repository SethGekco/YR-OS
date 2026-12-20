// ScenarioClass's part of a saved game, the saved game's writer (wave 16a:
// Save 0x689310, its image, SaveGame 0x67CEF0) and its reader (wave 16b:
// Load 0x689470, the loading constructor 0x683560, LoadGame 0x67E440).

#include "scenario/scenarioclass.h"

#include "abstracttype/abstracttypeclass.h"
#include "aircraft/aircrafttrackerclass.h"
#include "anim/animclass.h"
#include "astar/astarclass.h"
#include "audio/vocclass.h"
#include "audio/volumestruct.h"
#include "bomb/bomblistclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "empulse/empulseclass.h"
#include "game/gameclear.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "kamikaze/kamikaze.h"
#include "layer/logicclass.h"
#include "library/beta4.h"
#include "library/delta3.h"
#include "library/gamma10.h"
#include "library/gamma3.h"
#include "library/library.h"
#include "lighting/lightsourceclass.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "object/pointerexpirednotification.h"
#include "particle/particlesystemclass.h"
#include "planning/planningtokenclass.h"
#include "platform/com.h"
#include "platform/ime.h"
#include "platform/storage.h"
#include "platform/windowops.h"
#include "radar/radarclass.h"
#include "radar/radareventclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "runtime/gamenew.h"
#include "runtime/systemtimer.h"
#include "saveload/classids.h"
#include "saveload/cstreamclass.h"
#include "saveload/gamesave.h"
#include "saveload/ilinkstream.h"
#include "scenario/savegameinformation.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "smudge/smudgetypeclass.h"
#include "super/lightningstorm.h"
#include "swizzle/swizzlemanagerclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "terrain/veinholemonsterclass.h"
#include "terraintype/terraintypeclass.h"
#include "text/stringtable.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/triggerimage.h"
#include "types/savedlists.h"
#include "types/technotypeclass.h"
#include "types/tiberiumclass.h"
#include "ui/ownerdraw.h"
#include "ui/progressscreenclass.h"

#include <cstring>
#include <vector>

// gamemd 0x689310 ScenarioClass::Save(IStream *) (?)
void ScenarioClass::Save(IStream * stream)
{
	// The elapsed timer is stopped while the image is taken (the log line
	// with its value, 0x4068E0, is compiled out and dropped).
	bool const wasStopped = ElapsedTimer.StartTime == -1; // +0x614
	if (!wasStopped) {
		int const now = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40 on the timer's clock
		int const started = ElapsedTimer.StartTime;
		ElapsedTimer.StartTime = -1;
		ElapsedTimer.TimeLeft += now - started; // +0x61C
	}
	std::vector<unsigned char> image(ImageSize, 0);
	Pack_Image(image.data());
	stream->Write(image.data(), ImageSize, nullptr); // slot +0x10
	SavedLists::Write(stream, AllowableUnits);        // +0x34D4  inline
	SavedLists::Write(stream, AllowableUnitMaximums); // +0x34F0  inline
	SavedLists::Write(stream, DropshipUnitCounts);    // +0x350C  inline
	if (!wasStopped && ElapsedTimer.StartTime == -1) {
		ElapsedTimer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	}
}

namespace {

using namespace TriggerImage;

void PackTimer(unsigned char * image, int at, CDTimerClass const & timer)
{
	Put32(image, at, static_cast<unsigned>(timer.StartTime));
	Put32(image, at + 4, static_cast<unsigned>(timer.Clock));
	Put32(image, at + 8, static_cast<unsigned>(timer.TimeLeft));
}

void PackCell(unsigned char * image, int at, CellStruct const & cell)
{
	Put16(image, at, static_cast<unsigned short>(cell.X));
	Put16(image, at + 2, static_cast<unsigned short>(cell.Y));
}

void PackLighting(unsigned char * image, int at, LightingStruct const & lighting)
{
	Put32(image, at + 0x00, static_cast<unsigned>(lighting.Tint.Red));
	Put32(image, at + 0x04, static_cast<unsigned>(lighting.Tint.Green));
	Put32(image, at + 0x08, static_cast<unsigned>(lighting.Tint.Blue));
	Put32(image, at + 0x0C, static_cast<unsigned>(lighting.Ground));
	Put32(image, at + 0x10, static_cast<unsigned>(lighting.Level));
}

void PackVariables(unsigned char * image, int at, ScenarioVariable const * variables, int count)
{
	for (int i = 0; i < count; ++i) {
		std::memcpy(image + at, variables[i].Name, sizeof variables[i].Name);
		image[at + 0x28] = variables[i].Value ? 1 : 0;
		at += 0x29;
	}
}

static_assert(sizeof(double) == 8);

} // namespace

void ScenarioClass::Pack_Image(unsigned char * image) const
{
	Put32(image, 0x00, SpecialFlags);
	Put32(image, 0x214, static_cast<unsigned>(UniqueID));
	image[0x218] = Random.Disabled ? 1 : 0;
	Put32(image, 0x21C, static_cast<unsigned>(Random.Next1));
	Put32(image, 0x220, static_cast<unsigned>(Random.Next2));
	for (int i = 0; i < 250; ++i) {
		Put32(image, 0x224 + 4 * i, Random.Table[i]);
	}
	Put32(image, 0x60C, static_cast<unsigned>(Difficulty1));
	PackTimer(image, 0x614, ElapsedTimer);
	PackTimer(image, 0x620, PauseTimer);
	Put32(image, 0x62C, static_cast<unsigned>(PauseCount));
	image[0x630] = IsGamePaused ? 1 : 0;
	for (int i = 0; i < WaypointCount; ++i) {
		PackCell(image, 0x632 + 4 * i, Waypoints[i]);
	}
	Put32(image, 0x112C, static_cast<unsigned>(StartX));
	Put32(image, 0x1130, static_cast<unsigned>(StartY));
	Put32(image, 0x1134, static_cast<unsigned>(Width));
	Put32(image, 0x1138, static_cast<unsigned>(Height));
	Put32(image, 0x113C, static_cast<unsigned>(NumberStartingPoints));
	for (int i = 0; i < 8; ++i) {
		Put32(image, 0x1140 + 8 * i, static_cast<unsigned>(StartingPoints[i].X));
		Put32(image, 0x1144 + 8 * i, static_cast<unsigned>(StartingPoints[i].Y));
	}
	for (int i = 0; i < 16; ++i) {
		Put32(image, 0x1180 + 4 * i, static_cast<unsigned>(HouseIndices[i]));
	}
	for (int i = 0; i < 8; ++i) {
		PackCell(image, 0x11C0 + 4 * i, HouseHomeCells[i]);
	}
	image[0x11E0] = TeamsPresent ? 1 : 0;
	Put32(image, 0x11E4, static_cast<unsigned>(NumCoopHumanStartSpots));
	PackTimer(image, 0x11E8, MissionTimer);
	Put32(image, 0x11F4, IdOf(MissionTimerTextCSF));
	std::memcpy(image + 0x11F8, MissionTimerText, sizeof MissionTimerText);
	PackTimer(image, 0x1248, AmbientTimer);
	Put32(image, 0x1254, static_cast<unsigned>(TechLevel));
	Put32(image, 0x1258, static_cast<unsigned>(Theater));
	std::memcpy(image + 0x125C, FileName, sizeof FileName);
	std::memcpy(image + 0x04, NextScenario, sizeof NextScenario);
	std::memcpy(image + 0x108, AltNextScenario, sizeof AltNextScenario);
	for (int i = 0; i < 0x400; ++i) {
		Put16(image, 0x1450 + 2 * i, static_cast<unsigned short>(Briefing[i]));
	}
	std::memcpy(image + 0x1C50, BriefingCSF, sizeof BriefingCSF);
	Put32(image, 0x3598, static_cast<unsigned>(unknown_3598));
	std::memcpy(image + 0x1C78, &CarryOverMoney, 8);
	Put32(image, 0x1C80, static_cast<unsigned>(CarryOverCap));
	PackVariables(image, 0x1C88, GlobalVariables, GlobalVariableCount);
	PackVariables(image, 0x248A, LocalVariables, LocalVariableCount);
	PackCell(image, 0x348E, View1);
	PackCell(image, 0x3492, View2);
	PackCell(image, 0x3496, View3);
	PackCell(image, 0x349A, View4);
	image[0x34A5] = TrainCrate ? 1 : 0;
	image[0x34A6] = TiberiumGrowthEnabled ? 1 : 0;
	image[0x34A7] = VeinGrowthEnabled ? 1 : 0;
	image[0x34A8] = IceGrowthEnabled ? 1 : 0;
	image[0x34AA] = VariablesChanged ? 1 : 0;
	image[0x34AD] = TimerInherit ? 1 : 0;
	image[0x34B1] = TruckCrate ? 1 : 0;
	image[0x34B4] = IgnoreGlobalAITriggers ? 1 : 0;
	Put32(image, 0x34B8, static_cast<unsigned>(PlayerSideIndex));
	image[0x34BD] = IsRandom ? 1 : 0;
	image[0x34BE] = PickedUpAnyCrate ? 1 : 0;
	Put32(image, 0x34CC, static_cast<unsigned>(CampaignIndex));
	// +0x34D4, +0x34F0, +0x350C: the three lists, written after the image.
	Put32(image, 0x3528, static_cast<unsigned>(AmbientOriginal));
	Put32(image, 0x352C, static_cast<unsigned>(AmbientCurrent));
	Put32(image, 0x3530, static_cast<unsigned>(AmbientTarget));
	PackLighting(image, 0x3534, NormalLighting);
	Put32(image, 0x3548, static_cast<unsigned>(IonAmbient));
	PackLighting(image, 0x354C, IonLighting);
	Put32(image, 0x3560, static_cast<unsigned>(NukeAmbient));
	PackLighting(image, 0x3564, NukeLighting);
	Put32(image, 0x3578, static_cast<unsigned>(NukeAmbientChangeRate));
	Put32(image, 0x357C, static_cast<unsigned>(DominatorAmbient));
	PackLighting(image, 0x3580, DominatorLighting);
	Put32(image, 0x3594, static_cast<unsigned>(DominatorAmbientChangeRate));
	Put16(image, 0x35A0, static_cast<unsigned short>(Stage));
	image[0x35A2] = UserInputLocked ? 1 : 0;
	Pack_Defaults_Fields(image);
}

// The fields declared for Set_Defaults (0x683610), in the image the same
// way.
void ScenarioClass::Pack_Defaults_Fields(unsigned char * image) const
{
	Put32(image, 0x20C, static_cast<unsigned>(HomeCell));
	Put32(image, 0x210, static_cast<unsigned>(AltHomeCell));
	Put32(image, 0x610, static_cast<unsigned>(Difficulty2));
	PackTimer(image, 0x1218, ShroudRegrowTimer);
	PackTimer(image, 0x1224, FogTimer);
	PackTimer(image, 0x1230, IceTimer);
	PackTimer(image, 0x123C, unknown_timer_123c);
	for (int i = 0; i < 0x2D; ++i) {
		Put16(image, 0x1360 + 2 * i, static_cast<unsigned short>(Name[i]));
	}
	std::memcpy(image + 0x13BA, UIName, sizeof UIName);
	for (int i = 0; i < 0x2D; ++i) {
		Put16(image, 0x13DA + 2 * i, static_cast<unsigned short>(UINameLoaded[i]));
	}
	int const movies[7] = {IntroMovie, BriefMovie, WinMovie, LoseMovie, ActionMovie, PostScoreMovie, PreMapSelectMovie};
	for (int i = 0; i < 7; ++i) {
		Put32(image, 0x1434 + 4 * i, static_cast<unsigned>(movies[i]));
	}
	Put32(image, 0x1C70, static_cast<unsigned>(ThemeIndex));
	Put32(image, 0x1C74, static_cast<unsigned>(HumanPlayerHouseTypeIndex));
	Put32(image, 0x1C84, static_cast<unsigned>(Percent));
	Put32(image, 0x34A0, static_cast<unsigned>(unknown_34A0));
	image[0x34A4] = FreeRadar ? 1 : 0;
	image[0x34A9] = BridgeDestroyed ? 1 : 0;
	image[0x34AB] = AmbientChanged ? 1 : 0;
	image[0x34AC] = EndOfGame ? 1 : 0;
	image[0x34AE] = SkipScore ? 1 : 0;
	image[0x34AF] = OneTimeOnly ? 1 : 0;
	image[0x34B0] = SkipMapSelect ? 1 : 0;
	image[0x34B2] = FillSilos ? 1 : 0;
	image[0x34B3] = TiberiumDeathToVisceroid ? 1 : 0;
	image[0x34BC] = MultiplayerOnly ? 1 : 0;
	PackTimer(image, 0x34C0, unknown_timer_34C0);
	Put32(image, 0x34D0, static_cast<unsigned>(StartingDropships));
	Put32(image, 0x359C, static_cast<unsigned>(InitTime));
	Put32(image, 0x35A4, static_cast<unsigned>(ParTimeEasy));
	Put32(image, 0x35A8, static_cast<unsigned>(ParTimeMedium));
	Put32(image, 0x35AC, static_cast<unsigned>(ParTimeDifficult));
	std::memcpy(image + 0x35B0, UnderParTitle, 0x1F);
	std::memcpy(image + 0x35CF, UnderParMessage, 0x1F);
	std::memcpy(image + 0x35EE, OverParTitle, 0x1F);
	std::memcpy(image + 0x360D, OverParMessage, 0x1F);
	std::memcpy(image + 0x362C, LSLoadMessage, 0x1F);
	std::memcpy(image + 0x364B, LSBrief, 0x1F);
	Put32(image, 0x366C, static_cast<unsigned>(LS640BriefLocX));
	Put32(image, 0x3670, static_cast<unsigned>(LS640BriefLocY));
	Put32(image, 0x3674, static_cast<unsigned>(LS800BriefLocX));
	Put32(image, 0x3678, static_cast<unsigned>(LS800BriefLocY));
	std::memcpy(image + 0x367C, LS640BkgdName, 0x40);
	std::memcpy(image + 0x36BC, LS800BkgdName, 0x40);
	std::memcpy(image + 0x36FC, LS800BkgdPal, 0x40);
}

namespace {

// The interfaces SaveGame holds (its _com_ptr_t locals): each released when
// set, in the order the executable releases them on every way out.
struct SaveGameInterfaces
{
	Platform::StorageStream * Persist = nullptr; // the save stream's IStream
	ILinkStream * Link = nullptr;                // the save stream's ILinkStream
	Platform::StorageStream * Stream = nullptr;  // the file's CONTENTS stream
	Platform::Storage * Storage = nullptr;       // the file

	void Release_All()
	{
		if (Persist != nullptr) {
			Persist->Release();
		}
		if (Link != nullptr) {
			Link->Release();
		}
		if (Stream != nullptr) {
			Stream->Release();
		}
		if (Storage != nullptr) {
			Storage->Release();
		}
	}
};

// "CONTENTS", the stream's name (0x83D5A8).
WideChar const ContentsName[] = {'C', 'O', 'N', 'T', 'E', 'N', 'T', 'S', 0};

} // namespace

// gamemd 0x67CEF0 ScenarioClass::SaveGame(char const *, wchar_t const *, bool)
bool ScenarioClass::SaveGame(char const * name, WideChar const * description, bool barGraph)
{
	(void)barGraph; // not read
	// The log line with the name and description (0x4068E0) is compiled
	// out and dropped.
	// The name widened into 64 units the stack held.
	WideChar wideName[0x40];
	Platform::Multi_Byte_To_Wide(name, -1, wideName, 0x40); // 0x7E11C4
	if constexpr (Fixes::Enabled) {
		// FIX SaveGameNameEnd: the executable's 64 units are unterminated
		// when the name does not fit, and the docfile call reads on past
		// them into what the stack held; this makes the last unit 0.
		wideName[0x3F] = 0;
	}

	SaveGameInterfaces held;
	Game::Release_Storage(held.Storage); // 0x67FDD0 (nothing held yet)
	if (static_cast<int>(Platform::Stg_Create_Docfile(wideName, Platform::StorageCreateExclusive, &held.Storage)) < 0) { // 0x7E15C8
		Game::Release_Storage(held.Storage); // 0x67FDD0
		return false;
	}

	SavegameInformation info; // 0x680FF0
	// LIBRARY Gamma10 (Ares 1.0): the mod's name and version in the stamp.
	info.SetInternalVersion(static_cast<int>(Library::Points ? Library::Gamma10::Save_Magic(Game::Savegame_Magic)
															 : Game::Savegame_Magic)); // 0x681080; 0x83D560
	info.SetScenarioDescription(description);                  // 0x6810A0
	info.SetVersion(1);                                        // 0x681060
	info.SetPlayerHouse(HouseClass::CurrentPlayer->Type->UIName); // 0x6810D0; +0x34, +0x60
	info.SetCampaign(Instance->CampaignIndex);                 // 0x681110; +0x34CC
	info.SetScenarioNumber(Instance->TechLevel);               // 0x681130; +0x1254
	info.SetExecutableName("SUN.EXE");                         // 0x6811C0; 0x83D5BC
	info.SetGameType(SessionClass::Instance.GameMode);         // 0x6812C0; 0xA8B238
	unsigned now[2] = {};
	Platform::File_Time_Now(now);                              // CoFileTimeNow 0x7E15E8
	info.SetLastSaveTime(now);                                 // 0x681280
	info.SetStartTime(now);                                    // 0x681200
	info.SetPlayTime(now);                                     // 0x681240
	info.Write(held.Storage);                                  // 0x6812E0, its answer dropped

	// FIX SaveGameComError: the executable raises a COM error
	// (_com_issue_error 0x7DC720, E_POINTER) for a null storage, stream or
	// link where it calls through one, and with the HRESULT for a failed
	// IStream query other than E_NOINTERFACE; nothing catches it on the
	// way out. This lets go of what is held and answers false instead, as
	// the failures beside it do.
	if (held.Storage == nullptr) {
		if constexpr (!Fixes::Enabled) {
			ComSupport::Issue_Error(ComSupport::PointerError);
		}
		return false;
	}
	if (static_cast<int>(held.Storage->CreateStream(ContentsName, Platform::StorageCreateExclusive, 0, 0, &held.Stream)) < 0) { // slot +0x0C
		held.Release_All();
		return false;
	}

	// The save stream: made through its class id (CLSCTX 7, IUnknown at
	// 0x817BC0), run, and asked for its ILinkStream (0x83D598).
	Game::Release_Link(held.Link); // 0x67FDE0 (nothing held yet)
	void * created = nullptr;
	if (static_cast<int>(Platform_CoCreateInstance(ClassIds::CStream, nullptr, 7, Platform::UnknownId, &created)) >= 0) { // 0x7E15FC; 0x7E9540
		Platform::StorageUnknown * const unknown = static_cast<Platform::StorageUnknown *>(created);
		if (static_cast<int>(Platform_OleRun(unknown)) >= 0) { // 0x7E1600
			void * link = nullptr;
			unknown->QueryInterface(ILinkStream::IID, &link); // slot 0
			held.Link = static_cast<ILinkStream *>(link);
		}
		unknown->Release(); // slot 2
	}
	if (held.Link == nullptr) { // (see FIX SaveGameComError)
		if constexpr (!Fixes::Enabled) {
			ComSupport::Issue_Error(ComSupport::PointerError);
		}
		held.Release_All();
		return false;
	}
	if (static_cast<int>(held.Link->Link_Stream(held.Stream)) < 0) { // slot +0x0C
		// Its log line (0x4068E0) is dropped.
		held.Release_All();
		return false;
	}

	// The save stream's IStream; a failure other than E_NOINTERFACE raises
	// the COM error with its HRESULT (see FIX SaveGameComError).
	long const queried = Game::Query_Stream(held.Persist, held.Link); // 0x680F70
	if (static_cast<int>(queried) < 0 && static_cast<unsigned>(queried) != 0x80004002u) {
		if constexpr (!Fixes::Enabled) {
			ComSupport::Issue_Error(queried);
		}
		held.Release_All();
		return false;
	}
	// FIX SaveGameNoStream: without an IStream (E_NOINTERFACE) the
	// executable hands the object writer a null stream, which it writes
	// through at once (a fault); this writes nothing and fails the save.
	bool const saved = (!Fixes::Enabled || held.Persist != nullptr) && Game::Save_All(held.Persist); // 0x67D300

	if (static_cast<int>(held.Link->Unlink_Stream(nullptr)) < 0) { // slot +0x10
		held.Release_All();
		return false;
	}
	if (held.Stream == nullptr) { // (see FIX SaveGameComError)
		if constexpr (!Fixes::Enabled) {
			ComSupport::Issue_Error(ComSupport::PointerError);
		}
	} else {
		held.Stream->Release(); // slot 2
	}
	held.Stream = nullptr;
	if (static_cast<int>(held.Storage->Commit(0)) < 0) { // slot +0x24
		held.Release_All();
		return false;
	}
	// Its log line (0x4068E0) is dropped.
	held.Release_All();
	return saved;
}

namespace {

using namespace TriggerImage;

// A four-byte field of the image (an int, an enum or an unsigned word).
template<class T>
void GetWord(T & field, unsigned char const * image, int at)
{
	field = static_cast<T>(static_cast<int>(Get32(image, at)));
}

void UnpackTimer(unsigned char const * image, int at, CDTimerClass & timer)
{
	GetWord(timer.StartTime, image, at);
	GetWord(timer.Clock, image, at + 4);
	GetWord(timer.TimeLeft, image, at + 8);
}

void UnpackCell(unsigned char const * image, int at, CellStruct & cell)
{
	cell.X = static_cast<short>(Get16(image, at));
	cell.Y = static_cast<short>(Get16(image, at + 2));
}

void UnpackLighting(unsigned char const * image, int at, LightingStruct & lighting)
{
	GetWord(lighting.Tint.Red, image, at + 0x00);
	GetWord(lighting.Tint.Green, image, at + 0x04);
	GetWord(lighting.Tint.Blue, image, at + 0x08);
	GetWord(lighting.Ground, image, at + 0x0C);
	GetWord(lighting.Level, image, at + 0x10);
}

void UnpackVariables(unsigned char const * image, int at, ScenarioVariable * variables, int count)
{
	for (int i = 0; i < count; ++i) {
		std::memcpy(variables[i].Name, image + at, sizeof variables[i].Name);
		variables[i].Value = image[at + 0x28] != 0;
		at += 0x29;
	}
}

// The empty wide string at 0x887734.
WideChar const EmptyCaption[1] = {0};

// The timer caption looked up again from its label (the loading
// constructor and Load each do it, with their own line numbers).
WideChar const * Timer_Caption(char const * text, int line)
{
	if (text[0] != '\0') {
		return StringTable::LoadString(text, nullptr, "D:\\ra2mdpost\\Scenario.CPP", line); // 0x734E60; 0x83D838
	}
	return EmptyCaption;
}

} // namespace

void ScenarioClass::Unpack_Image(unsigned char const * image)
{
	GetWord(SpecialFlags, image, 0x00);
	GetWord(UniqueID, image, 0x214);
	Random.Disabled = image[0x218] != 0;
	GetWord(Random.Next1, image, 0x21C);
	GetWord(Random.Next2, image, 0x220);
	for (int i = 0; i < 250; ++i) {
		Random.Table[i] = Get32(image, 0x224 + 4 * i);
	}
	GetWord(Difficulty1, image, 0x60C);
	UnpackTimer(image, 0x614, ElapsedTimer);
	UnpackTimer(image, 0x620, PauseTimer);
	GetWord(PauseCount, image, 0x62C);
	IsGamePaused = image[0x630] != 0;
	for (int i = 0; i < WaypointCount; ++i) {
		UnpackCell(image, 0x632 + 4 * i, Waypoints[i]);
	}
	GetWord(StartX, image, 0x112C);
	GetWord(StartY, image, 0x1130);
	GetWord(Width, image, 0x1134);
	GetWord(Height, image, 0x1138);
	GetWord(NumberStartingPoints, image, 0x113C);
	for (int i = 0; i < 8; ++i) {
		GetWord(StartingPoints[i].X, image, 0x1140 + 8 * i);
		GetWord(StartingPoints[i].Y, image, 0x1144 + 8 * i);
	}
	for (int i = 0; i < 16; ++i) {
		GetWord(HouseIndices[i], image, 0x1180 + 4 * i);
	}
	for (int i = 0; i < 8; ++i) {
		UnpackCell(image, 0x11C0 + 4 * i, HouseHomeCells[i]);
	}
	TeamsPresent = image[0x11E0] != 0;
	GetWord(NumCoopHumanStartSpots, image, 0x11E4);
	UnpackTimer(image, 0x11E8, MissionTimer);
	MissionTimerTextCSF = FromId<WideChar const>(Get32(image, 0x11F4)); // the saved address, replaced below
	std::memcpy(MissionTimerText, image + 0x11F8, sizeof MissionTimerText);
	UnpackTimer(image, 0x1248, AmbientTimer);
	GetWord(TechLevel, image, 0x1254);
	GetWord(Theater, image, 0x1258);
	std::memcpy(FileName, image + 0x125C, sizeof FileName);
	std::memcpy(NextScenario, image + 0x04, sizeof NextScenario);
	std::memcpy(AltNextScenario, image + 0x108, sizeof AltNextScenario);
	for (int i = 0; i < 0x400; ++i) {
		Briefing[i] = static_cast<WideChar>(Get16(image, 0x1450 + 2 * i));
	}
	std::memcpy(BriefingCSF, image + 0x1C50, sizeof BriefingCSF);
	GetWord(unknown_3598, image, 0x3598);
	std::memcpy(&CarryOverMoney, image + 0x1C78, 8);
	GetWord(CarryOverCap, image, 0x1C80);
	UnpackVariables(image, 0x1C88, GlobalVariables, GlobalVariableCount);
	UnpackVariables(image, 0x248A, LocalVariables, LocalVariableCount);
	UnpackCell(image, 0x348E, View1);
	UnpackCell(image, 0x3492, View2);
	UnpackCell(image, 0x3496, View3);
	UnpackCell(image, 0x349A, View4);
	TrainCrate = image[0x34A5] != 0;
	TiberiumGrowthEnabled = image[0x34A6] != 0;
	VeinGrowthEnabled = image[0x34A7] != 0;
	IceGrowthEnabled = image[0x34A8] != 0;
	VariablesChanged = image[0x34AA] != 0;
	TimerInherit = image[0x34AD] != 0;
	TruckCrate = image[0x34B1] != 0;
	IgnoreGlobalAITriggers = image[0x34B4] != 0;
	GetWord(PlayerSideIndex, image, 0x34B8);
	IsRandom = image[0x34BD] != 0;
	PickedUpAnyCrate = image[0x34BE] != 0;
	GetWord(CampaignIndex, image, 0x34CC);
	// +0x34D4, +0x34F0, +0x350C: the three lists, read after the image.
	GetWord(AmbientOriginal, image, 0x3528);
	GetWord(AmbientCurrent, image, 0x352C);
	GetWord(AmbientTarget, image, 0x3530);
	UnpackLighting(image, 0x3534, NormalLighting);
	GetWord(IonAmbient, image, 0x3548);
	UnpackLighting(image, 0x354C, IonLighting);
	GetWord(NukeAmbient, image, 0x3560);
	UnpackLighting(image, 0x3564, NukeLighting);
	GetWord(NukeAmbientChangeRate, image, 0x3578);
	GetWord(DominatorAmbient, image, 0x357C);
	UnpackLighting(image, 0x3580, DominatorLighting);
	GetWord(DominatorAmbientChangeRate, image, 0x3594);
	Stage = static_cast<short>(Get16(image, 0x35A0));
	UserInputLocked = image[0x35A2] != 0;
	Unpack_Defaults_Fields(image);
}

// Pack_Defaults_Fields' inverse.
void ScenarioClass::Unpack_Defaults_Fields(unsigned char const * image)
{
	GetWord(HomeCell, image, 0x20C);
	GetWord(AltHomeCell, image, 0x210);
	GetWord(Difficulty2, image, 0x610);
	UnpackTimer(image, 0x1218, ShroudRegrowTimer);
	UnpackTimer(image, 0x1224, FogTimer);
	UnpackTimer(image, 0x1230, IceTimer);
	UnpackTimer(image, 0x123C, unknown_timer_123c);
	for (int i = 0; i < 0x2D; ++i) {
		Name[i] = static_cast<WideChar>(Get16(image, 0x1360 + 2 * i));
	}
	std::memcpy(UIName, image + 0x13BA, sizeof UIName);
	for (int i = 0; i < 0x2D; ++i) {
		UINameLoaded[i] = static_cast<WideChar>(Get16(image, 0x13DA + 2 * i));
	}
	int * const movies[7] = {&IntroMovie, &BriefMovie, &WinMovie, &LoseMovie, &ActionMovie, &PostScoreMovie,
		&PreMapSelectMovie};
	for (int i = 0; i < 7; ++i) {
		GetWord(*movies[i], image, 0x1434 + 4 * i);
	}
	GetWord(ThemeIndex, image, 0x1C70);
	GetWord(HumanPlayerHouseTypeIndex, image, 0x1C74);
	GetWord(Percent, image, 0x1C84);
	GetWord(unknown_34A0, image, 0x34A0);
	FreeRadar = image[0x34A4] != 0;
	BridgeDestroyed = image[0x34A9] != 0;
	AmbientChanged = image[0x34AB] != 0;
	EndOfGame = image[0x34AC] != 0;
	SkipScore = image[0x34AE] != 0;
	OneTimeOnly = image[0x34AF] != 0;
	SkipMapSelect = image[0x34B0] != 0;
	FillSilos = image[0x34B2] != 0;
	TiberiumDeathToVisceroid = image[0x34B3] != 0;
	MultiplayerOnly = image[0x34BC] != 0;
	UnpackTimer(image, 0x34C0, unknown_timer_34C0);
	GetWord(StartingDropships, image, 0x34D0);
	GetWord(InitTime, image, 0x359C);
	GetWord(ParTimeEasy, image, 0x35A4);
	GetWord(ParTimeMedium, image, 0x35A8);
	GetWord(ParTimeDifficult, image, 0x35AC);
	std::memcpy(UnderParTitle, image + 0x35B0, 0x1F);
	std::memcpy(UnderParMessage, image + 0x35CF, 0x1F);
	std::memcpy(OverParTitle, image + 0x35EE, 0x1F);
	std::memcpy(OverParMessage, image + 0x360D, 0x1F);
	std::memcpy(LSLoadMessage, image + 0x362C, 0x1F);
	std::memcpy(LSBrief, image + 0x364B, 0x1F);
	GetWord(LS640BriefLocX, image, 0x366C);
	GetWord(LS640BriefLocY, image, 0x3670);
	GetWord(LS800BriefLocX, image, 0x3674);
	GetWord(LS800BriefLocY, image, 0x3678);
	std::memcpy(LS640BkgdName, image + 0x367C, 0x40);
	std::memcpy(LS800BkgdName, image + 0x36BC, 0x40);
	std::memcpy(LS800BkgdPal, image + 0x36FC, 0x40);
}

// gamemd 0x683560 ScenarioClass::ScenarioClass(noinit_t) (?)
void ScenarioClass::ConstructNoInit()
{
	// The generator made again with seed 0: the table the image brought is
	// replaced (quirk kept).
	Random = Randomizer(0); // 0x65C6D0 on +0x218
	PauseTimer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40 on +0x624; +0x620
	PauseTimer.TimeLeft = 0;                                        // +0x628
	// DynamicVectorClass<TechnoTypeClass *>(0, null) with TypeList's vtable
	// (0x68C200, 0x7E4E18) and TypeList<int>'s twice (0x477DB0, 0x7E4DD8):
	// the image's stale words dropped. Here the lists the object held are
	// emptied (SavedLists::Reset).
	SavedLists::Reset(AllowableUnits);        // +0x34D4
	SavedLists::Reset(AllowableUnitMaximums); // +0x34F0
	SavedLists::Reset(DropshipUnitCounts);    // +0x350C
	MissionTimerTextCSF = Timer_Caption(MissionTimerText, 0x158); // +0x11F4 from +0x11F8
}

// gamemd 0x689470 ScenarioClass::Load(IStream *) (?)
void ScenarioClass::Load(IStream * stream)
{
	if (ElapsedTimer.StartTime != -1) { // +0x614
		int const now = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40 on +0x618
		int const started = ElapsedTimer.StartTime;
		ElapsedTimer.StartTime = -1;
		ElapsedTimer.TimeLeft += now - started; // +0x61C
	}
	// The image over the object; its answer is not looked at. After a
	// failed read the fields keep what they had (the image starts as the
	// object's own).
	std::vector<unsigned char> image(ImageSize, 0);
	Pack_Image(image.data());
	stream->Read(image.data(), ImageSize, nullptr); // slot +0x0C
	Unpack_Image(image.data());
	if constexpr (Library::Points) {
		// LIBRARY Delta3 numeric variables (Phobos 0.3): the loaded flags
		// are the values (the numbers are not in the save).
		Library::Delta3::Clear_Variables(true);
	}
	ConstructNoInit(); // 0x683560
	SavedLists::Reader reader(stream);
	SavedLists::Reset(AllowableUnits); // 0x68C200 with 0 and null, TypeList's vtable 0x7E4E18
	reader.Read(AllowableUnits);       // AddItem 0x68C260
	SavedLists::Reset(AllowableUnitMaximums); // 0x477DB0, 0x7E4DD8
	reader.Read(AllowableUnitMaximums);       // 0x477EC0
	SavedLists::Reset(DropshipUnitCounts);
	reader.Read(DropshipUnitCounts);
	for (int i = 0; i < AllowableUnits.Count; ++i) { // +0x34E4
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&AllowableUnits.Items[i])); // 0x6CF240 on 0xB0C110
	}
	MissionTimerTextCSF = Timer_Caption(MissionTimerText, 0x19D0);
	// Started from now when stopped, whether or not it ran when saved
	// (quirk kept). The log line with its value is dropped.
	if (ElapsedTimer.StartTime == -1) {
		ElapsedTimer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	}
}

// gamemd 0x6851F0 ScenarioClass::Clear_Scenario() (?)
void ScenarioClass::Clear_Scenario()
{
	// The log lines (0x4068E0, a bare ret) are dropped: "Map.Init_Clear()",
	// "Logic.Init()", "CurrentObjects.Clear()", "Scen->Clear_All_Waypoints()"
	// and "Init_Campaigns()".
	Instance->UniqueID = 1000000;   // 0xA8B230; +0x214
	Instance->Random.Disabled = true; // +0x218, until the end
	VolumeBeforePause = 0x4000;                    // 0x83D834
	SessionClass::PausedLevels->Volume.Set(0x4000); // 0x407150 on [0x87E758], not checked
	VocClass::StopAllTracked();          // 0x750FA0
	HouseClass::CurrentPlayer = nullptr; // 0xA83D4C
	Instance->Set_Defaults();            // 0x683610
	LightningStorm::RequestStop();       // 0x53A090

	// The isometric tile types out of the type list (from the end; the kind
	// asked through the IRTTITypeInfo interface's slot 3, RemoveItem in
	// line), so that the deletion of every object and type spares them;
	// then each put back (AddItem in line; one that does not fit is left
	// out).
	DynamicVectorClass<AbstractTypeClass *> & types = AbstractTypeClass::Array; // 0xA8E968
	for (int i = types.Count - 1; i >= 0; --i) {
		if (types.Items[i]->WhatAmI() == AbstractType::IsotileType && i < types.Count) {
			types.RemoveItem(i);
		}
	}
	Game::Clear_All_Objects(); // 0x534450
	for (int i = 0; i < IsometricTileTypeClass::Array.Count; ++i) { // 0xA8ED38
		types.AddItem(IsometricTileTypeClass::Array.Items[i]);     // 0xA8ED2C
	}

	MapClass::Instance.DestructCells();           // 0x565B00 on 0x87F7E8
	if constexpr (Library::Points) {
		// LIBRARY Beta4 (NPatch Extended's fix 79): no shake carried over.
		if (Library::Beta4::Clear_Shake()) {
			MapClass::Instance.ScreenShakeX = 0;
			MapClass::Instance.ScreenShakeY = 0;
		}
	}
	MapClass::Instance.ZoneConnections.Clear();   // +0x50; DynamicVectorClass::Clear in line
	TagClass::DeleteAll();                        // 0x6E5570
	for (int i = 0; i < GlobalVariableCount; ++i) { // 0x29 apart, below 0x802
		ScenarioClass * const scenario = Instance;
		if (scenario->GlobalVariables[i].Value) { // +0x1CB0
			scenario->GlobalVariables[i].Value = false;
			scenario->VariablesChanged = true;  // +0x34AA
			TagClass::NotifyGlobalChanged(i);   // 0x6E57F0
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta3 numeric variables (Phobos 0.3): the globals' too.
		Library::Delta3::Clear_Variables(false);
	}

	// A new tactical view (operator new 0xE18 and its constructor; null
	// when there is no memory).
	if (TacticalClass::Instance != nullptr) { // 0x887324
		delete TacticalClass::Instance;        // slot 8 with 1
	}
	TacticalClass * const view = GameNew<TacticalClass>(); // 0x6D1C20
	TacticalClass::Instance = view;
	Drawing::ClearDirtyAreas(); // 0x6DA980

	// Every object deleted with relighting off: a bullet through its
	// Release (slot 2), anything else through its deleting destructor;
	// each takes itself out of the list (0xA8E360).
	LightSourceClass::LightingEnabled = false; // 0x829AE4
	DynamicVectorClass<AbstractClass *> & objects = PointerExpiredNotification::NotifyInvalid_A8E360.Array;
	while (objects.Count != 0) { // 0xA8E370
		AbstractClass * const object = objects.Items[0]; // 0xA8E364
		int const count = objects.Count;
		if constexpr (Fixes::Enabled) {
			// FIX ClearScenarioNullObject: the executable asks a null entry
			// its kind (slot 11 through null, a fault); this only removes
			// it.
			if (object == nullptr) {
				objects.RemoveItem(0);
				continue;
			}
		}
		if (object->WhatAmI() == AbstractType::Bullet) { // slot 11
			object->Release();
		} else {
			delete object; // slot 8 with 1 (the executable checks for null here)
		}
		if constexpr (Fixes::Enabled) {
			// FIX ClearScenarioStuckObject: an object that stays in the
			// list (a bullet still referenced) makes the executable loop
			// forever; this removes its entry.
			if (objects.Count == count && objects.Items[0] == object) {
				objects.RemoveItem(0);
			}
		}
	}
	LightSourceClass::LightingEnabled = true;

	// Every tag type deleted (each takes itself out of the list).
	DynamicVectorClass<TagTypeClass *> & tagTypes = TagTypeClass::Array; // 0xB0E780
	while (tagTypes.Count != 0) { // 0xB0E790
		TagTypeClass * const type = tagTypes.Items[0]; // 0xB0E784
		int const count = tagTypes.Count;
		if (type != nullptr) {
			delete type; // slot 8 with 1
		}
		if constexpr (Fixes::Enabled) {
			// FIX ClearScenarioStuckTagType: a null entry (or a type that
			// stays listed) makes the executable loop forever; this removes
			// it.
			if (tagTypes.Count == count && tagTypes.Items[0] == type) {
				tagTypes.RemoveItem(0);
			}
		}
	}
	MapClass::MapTags.Clear();     // 0x8B41A8; DynamicVectorClass::Clear in line
	LogicClass::LogicTags.Clear(); // 0x8B40C8

	ScenarioClass * scenario = Instance;
	scenario->ParTimeEasy = 3600;                      // +0x35A4
	scenario->ParTimeMedium = scenario->ParTimeEasy;   // +0x35A8
	scenario->ParTimeDifficult = scenario->ParTimeEasy; // +0x35AC
	scenario->UnderParTitle[0] = '\0';   // +0x35B0
	scenario->UnderParMessage[0] = '\0'; // +0x35CF
	scenario->OverParTitle[0] = '\0';    // +0x35EE
	scenario->OverParMessage[0] = '\0';  // +0x360D

	LightSourceClass::DeleteAll();         // 0x5549A0
	LightningStorm::Clear();               // 0x539760
	EMPulseClass::DeleteAll();             // 0x4C5470
	VeinholeMonsterClass::DeleteAll();     // 0x74D760
	TiberiumClass::FreeAllSpreadLogic();   // 0x722390
	TiberiumClass::FreeAllGrowthLogic();   // 0x722E50
	BombListClass::Instance.Clear();       // 0x439110 on 0x87F5D8
	Kamikaze::Instance.Clear();            // 0x54E6F0 on 0xABC5F8
	AircraftTrackerClass::Instance.Clear(); // 0x413800 on 0x887888
	PlanningTokenClass::Clear_All();       // 0x6370B0
	MapClass::Instance.MapRect = RectangleStruct{0, 0, 0, 0}; // 0x87F8D4 .. 0x87F8E0

	DisplayClass::Instance.MouseInitClear(); // 0x5BDF50 on 0x87F7E8
	LogicClass::Instance.Clear();      // 0x87F778, slot 3
	ObjectClass::CurrentObjects.Clear(); // 0xA8ECB8; DynamicVectorClass::Clear in line
	scenario = Instance;
	for (int i = 0; i < WaypointCount; ++i) { // +0x632, 702 words
		scenario->Waypoints[i] = UndefinedWaypointCell; // 0xB05458
	}
	Game::Init_Campaigns(); // 0x52CB90

	// The scenario's particle system: its particles told they are gone,
	// then the system deleted (when it is still there) and forgotten.
	if (Game::ScenarioParticleSystem != nullptr) { // 0xA8ED78
		static_cast<ParticleSystemClass *>(Game::ScenarioParticleSystem)->UnInit_All_Particles(); // 0x62E650
		if (Game::ScenarioParticleSystem != nullptr) {
			delete Game::ScenarioParticleSystem; // slot 8 with 1
		}
		Game::ScenarioParticleSystem = nullptr;
	}

	Instance->Random.Disabled = false;            // +0x218
	TechnoClass::Reset_Hotkey_Timers();           // 0x734210
	TechnoClass::ClearSidebarTabObject(nullptr);  // 0x734270
	RadarEventClass::ClearLastEvents();           // 0x660C50
	Instance->UniqueID = 1000000;                 // +0x214
}

// gamemd 0x685120 ScenarioClass::Post_Load_Game() (?)
void ScenarioClass::Post_Load_Game()
{
	BuildingTypeClass::Init_Cloak_And_ToTile();          // 0x465450
	TiberiumClass::Init_After_Load();                    // 0x7236D0
	VeinholeMonsterClass::TheaterInit(Instance->Theater); // 0x74D450; 0xA8B230 +0x1258
	TerrainTypeClass::Init(Instance->Theater);            // 0x71DCA0
	SmudgeTypeClass::LoadFromIniList(Instance->Theater);  // 0x6B5490
	RadarClass::Instance.Init_For_Load();                 // 0x655B20 on 0x87F7E8
	// The timer at 0xB0EA80, its clock the frame: the frames it had left
	// then (none once they are used up; as it is when never started),
	// counted from now.
	CDTimerClass & timer = TechnoClass::Timer_B0EA80;
	int const now = Unsorted::CurrentFrame; // 0xA8ED84
	if (timer.StartTime != -1) {
		int const elapsed = now - timer.StartTime;
		timer.TimeLeft = elapsed < timer.TimeLeft ? timer.TimeLeft - elapsed : 0; // 0xB0EA88
	}
	timer.StartTime = now;
	AStarClass::Instance.SetMapDimensions(MapClass::Instance.MapRect); // 0x42AC00 on 0x87E8B8; 0x87F8D4
	LightningStorm::Init();                                           // 0x53AB50
	AnimClass::Reset_Tiberium_LightConvert();                         // 0x4261D0
	MapClass::Instance.RedrawSidebar(2);                              // 0x4F42F0 on 0x87F7E8
	Platform::Invalidate_Rect(Game::hWnd, nullptr, 0);                // InvalidateRect 0x7E149C; 0xB73550
	TechnoClass::Reset_Hotkey_Timers();                               // 0x734210
	TechnoClass::ClearSidebarTabObject(nullptr);                      // 0x734270
	RadarEventClass::ClearLastEvents();                               // 0x660C50
	if constexpr (Library::Points) {
		Library::Gamma3::Cameos_After_Load(); // LIBRARY Gamma3 Whiteboy fix (Ares 0.3): those past the 75th listed again
	}
}

namespace {

// The interfaces LoadGame holds (its _com_ptr_t locals): the file for the
// summary (its pointer reused for the save stream's IUnknown), the file
// again, its CONTENTS stream, the save stream's ILinkStream and IStream.
struct LoadGameInterfaces
{
	Platform::Storage * Summary = nullptr;          // +0x10
	Platform::Storage * Storage = nullptr;          // +0x18
	Platform::StorageStream * Stream = nullptr;     // +0x1C
	ILinkStream * Link = nullptr;                   // +0x14
	Platform::StorageStream * Persist = nullptr;    // +0x20

	// Every way out after the link releases these four, in this order.
	void Release_All()
	{
		if (Persist != nullptr) {
			Persist->Release();
		}
		if (Link != nullptr) {
			Link->Release();
		}
		if (Stream != nullptr) {
			Stream->Release();
		}
		if (Storage != nullptr) {
			Storage->Release();
		}
	}
};

} // namespace

// gamemd 0x67E440 ScenarioClass::LoadGame(const char*)
bool ScenarioClass::LoadGame(char const * name)
{
	// The log line with the name (0x4068E0) is compiled out and dropped.
	SavegameInformation info; // 0x680FF0
	// The name widened into 64 units the stack held (FIX SaveGameNameEnd
	// (as above) ends them).
	WideChar wideName[0x40];
	Platform::Multi_Byte_To_Wide(name, -1, wideName, 0x40); // 0x7E11C4
	if constexpr (Fixes::Enabled) {
		wideName[0x3F] = 0;
	}

	LoadGameInterfaces held;
	Game::Release_Storage(held.Summary); // 0x67FDD0 (nothing held yet)
	if (static_cast<int>(Platform::Stg_Open_Storage(wideName, 0x12, &held.Summary)) < 0) { // 0x7E15E4; read-write, exclusive
		Game::Release_Storage(held.Summary);
		return false;
	}
	if (static_cast<int>(info.Read(held.Summary)) < 0) { // 0x681840
		Game::Release_Storage(held.Summary);
		return false;
	}
	Game::Release_Storage(held.Summary); // 0x67FDD0: released, the pointer kept
	SessionClass::Instance.GameMode = info.GetGameType(); // 0x6812D0; 0xA8B238
	SwizzleManagerClass::Instance.Reset(); // 0x6CF230 on 0xB0C110

	// The file again, for reading only (STGM_SHARE_DENY_WRITE), the name
	// widened again into 64 units of their own (0x474 below the frame top).
	WideChar readName[0x40];
	Platform::Multi_Byte_To_Wide(name, -1, readName, 0x40);
	if constexpr (Fixes::Enabled) {
		readName[0x3F] = 0; // FIX SaveGameNameEnd (as above)
	}
	Game::Release_Storage(held.Storage); // 0x67FDD0 (nothing held yet)
	if (static_cast<int>(Platform::Stg_Open_Storage(readName, 0x20, &held.Storage)) < 0) {
		Game::Release_Storage(held.Storage);
		return false;
	}
	// A null storage or link raises the COM error where the executable
	// calls through it, and a failed IStream query other than
	// E_NOINTERFACE with its HRESULT (see FIX SaveGameComError).
	if (held.Storage == nullptr) {
		if constexpr (!Fixes::Enabled) {
			ComSupport::Issue_Error(ComSupport::PointerError);
		}
		return false;
	}
	if (static_cast<int>(held.Storage->OpenStream(ContentsName, nullptr, 0x10, 0, &held.Stream)) < 0) { // slot +0x10
		if (held.Stream != nullptr) {
			held.Stream->Release();
		}
		held.Storage->Release();
		return false;
	}

	// The save stream: made through its class id (CLSCTX 7, IUnknown at
	// 0x817BC0), run, and asked for its ILinkStream (0x83D598). Its IUnknown
	// goes into the summary file's pointer.
	Game::Release_Link(held.Link); // 0x67FDE0 (nothing held yet)
	void * created = nullptr;
	if (static_cast<int>(Platform_CoCreateInstance(ClassIds::CStream, nullptr, 7, Platform::UnknownId, &created)) >= 0) { // 0x7E15FC; 0x7E9540
		Platform::StorageUnknown * const unknown = static_cast<Platform::StorageUnknown *>(created);
		if (static_cast<int>(Platform_OleRun(unknown)) >= 0) { // 0x7E1600
			void * link = nullptr;
			unknown->QueryInterface(ILinkStream::IID, &link); // slot 0
			held.Link = static_cast<ILinkStream *>(link);
		}
		unknown->Release(); // slot 2
	}
	if (held.Link == nullptr) { // (see FIX SaveGameComError)
		if constexpr (!Fixes::Enabled) {
			ComSupport::Issue_Error(ComSupport::PointerError);
		}
		held.Release_All();
		return false;
	}
	held.Link->Link_Stream(held.Stream); // slot +0x0C; its answer not looked at
	// The save stream's IStream (see FIX SaveGameComError for a failure).
	long const queried = Game::Query_Stream(held.Persist, held.Link); // 0x680F70
	if (static_cast<int>(queried) < 0 && static_cast<unsigned>(queried) != 0x80004002u) {
		if constexpr (!Fixes::Enabled) {
			ComSupport::Issue_Error(queried);
		}
		held.Release_All();
		return false;
	}

	ProgressScreenClass::Instance.Start(100.0, 0, nullptr); // 0x642A60 on 0xAC4F58
	// The object reader's answer is dropped (quirk kept: a failed load
	// still answers true).
	// FIX LoadGameNoStream: without an IStream (E_NOINTERFACE) the
	// executable hands the object reader a null stream, which it reads
	// through at once (a fault); this reads no objects.
	if (!Fixes::Enabled || held.Persist != nullptr) {
		Game::Load_All(held.Persist); // 0x67E730
	}
	held.Link->Unlink_Stream(nullptr); // slot +0x10; its answer not looked at
	SwizzleManagerClass::Instance.Reset(); // 0x6CF230: every pointer read is fixed now
	Post_Load_Game();                      // 0x685120
	TabClass::Instance.Init_IO();          // 0x6D03A0 on 0x87F7E8
	TabClass::Instance.Activate(1);        // 0x6D04F0
	TabClass::Instance.SidebarClass::InitGUI(); // 0x6ABD30, called directly
	TiberiumClass::InitAllGrowthLogic();   // 0x722D00
	TiberiumClass::InitAllSpreadLogic();   // 0x722240
	RadarClass::Instance.sub_657CE0();     // 0x657CE0 on 0x87F7E8
	Game::ScenarioStarted = true;          // 0xA8ED5C
	Unsorted::TacticalActive = true;       // 0xA8E378
	ToggleDisplayMode(true);               // 0x6842F0
	OwnerDraw::UnloadFrame();              // 0x72DEF0
	// The log line (0x4068E0) is dropped.
	held.Release_All();
	return true;
}
