// ScenarioClass's part of a saved game and the saved game's writer (wave
// 16a): Save (0x689310), its image, and SaveGame (0x67CEF0).

#include "scenario/scenarioclass.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "platform/com.h"
#include "platform/ime.h"
#include "platform/storage.h"
#include "runtime/systemtimer.h"
#include "saveload/cstreamclass.h"
#include "saveload/gamesave.h"
#include "saveload/ilinkstream.h"
#include "scenario/savegameinformation.h"
#include "session/sessionclass.h"
#include "trigger/triggerimage.h"
#include "types/savedlists.h"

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
	image[0x11E0] = TeamsPresent ? 1 : 0;
	Put32(image, 0x11E4, static_cast<unsigned>(NumCoopHumanStartSpots));
	PackTimer(image, 0x11E8, MissionTimer);
	Put32(image, 0x11F4, IdOf(MissionTimerTextCSF));
	std::memcpy(image + 0x11F8, MissionTimerText, sizeof MissionTimerText);
	PackTimer(image, 0x1248, AmbientTimer);
	Put32(image, 0x1254, static_cast<unsigned>(TechLevel));
	Put32(image, 0x1258, static_cast<unsigned>(Theater));
	std::memcpy(image + 0x125C, FileName, sizeof FileName);
	std::memcpy(image + 0x1C78, &CarryOverMoney, 8);
	Put32(image, 0x1C80, static_cast<unsigned>(CarryOverCap));
	PackVariables(image, 0x1C88, GlobalVariables, GlobalVariableCount);
	PackVariables(image, 0x248A, LocalVariables, LocalVariableCount);
	image[0x34A5] = TrainCrate ? 1 : 0;
	image[0x34A6] = TiberiumGrowthEnabled ? 1 : 0;
	image[0x34A7] = VeinGrowthEnabled ? 1 : 0;
	image[0x34A8] = IceGrowthEnabled ? 1 : 0;
	image[0x34AA] = VariablesChanged ? 1 : 0;
	image[0x34AD] = TimerInherit ? 1 : 0;
	image[0x34B1] = TruckCrate ? 1 : 0;
	image[0x34B4] = IgnoreGlobalAITriggers ? 1 : 0;
	Put32(image, 0x34B8, static_cast<unsigned>(PlayerSideIndex));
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
	// Deliberate change: the original's 64 units are not terminated when
	// the name does not fit (the docfile call then reads past them); here
	// the last unit is always 0.
	WideChar wideName[0x40] = {};
	Platform::Multi_Byte_To_Wide(name, -1, wideName, 0x40); // 0x7E11C4
	wideName[0x3F] = 0;

	SaveGameInterfaces held;
	Game::Release_Storage(held.Storage); // 0x67FDD0 (nothing held yet)
	if (static_cast<int>(Platform::Stg_Create_Docfile(wideName, Platform::StorageCreateExclusive, &held.Storage)) < 0) { // 0x7E15C8
		Game::Release_Storage(held.Storage); // 0x67FDD0
		return false;
	}

	SavegameInformation info; // 0x680FF0
	info.SetInternalVersion(static_cast<int>(Game::Savegame_Magic)); // 0x681080; 0x83D560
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

	// The original raises a COM error (_com_issue_error 0x7DC720 with
	// E_POINTER) for a null storage, stream or link where it calls through
	// one; nothing catches it on the way out. Here each such case lets go
	// of what is held and answers false, as the failures beside it do.
	if (held.Storage == nullptr) {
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
	if (static_cast<int>(Platform_CoCreateInstance(CStreamClass::CLSID, nullptr, 7, Platform::UnknownId, &created)) >= 0) { // 0x7E15FC; 0x7E9540
		Platform::StorageUnknown * const unknown = static_cast<Platform::StorageUnknown *>(created);
		if (static_cast<int>(Platform_OleRun(unknown)) >= 0) { // 0x7E1600
			void * link = nullptr;
			unknown->QueryInterface(ILinkStream::IID, &link); // slot 0
			held.Link = static_cast<ILinkStream *>(link);
		}
		unknown->Release(); // slot 2
	}
	if (held.Link == nullptr) { // the COM error, see above
		held.Release_All();
		return false;
	}
	if (static_cast<int>(held.Link->Link_Stream(held.Stream)) < 0) { // slot +0x0C
		// Its log line (0x4068E0) is dropped.
		held.Release_All();
		return false;
	}

	// The save stream's IStream; a failure other than E_NOINTERFACE raises
	// the COM error in the original (here: let go, false).
	long const queried = Game::Query_Stream(held.Persist, held.Link); // 0x680F70
	if (static_cast<int>(queried) < 0 && static_cast<unsigned>(queried) != 0x80004002u) {
		held.Release_All();
		return false;
	}
	// Deliberate change: without an IStream the original hands the object
	// writer a null stream, which it calls through at once; here nothing
	// is written and the save fails.
	bool const saved = held.Persist != nullptr && Game::Save_All(held.Persist); // 0x67D300

	if (static_cast<int>(held.Link->Unlink_Stream(nullptr)) < 0) { // slot +0x10
		held.Release_All();
		return false;
	}
	held.Stream->Release(); // slot 2
	held.Stream = nullptr;
	if (static_cast<int>(held.Storage->Commit(0)) < 0) { // slot +0x24
		held.Release_All();
		return false;
	}
	// Its log line (0x4068E0) is dropped.
	held.Release_All();
	return saved;
}
