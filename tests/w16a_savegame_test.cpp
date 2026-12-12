// The saved game's writer (wave 16a): ScenarioClass::SaveGame and the
// object writer under it, run end to end through LoadOptionsClass::SaveMission
// into a storage in memory (tests/w15u_memstorage.h) and the save stream
// (CStreamClass), and each small writer on its own.
// VERIFIES 0x67CEF0
// VERIFIES 0x67D300
// VERIFIES 0x67F7E0
// VERIFIES 0x689310
// VERIFIES 0x4C6340
// VERIFIES 0x6607D0
// VERIFIES 0x539890
// VERIFIES 0x674730
// VERIFIES 0x6614F0
// VERIFIES 0x661510
// VERIFIES 0x67FDD0
// VERIFIES 0x67FDE0
// VERIFIES 0x680F70
// VERIFIES 0x67A3C0
// VERIFIES 0x67A630
// VERIFIES 0x67A6E0
// VERIFIES 0x67A770
// VERIFIES 0x67A7D0
// VERIFIES 0x67A850
// VERIFIES 0x67A8E0
// VERIFIES 0x67FDF0
// VERIFIES 0x67FE70
// VERIFIES 0x67FEF0
// VERIFIES 0x67FF70
// VERIFIES 0x67FFF0
// VERIFIES 0x680070
// VERIFIES 0x6800F0
// VERIFIES 0x680170
// VERIFIES 0x6801F0
// VERIFIES 0x680270
// VERIFIES 0x6802F0
// VERIFIES 0x680370
// VERIFIES 0x6803F0
// VERIFIES 0x680470
// VERIFIES 0x6804F0
// VERIFIES 0x680570
// VERIFIES 0x6805F0
// VERIFIES 0x680670
// VERIFIES 0x6806F0
// VERIFIES 0x680770
// VERIFIES 0x6807F0
// VERIFIES 0x680870
// VERIFIES 0x6808F0
// VERIFIES 0x680970
// VERIFIES 0x6809F0
// VERIFIES 0x680A70
// VERIFIES 0x680AF0
// VERIFIES 0x680B70
// VERIFIES 0x680BF0
// VERIFIES 0x680C70
// VERIFIES 0x680CF0
// VERIFIES 0x680D70
// VERIFIES 0x680DF0
// VERIFIES 0x680E70
// VERIFIES 0x680EF0
//
// Expected values by hand from the disassembly: the offsets and sizes of
// every write and the order of the writers. The writers of other classes
// the object writer calls (the tactical view's and the house types' Save,
// the veinhole monsters, the aircraft tracker, the kamikaze and bomb lists,
// the sound, speech and theme state) are converted and tested elsewhere;
// their bytes here are what each writes on its own into a scratch stream.
// The map object's writer (0x5BE6D0) is real since wave 19g (its own test
// is tests/w19g_mousesave_test.cpp): its bytes here are what it writes on
// its own (W19gMap::Saved), over a map without cells. The skirmish options' writer (0x69B560) is converted since wave
// 16b (its own test is tests/w16u_loadgame_test.cpp).
#include "aircraft/aircrafttrackerclass.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "bomb/bomblistclass.h"
#include "display/displayclass.h"
#include "evade/evadeclass.h"
#include "game/globals.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "kamikaze/kamikaze.h"
#include "layer/logicclass.h"
#include "locomotion/classfactory.h"
#include "locomotion/locomotionclass.h"
#include "mission/missioncontrolclass.h"
#include "platform/com.h"
#include "platform/storage.h"
#include "radar/radareventclass.h"
#include "rules/powerups.h"
#include "rules/rulesclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "runtime/lzo.h"
#include "runtime/pending.h"
#include "runtime/structures.h"
#include "runtime/systemtimer.h"
#include "saveload/classids.h"
#include "saveload/cstreamclass.h"
#include "saveload/gamesave.h"
#include "saveload/ilinkstream.h"
#include "scenario/savegameinformation.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "super/lightningstorm.h"
#include "super/nukeflash.h"
#include "super/psydom.h"
#include "tactical/tacticalclass.h"
#include "terrain/veinholemonsterclass.h"
#include "theme/themeclass.h"
#include "trigger/triggerimage.h"
#include "ui/inputmanagerclass.h"
#include "ui/loadoptionsclass.h"
#include "ui/wwmouseclass.h"

#include "w12a_typerules.h"
#include "w15a_cellmap.h"
#include "w15u_memstorage.h"
#include "w19g_mapready.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using W15uStorage::MemoryStorage;
using Bytes = std::vector<unsigned char>;

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what.c_str());
		++failures;
	}
}

// A stream that keeps what is written to it; the writes after the first
// `Allowed` fail with E_FAIL (nothing kept), and so does the write
// numbered `FailOnly` (from 1; 0 for none).
struct Sink final : IStream
{
	long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long *) override { return static_cast<long>(static_cast<int>(0x80004005u)); }
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		++Writes;
		if (Writes > Allowed || Writes == FailOnly) {
			return static_cast<long>(static_cast<int>(0x80004005u));
		}
		unsigned char const * const at = static_cast<unsigned char const *>(buffer);
		Data.insert(Data.end(), at, at + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	Bytes Data;
	int Writes = 0;
	int Allowed = 1 << 30;
	int FailOnly = 0;
};

unsigned Word(Bytes const & bytes, std::size_t at)
{
	return TriggerImage::Get32(bytes.data(), static_cast<int>(at));
}

unsigned Half(Bytes const & bytes, std::size_t at)
{
	return TriggerImage::Get16(bytes.data(), static_cast<int>(at));
}

void Put(Bytes & bytes, unsigned value)
{
	unsigned char word[4];
	TriggerImage::Put32(word, 0, value);
	bytes.insert(bytes.end(), word, word + 4);
}

void Append(Bytes & bytes, Bytes const & more)
{
	bytes.insert(bytes.end(), more.begin(), more.end());
}

// A game object that notes its saves: class id {11111111-2222-3333-...},
// then "OBJ" and its tag. QueryInterface is AbstractClass's (the object for
// IPersistStream); Release answers ReleaseAnswer.
class Recorder final : public AbstractClass
{
public:
	explicit Recorder(unsigned char tag) : Tag(tag) {}
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override
	{
		*id = ClassID{0x11111111u, 0x2222, 0x3333, {1, 2, 3, 4, 5, 6, 7, 8}};
		return 0;
	}
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override
	{
		++Saves;
		LastClear = clearDirty;
		unsigned char const bytes[4] = {'O', 'B', 'J', Tag};
		stream->Write(bytes, 4, nullptr);
		return SaveAnswer;
	}
	unsigned long OPENYR_SYSTEM_CALL Release() override { return ReleaseAnswer; }
	AbstractType WhatAmI() const override { return AbstractType::None; }
	int Size() const override { return 0x24; }
	unsigned char Tag;
	int Saves = 0;
	int LastClear = -1;
	long SaveAnswer = 0;
	unsigned long ReleaseAnswer = 1;
};

Bytes RecordOf(unsigned char tag)
{
	return Bytes{0x11, 0x11, 0x11, 0x11, 0x22, 0x22, 0x33, 0x33, 1, 2, 3, 4, 5, 6, 7, 8, 'O', 'B', 'J', tag};
}

void TestVectorWriter()
{
	Recorder first('A');
	Recorder second('B');
	DynamicVectorClass<Recorder *> vector;
	vector.AddItem(&first);
	vector.AddItem(&second);

	Sink sink;
	Check("vector: answers 0", Game::Save_Vector(&sink, vector) == 0);
	Bytes expected;
	Put(expected, 2);
	Append(expected, RecordOf('A'));
	Append(expected, RecordOf('B'));
	Check("vector: the count, then each object's class id and save", sink.Data == expected);
	Check("vector: saved once each, the dirty flag cleared", first.Saves == 1 && second.Saves == 1 && first.LastClear == 1);

	// Release's answer is tested as an HRESULT (quirk kept).
	first.ReleaseAnswer = 0x80000000u;
	Sink stopped;
	Check("vector: a negative release count stops it", static_cast<int>(Game::Save_Vector(&stopped, vector)) < 0
		&& second.Saves == 1 && stopped.Data.size() == 4 + 20);
	first.ReleaseAnswer = 1;

	// A failed save stops it with its answer.
	first.SaveAnswer = static_cast<long>(static_cast<int>(0x80030103u));
	Sink failed;
	Check("vector: a failed save answered", Game::Save_Vector(&failed, vector) == first.SaveAnswer && second.Saves == 1);
	first.SaveAnswer = 0;

	// A failed count write answers that.
	Sink none;
	none.Allowed = 0;
	Check("vector: the count write failing", static_cast<int>(Game::Save_Vector(&none, vector)) < 0 && first.Saves == 3);

	// The empty vector: its count only.
	DynamicVectorClass<Recorder *> empty;
	Sink zero;
	Check("vector: empty, the count 0", Game::Save_Vector(&zero, empty) == 0 && zero.Data == Bytes(4, 0));

	// A pointer list: the count and the ids.
	Sink pointers;
	Check("pointers: answered", Game::Save_Pointers(&pointers, vector) == 0);
	Bytes ids;
	Put(ids, 2);
	Put(ids, TriggerImage::IdOf(&first));
	Put(ids, TriggerImage::IdOf(&second));
	Check("pointers: the count and the ids", pointers.Data == ids);
	Sink brokenList;
	brokenList.Allowed = 2;
	Check("pointers: the first failure stops it", static_cast<int>(Game::Save_Pointers(&brokenList, vector)) < 0
		&& brokenList.Writes == 3);
}

void TestEvade()
{
	EvadeClass & evade = EvadeClass::Instance;
	EvadeClass const saved = evade;
	std::memset(evade.CarryOverGlobals, 0, sizeof evade.CarryOverGlobals);
	evade.CarryOverGlobals[0] = 1;
	evade.CarryOverGlobals[49] = 1;
	evade.CarryOverMoney = 5000;
	evade.CarryOverTimer = 0x12345;
	evade.CarryOverDifficulty = 2;
	evade.CarryOverStage = 7;
	Sink sink;
	Check("evade: one write answered", evade.Save(&sink) == 0 && sink.Writes == 1 && sink.Data.size() == 0x44);
	Check("evade: the globals", sink.Data[0] == 1 && sink.Data[1] == 0 && sink.Data[49] == 1 && sink.Data[0x32] == 0);
	Check("evade: money +0x34, timer +0x38, difficulty +0x3C, stage +0x40", Word(sink.Data, 0x34) == 5000
		&& Word(sink.Data, 0x38) == 0x12345 && Word(sink.Data, 0x3C) == 2 && Half(sink.Data, 0x40) == 7
		&& sink.Data[0x42] == 0 && sink.Data[0x43] == 0);
	Sink failing;
	failing.Allowed = 0;
	Check("evade: the failure answered", static_cast<int>(evade.Save(&failing)) < 0);
	evade = saved;
}

void TestRadarEvents()
{
	CellStruct const savedCell = RadarEventClass::SavedCell;
	RadarEventClass::SavedCell = CellStruct{3, -2};
	Sink none;
	Check("radar events: none, true", RadarEventClass::SaveVector(&none));
	Check("radar events: the count 0, then the saved cell", none.Data == (Bytes{0, 0, 0, 0, 3, 0, 0xFE, 0xFF}));

	RadarEventClass * const event = new RadarEventClass(4, CellStruct{10, 20});
	event->RadarX = 11;
	event->RadarY = 12;
	event->Speed = 1.5f;
	event->RotationValue = 0.25f;
	event->RotationSpeed = 0.5f;
	event->ColorValue = 2.0f;
	event->ColorSpeed = -1.0f;
	event->DurationTimer = CDTimerClass{100, 0, 30};
	event->VisibilityTimer = CDTimerClass{-1, 0, 7};
	event->Rotating = true;
	event->Visible = false;
	Sink one;
	Check("radar events: one, true", RadarEventClass::SaveVector(&one) && one.Data.size() == 4 + 0x40 + 4);
	Bytes const & data = one.Data;
	float speed = 0.0f;
	float color = 0.0f;
	std::memcpy(&speed, data.data() + 4 + 0x0C, 4);
	std::memcpy(&color, data.data() + 4 + 0x1C, 4);
	Check("radar events: the event's fields at their offsets", Word(data, 0) == 1 && Word(data, 4) == 4
		&& Word(data, 8) == 11 && Word(data, 12) == 12 && speed == 1.5f && color == -1.0f
		&& Half(data, 4 + 0x20) == 10 && Half(data, 4 + 0x22) == 20 && Word(data, 4 + 0x24) == 100
		&& Word(data, 4 + 0x2C) == 30 && Word(data, 4 + 0x30) == 0xFFFFFFFFu && Word(data, 4 + 0x38) == 7
		&& data[4 + 0x3C] == 1 && data[4 + 0x3D] == 0 && data[4 + 0x3E] == 0);
	Sink broken;
	broken.Allowed = 1;
	Check("radar events: a failed event write, false", !RadarEventClass::SaveVector(&broken) && broken.Writes == 2);
	Sink lastFails;
	lastFails.Allowed = 2;
	Check("radar events: the cell's write failing, false", !RadarEventClass::SaveVector(&lastFails) && lastFails.Writes == 3);
	RadarEventClass::Array.RemoveItem(0); // no destructor takes it out
	delete event;
	RadarEventClass::SavedCell = savedCell;
}

void TestStorm()
{
	LightningStorm::Active = true;
	LightningStorm::StartTime = 100;
	LightningStorm::Duration = 200;
	LightningStorm::Deferment = 3;
	LightningStorm::TimeToEnd = false;
	NukeFlash::StartTime = 7;
	NukeFlash::Duration = 8;
	NukeFlash::Status = 2;
	PsyDom::Status = 4;
	PsyDom::Anim = nullptr;
	LightningStorm::Coords = CellStruct{5, 6};
	PsyDom::Coords = CellStruct{7, 8};
	static HouseClass owner;
	LightningStorm::Owner = &owner;
	PsyDom::Owner = nullptr;
	LightningStorm::CloudsPresent.AddItem(reinterpret_cast<AnimClass const *>(&owner));

	Sink sink;
	LightningStorm::Save(&sink);
	Bytes const & d = sink.Data;
	// 1 + 4 + 4 + 4 + 1, the nuke flash's 4 + 4 + 4, the dominator's 4 + 4,
	// two cells, two owners, then the three lists (one entry).
	Check("storm: 66 bytes in 18 writes", d.size() == 66 && sink.Writes == 18);
	Check("storm: Active, StartTime, Duration, Deferment, TimeToEnd", d[0] == 1 && Word(d, 1) == 100
		&& Word(d, 5) == 200 && Word(d, 9) == 3 && d[13] == 0);
	Check("storm: the nuke flash and the dominator", Word(d, 14) == 7 && Word(d, 18) == 8 && Word(d, 22) == 2
		&& Word(d, 26) == 4 && Word(d, 30) == 0);
	Check("storm: the cells, then the owners", Half(d, 34) == 5 && Half(d, 36) == 6 && Half(d, 38) == 7
		&& Half(d, 40) == 8 && Word(d, 42) == TriggerImage::IdOf(&owner) && Word(d, 46) == 0);
	Check("storm: the clouds forming, present (one), the bolts", Word(d, 50) == 0 && Word(d, 54) == 1
		&& Word(d, 58) == TriggerImage::IdOf(&owner) && Word(d, 62) == 0);

	Sink stopped;
	stopped.Allowed = 3;
	LightningStorm::Save(&stopped);
	Check("storm: the first failure ends it", stopped.Writes == 4 && stopped.Data.size() == 9);

	LightningStorm::CloudsPresent.Clear();
	LightningStorm::Active = false;
	LightningStorm::StartTime = -1;
	LightningStorm::Duration = -1;
	LightningStorm::Deferment = 0;
	NukeFlash::StartTime = -1;
	NukeFlash::Duration = -1;
	NukeFlash::Status = 0;
	PsyDom::Status = 0;
	LightningStorm::Owner = nullptr;
}

void TestColor()
{
	Sink sink;
	ColorStruct const color{1, 2, 3};
	Check("colour: three bytes", Save_Color(&sink, color) == 0 && sink.Data == (Bytes{1, 2, 3}));

	std::vector<unsigned char> bytes{9, 8, 7, 6};
	int live = 0;
	int commits = 0;
	auto * const stream = new W15uStorage::MemoryStream(bytes, live, commits);
	ColorStruct read{0, 0, 0};
	Check("colour: read back", Load_Color(stream, read) == 0 && read.R == 9 && read.G == 8 && read.B == 7);
	ColorStruct shorter{0x11, 0x22, 0x33};
	Check("colour: a short read keeps the rest", Load_Color(stream, shorter) == 0 && shorter.R == 6 && shorter.G == 0x22
		&& shorter.B == 0x33);
	stream->Release();
}

void TestScenario(ScenarioClass & scenario)
{
	scenario.SpecialFlags = 0x1234;
	scenario.UniqueID = 77;
	scenario.Difficulty1 = 2;
	scenario.Waypoints[0] = CellStruct{10, 20};
	scenario.Waypoints[701] = CellStruct{-1, 300};
	scenario.StartX = 1;
	scenario.Height = 90;
	scenario.StartingPoints[7] = Point2D{40, 50};
	scenario.HouseIndices[15] = 3;
	scenario.TeamsPresent = true;
	scenario.MissionTimer = CDTimerClass{5, 0, 600};
	std::strcpy(scenario.MissionTimerText, "TXT_TIMER");
	scenario.TechLevel = 6;
	scenario.Theater = 2;
	std::strcpy(scenario.FileName, "ALL06.MAP");
	scenario.CarryOverMoney = 0.25;
	std::strcpy(scenario.GlobalVariables[1].Name, "Tanya");
	scenario.GlobalVariables[1].Value = true;
	scenario.LocalVariables[99].Value = true;
	scenario.PlayerSideIndex = 1;
	scenario.CampaignIndex = 3;
	scenario.AmbientCurrent = 50;
	scenario.DominatorLighting.Level = 9;
	scenario.DominatorAmbientChangeRate = 4;
	scenario.Stage = 5;
	scenario.UserInputLocked = true;
	scenario.AllowableUnitMaximums.AddItem(5);
	scenario.AllowableUnitMaximums.AddItem(7);
	scenario.DropshipUnitCounts.AddItem(9);

	// A running elapsed timer: 100 ticks gathered, started 50 ticks ago.
	int const now = static_cast<int>(SystemTimer::GetTime());
	scenario.ElapsedTimer = CDTimerClass{now - 50, 0, 100};
	Sink sink;
	scenario.Save(&sink);
	Bytes const & d = sink.Data;
	Check("scenario: the image, then the lists (0; 2: 5, 7; 1: 9)", d.size() == 0x3740u + 4 + 12 + 8
		&& sink.Writes == 1 + 1 + 3 + 2);
	Check("scenario: the timer stopped in the image, the ticks gathered", Word(d, 0x614) == 0xFFFFFFFFu
		&& Word(d, 0x61C) >= 150 && Word(d, 0x61C) < 150 + 60);
	Check("scenario: the timer running again", scenario.ElapsedTimer.StartTime != -1
		&& scenario.ElapsedTimer.TimeLeft == static_cast<int>(Word(d, 0x61C)));
	Check("scenario: flags, id, the generator", Word(d, 0) == 0x1234 && Word(d, 0x214) == 77
		&& Word(d, 0x224) == scenario.Random.Table[0] && Word(d, 0x224 + 4 * 249) == scenario.Random.Table[249]
		&& Word(d, 0x60C) == 2);
	Check("scenario: waypoints from +0x632", Half(d, 0x632) == 10 && Half(d, 0x634) == 20
		&& Half(d, 0x632 + 4 * 701) == 0xFFFF && Half(d, 0x634 + 4 * 701) == 300);
	Check("scenario: the header and starting points", Word(d, 0x112C) == 1 && Word(d, 0x1138) == 90
		&& Word(d, 0x1140 + 56) == 40 && Word(d, 0x1144 + 56) == 50 && Word(d, 0x11BC) == 3 && d[0x11E0] == 1);
	Check("scenario: the mission timer and its label", Word(d, 0x11E8) == 5 && Word(d, 0x11F0) == 600
		&& std::memcmp(d.data() + 0x11F8, "TXT_TIMER", 10) == 0);
	double money = 0.0;
	std::memcpy(&money, d.data() + 0x1C78, 8);
	Check("scenario: mission number, theater, file name, carry-over", Word(d, 0x1254) == 6 && Word(d, 0x1258) == 2
		&& std::memcmp(d.data() + 0x125C, "ALL06.MAP", 10) == 0 && money == 0.25);
	Check("scenario: variables, 0x29 bytes each", std::memcmp(d.data() + 0x1C88 + 0x29, "Tanya", 6) == 0
		&& d[0x1C88 + 0x29 + 0x28] == 1 && d[0x1C88 + 0x28] == 0 && d[0x248A + 99 * 0x29 + 0x28] == 1);
	Check("scenario: side, campaign, light, stage, input", Word(d, 0x34B8) == 1 && Word(d, 0x34CC) == 3
		&& Word(d, 0x352C) == 50 && Word(d, 0x3580 + 0x10) == 9 && Word(d, 0x3594) == 4 && Half(d, 0x35A0) == 5
		&& d[0x35A2] == 1);
	Check("scenario: the lists' bytes stay zero in the image", Word(d, 0x34D4) == 0 && Word(d, 0x34F0 + 0x10) == 0);
	Check("scenario: the lists after it", Word(d, 0x3740) == 0 && Word(d, 0x3744) == 2 && Word(d, 0x3748) == 5
		&& Word(d, 0x374C) == 7 && Word(d, 0x3750) == 1 && Word(d, 0x3754) == 9);

	// A stopped timer stays stopped.
	scenario.ElapsedTimer = CDTimerClass{-1, 0, 40};
	Sink stopped;
	scenario.Save(&stopped);
	Check("scenario: a stopped timer as it is", Word(stopped.Data, 0x61C) == 40 && scenario.ElapsedTimer.StartTime == -1);
}

void TestRules(RulesClass & rules)
{
	rules.DetailMinFrameRateNormal = 15;
	rules.TunnelSpeed = 6.0;
	rules.FreeMCV = true;
	rules.CliffBackImpassability = -2;
	rules.ColorAdd[15] = ColorStruct{7, 8, 9};
	rules.Difficulties[2].BuildDelay = 0.03;
	rules.Difficulties[2].ContentScan = true;
	rules.V3Rocket.Damage = 300;
	rules.LocalRadarColor = ColorStruct{255, 255, 255};
	rules.AIIonCannonConYardValue.AddItem(11);
	rules.AIIonCannonConYardValue.AddItem(22);
	rules.WeatherConBolts.AddItem(reinterpret_cast<AnimTypeClass *>(&rules));

	Sink sink;
	rules.Save(&sink);
	Bytes const & d = sink.Data;
	std::size_t const lists = 0x18C0;
	// The image, 106 counts, three entries, 16 colours.
	Check("rules: the image, the lists, the colours", d.size() == lists + 106 * 4 + 3 * 4 + 16 * 3
		&& sink.Writes == 1 + 106 + 3 + 16);
	double tunnel = 0.0;
	double delay = 0.0;
	std::memcpy(&tunnel, d.data() + 0x20, 8);
	std::memcpy(&delay, d.data() + 0x1538 + 0xA0 + 0x40, 8);
	Check("rules: fields at their offsets", Word(d, 0) == 15 && tunnel == 6.0 && d[0x40] == 1 && d[0x664] == 0xFE
		&& delay == 0.03 && d[0x1538 + 0xA0 + 0x4A] == 1 && Word(d, 0x4B0 + 0x20) == 300 && d[0x1860] == 255
		&& d[0x1874 + 45] == 7);
	Check("rules: the lists stay zero in the image", Word(d, 0x1194 + 0x10) == 0);
	Check("rules: AIIonCannonConYardValue first after the image", Word(d, lists) == 2 && Word(d, lists + 4) == 11
		&& Word(d, lists + 8) == 22 && Word(d, lists + 12) == 0);
	// WeatherConBolts is the last list: its count and entry before the colours.
	std::size_t const colours = d.size() - 48;
	Check("rules: WeatherConBolts last, then ColorAdd", Word(d, colours - 8) == 1
		&& Word(d, colours - 4) == TriggerImage::IdOf(&rules) && d[colours + 45] == 7 && d[colours + 46] == 8
		&& d[colours + 47] == 9);

	// No write's answer is looked at.
	Sink failing;
	failing.Allowed = 0;
	rules.Save(&failing);
	Check("rules: every write tried", failing.Writes == 1 + 106 + 3 + 16);
	rules.AIIonCannonConYardValue.Clear();
	rules.WeatherConBolts.Clear();
}

// The globals writer's bytes for the state TestGlobals sets.
std::size_t const GlobalsSize = 4 + 4 + 4 + 4 + 0x1B0 + 62 + 4 + 4 + 0x4C + 0x4C + 0x98 + 0x13 + 0x400 + 4;

void TestGlobals(HouseClass & player)
{
	HouseClass::CurrentPlayer = &player;
	Unsorted::CurrentFrame = 1234;
	GroundType::Data const savedGround = GroundType::Array[1];
	GroundType::Array[1].Cost[2] = 0.5f;
	GroundType::Array[1].Buildable = true;
	MissionControlClass const savedControl = MissionControlClass::Array[3];
	MissionControlClass::Array[3].ArrayIndex = 3;
	MissionControlClass::Array[3].Recruitable = true;
	MissionControlClass::Array[3].AARate = 2.5;
	ScenarioClass::InputUnlockFrame = 99;

	Sink sink;
	Check("globals: answered 0", Game::Save_Globals(&sink) == 0);
	Bytes const & d = sink.Data;
	Check("globals: the bytes", d.size() == GlobalsSize);
	Check("globals: particle system, player, frame, selection", Word(d, 0) == 0
		&& Word(d, 4) == TriggerImage::IdOf(&player) && Word(d, 8) == 1234 && Word(d, 12) == 0);
	float cost = 0.0f;
	std::memcpy(&cost, d.data() + 16 + 0x24 + 8, 4);
	Check("globals: the ground types", cost == 0.5f && d[16 + 0x24 + 0x20] == 1 && d[16 + 0x24 + 0x21] == 0);
	std::size_t const storm = 16 + 0x1B0;
	std::size_t const tags = storm + 62;
	Check("globals: the storm, then the two tag lists", d[storm] == 0 && Word(d, tags) == 0 && Word(d, tags + 4) == 0);
	std::size_t const powerups = tags + 8;
	Check("globals: the power-up tables", std::memcmp(d.data() + powerups, Powerups::Weights, 0x4C) == 0
		&& std::memcmp(d.data() + powerups + 0x4C, Powerups::Anims, 0x4C) == 0
		&& std::memcmp(d.data() + powerups + 0x98, Powerups::Arguments, 0x98) == 0
		&& std::memcmp(d.data() + powerups + 0x130, Powerups::Naval, 0x13) == 0);
	std::size_t const controls = powerups + 0x143;
	double rate = 0.0;
	std::memcpy(&rate, d.data() + controls + 0x60 + 0x18, 8);
	Check("globals: the mission controls, 0x20 bytes each", Word(d, controls + 0x60) == 3 && d[controls + 0x66] == 1
		&& d[controls + 0x6A] == 0 && rate == 2.5);
	Check("globals: the unlock frame last", Word(d, controls + 0x400) == 99);

	// Each write checked: the fifth (the ground types) failing stops it.
	Sink stopped;
	stopped.Allowed = 4;
	Check("globals: a failure answered", static_cast<int>(Game::Save_Globals(&stopped)) < 0 && stopped.Writes == 5);
	Sink last;
	last.Allowed = static_cast<int>(sink.Writes) - 1;
	Check("globals: the last write's failure answered", static_cast<int>(Game::Save_Globals(&last)) < 0);

	GroundType::Array[1] = savedGround;
	MissionControlClass::Array[3] = savedControl;
	ScenarioClass::InputUnlockFrame = 0;
}

// What the given writer puts out on its own.
template<class F>
Bytes Scratch(F writer)
{
	Sink sink;
	writer(&sink);
	return sink.Data;
}

// The object writer's bytes for the world main sets up (one house type, no
// other object), each part in the executable's order.
Bytes ExpectedObjects(ScenarioClass & scenario, RulesClass & rules, HouseTypeClass * country, bool skirmish)
{
	Bytes bytes;
	Append(bytes, Scratch([&](IStream * s) { scenario.Save(s); }));
	Append(bytes, Scratch([&](IStream * s) { EvadeClass::Instance.Save(s); }));
	Append(bytes, Scratch([&](IStream * s) { rules.Save(s); }));
	Put(bytes, 0);                                  // animation types
	Append(bytes, W19gMap::Saved());               // the map object (0x5BE6D0)
	Put(bytes, 0);                                  // tubes
	Append(bytes, Scratch([&](IStream * s) { Game::Save_Globals(s); }));
	Put(bytes, 0);                                  // the logic layer
	Append(bytes, Scratch([&](IStream * s) { Platform_OleSaveToStream(TacticalClass::Instance, s); }));
	Put(bytes, 1);                                  // the house types: one
	Append(bytes, Scratch([&](IStream * s) { Platform_OleSaveToStream(country, s); }));
	for (int i = 0; i < 22; ++i) {
		Put(bytes, 0);                              // houses .. events
	}
	for (int i = 0; i < 21 + 2 + 5; ++i) {
		Put(bytes, 0);                              // factories .. superweapons, the two lists, terrain types .. waves
	}
	Append(bytes, Scratch([](IStream * s) { VeinholeMonsterClass::SaveVector(s); }));
	Append(bytes, Scratch([](IStream * s) { RadarEventClass::SaveVector(s); }));
	for (int i = 0; i < 7; ++i) {
		Put(bytes, 0);                              // capture managers .. slave managers
	}
	Append(bytes, Scratch([](IStream * s) { AircraftTrackerClass::Instance.Save(s); }));
	Append(bytes, Scratch([](IStream * s) { Kamikaze::Instance.Save(s); }));
	Append(bytes, Scratch([](IStream * s) { BombListClass::Instance.Save(s); }));
	Put(bytes, 0);                                  // bombs
	Put(bytes, 0);                                  // radiation sites
	if (skirmish) {
		Append(bytes, Scratch([](IStream * s) { SessionClass::Instance.Config.Save(s); })); // the game options
	}
	Append(bytes, Scratch([](IStream * s) { VocClass::SaveTracked(s); }));
	Append(bytes, Scratch([](IStream * s) { VoxClass::Save(s); }));
	Append(bytes, Scratch([](IStream * s) { ThemeClass::Instance.Save(s); }));
	return bytes;
}

// The CONTENTS stream unpacked: 8-byte headers (the packed size, 0x10000),
// each block's LZO bytes.
bool Unpack(Bytes const & packed, Bytes & out)
{
	std::size_t at = 0;
	std::vector<unsigned char> block(0x10000);
	while (at < packed.size()) {
		if (packed.size() - at < 8) {
			return false;
		}
		unsigned const size = Word(packed, at);
		if (Word(packed, at + 4) != 0x10000 || packed.size() - at - 8 < size) {
			return false;
		}
		unsigned length = 0x10000;
		if (LZO::lzo1x_decompress(packed.data() + at + 8, size, block.data(), &length, nullptr) != 0) {
			return false;
		}
		out.insert(out.end(), block.begin(), block.begin() + length);
		at += 8 + size;
	}
	return true;
}

MemoryStorage * Made = nullptr;
std::u16string MadeName;
unsigned long MadeMode = 0;

long MakeStorage(WideChar const * name, unsigned long mode, Platform::Storage ** out)
{
	MadeName = name;
	MadeMode = mode;
	Made = new MemoryStorage;
	Made->References = 1;
	*out = Made;
	return 0;
}

void FixedTime(unsigned * time)
{
	time[0] = 0x89ABCDEFu;
	time[1] = 0x01D2E3F4u;
}

// A mouse that only counts (the save dialog hides and shows it).
class QuietMouse final : public WWMouseClass
{
public:
	void HideCursor() override { --RefCount; }
	void ShowCursor() override { ++RefCount; }
};

void TestSaveGame(ScenarioClass & scenario, RulesClass & rules, HouseTypeClass * country)
{
	Platform::StgCreateDocfileHandler = &MakeStorage;
	Platform::FileTimeNowHandler = &FixedTime;
	Platform_RegisterComClass(ClassIds::CStream, TClassFactory<CStreamClass>::Create_Instance);
	SessionClass::Instance.GameMode = 0;
	int const objects = LocomotionClass::LocomotorCount;

	Bytes const expected = ExpectedObjects(scenario, rules, country, false);
	LoadOptionsClass dialog;
	WideChar const description[] = u"Lost in Paris";
	bool const saved = dialog.SaveMission("SAVE0001.SAV", description);
	Check("save game: true", saved);
	Check("save game: the file made by its wide name, mode 0x1012", MadeName == u"SAVE0001.SAV" && MadeMode == 0x1012);
	if (Made == nullptr) {
		return;
	}
	MemoryStorage & storage = *Made;
	Check("save game: CONTENTS made, mode 0x1012", storage.Has(u"CONTENTS") && !storage.Modes.empty()
		&& storage.Modes.back() == 0x1012);
	Check("save game: the file committed once", storage.StorageCommits == 1 && storage.LastCommitFlags == 0);
	Check("save game: everything let go", storage.References == 0 && storage.LiveStreams == 0
		&& LocomotionClass::LocomotorCount == objects);

	SavegameInformation info;
	Check("save game: the summary read back", info.Read(&storage) >= 0);
	unsigned time[2] = {};
	info.GetStartTime(time);
	unsigned played[2] = {};
	info.GetPlayTime(played);
	unsigned last[2] = {};
	info.GetLastSaveTime(last);
	Check("save game: the summary", info.GetInternalVersion() == 0x2B898 && info.GetVersion() == 1
		&& std::u16string(info.GetScenarioDescription()) == u"Lost in Paris"
		&& std::u16string(info.GetPlayerHouse()) == u"United States" && info.GetCampaign() == 3
		&& info.GetScenarioNumber() == 6 && std::strcmp(info.GetExecutableName(), "SUN.EXE") == 0
		&& info.GetGameType() == 0);
	Check("save game: the three times now", time[0] == 0x89ABCDEFu && time[1] == 0x01D2E3F4u && played[0] == time[0]
		&& last[1] == time[1]);

	Bytes objectsWritten;
	Check("save game: CONTENTS unpacks", Unpack(storage.Bytes(u"CONTENTS"), objectsWritten));
	// The elapsed timer's ticks differ by the time between the two saves.
	Bytes comparable = objectsWritten;
	Bytes wanted = expected;
	if (comparable.size() > 0x620 && wanted.size() > 0x620) {
		std::memset(comparable.data() + 0x61C, 0, 4);
		std::memset(wanted.data() + 0x61C, 0, 4);
	}
	Check("save game: the objects in order", comparable == wanted);
	delete Made;
	Made = nullptr;

	// Skirmish: the options too (the size 0x12C and the session's options);
	// a failing options write fails the object writer.
	SessionClass::Instance.GameMode = 5;
	SessionClass::Instance.Config.Money = 10000;
	SessionClass::Instance.Config.MapDescription[0] = u'M';
	Bytes const skirmish = ExpectedObjects(scenario, rules, country, true);
	Check("save game, skirmish: true", dialog.SaveMission("SAVE0002.SAV", description));
	Bytes const options = Scratch([](IStream * s) { SessionClass::Instance.Config.Save(s); });
	Check("save game, skirmish: the session's options", options.size() == 4 + 0x12C && Word(options, 0) == 0x12C
		&& Word(options, 4 + 0x0C) == 10000 && Half(options, 4 + 0xD2) == u'M');
	if (Made != nullptr) {
		Bytes written;
		Unpack(Made->Bytes(u"CONTENTS"), written);
		if (written.size() > 0x620 && skirmish.size() > 0x620) {
			Bytes wantedSkirmish = skirmish;
			std::memset(written.data() + 0x61C, 0, 4);
			std::memset(wantedSkirmish.data() + 0x61C, 0, 4);
			Check("save game, skirmish: the options before the sound", written == wantedSkirmish);
		}
		Check("save game, skirmish: the summary's game type", [&] {
			SavegameInformation skirmishInfo;
			return skirmishInfo.Read(Made) >= 0 && skirmishInfo.GetGameType() == 5;
		}());
		delete Made;
		Made = nullptr;
	}
	// The options' second write failing: the object writer stops there
	// (the sound, speech and theme state not written).
	Sink all;
	Check("object writer, skirmish: true", Game::Save_All(&all));
	Sink tail;
	VocClass::SaveTracked(&tail);
	VoxClass::Save(&tail);
	ThemeClass::Instance.Save(&tail);
	Sink failing;
	failing.Allowed = all.Writes - tail.Writes - 1;
	Check("object writer, skirmish: the options failing, false", !Game::Save_All(&failing));
	Check("object writer, skirmish: stopped at the options", failing.Writes == all.Writes - tail.Writes);
	SessionClass::Instance.Config = GameOptionsType{};
	SessionClass::Instance.GameMode = 0;

	// The file's commit failing: false, everything let go.
	Platform::StgCreateDocfileHandler = [](WideChar const * name, unsigned long mode, Platform::Storage ** out) -> long {
		long const result = MakeStorage(name, mode, out);
		Made->CommitAnswer = static_cast<long>(static_cast<int>(0x80030070u)); // STG_E_MEDIUMFULL
		return result;
	};
	Check("save game: the commit failing, false", !dialog.SaveMission("SAVE0004.SAV", description));
	Check("save game: the commit failing, let go", Made != nullptr && Made->References == 0 && Made->LiveStreams == 0);
	delete Made;
	Made = nullptr;

	// CONTENTS not made: false, the file let go, no save stream made.
	Platform::StgCreateDocfileHandler = [](WideChar const * name, unsigned long mode, Platform::Storage ** out) -> long {
		long const result = MakeStorage(name, mode, out);
		Made->CreateFailures[u"CONTENTS"] = static_cast<long>(static_cast<int>(0x80030050u)); // STG_E_FILEALREADYEXISTS
		return result;
	};
	Check("save game: CONTENTS failing, false", !dialog.SaveMission("SAVE0005.SAV", description));
	Check("save game: CONTENTS failing, let go", Made != nullptr && Made->References == 0 && Made->StorageCommits == 0
		&& LocomotionClass::LocomotorCount == objects);
	delete Made;
	Made = nullptr;

	// The save stream's class not registered: no link, false, let go.
	Platform::StgCreateDocfileHandler = &MakeStorage;
	Platform_ClearComClasses();
	if constexpr (Fixes::Enabled) {
		Check("save game: no save stream, false", !dialog.SaveMission("SAVE0006.SAV", description));
		Check("save game: no save stream, let go", Made != nullptr && Made->References == 0 && Made->LiveStreams == 0
			&& Made->StorageCommits == 0 && Made->Bytes(u"CONTENTS").empty());
	} else {
		// FIX SaveGameComError: the executable raises the COM error
		// (E_POINTER) and lets nothing go.
		bool raised = false;
		try {
			dialog.SaveMission("SAVE0006.SAV", description);
		} catch (ComSupport::ComError const & error) {
			raised = error.Result == ComSupport::PointerError;
		}
		Check("save game: no save stream, the COM error", raised && Made != nullptr
			&& Made->Bytes(u"CONTENTS").empty());
	}
	delete Made;
	Made = nullptr;

	// The object writer failing (the map's answer is dropped, so the
	// animation types' count write is the first it checks): see
	// TestObjectWriterFailing.
	Platform::StgCreateDocfileHandler = nullptr;
	Platform::FileTimeNowHandler = nullptr;
}

void TestObjectWriterFailing()
{
	// Every write failing: the scenario (an image, three counts, three
	// entries), the carry-over, the rules (an image, 106 counts, 16
	// colours) go on regardless; the animation types' count is the first
	// write whose failure counts.
	Sink sink;
	sink.Allowed = 0;
	Check("object writer: every write failing, false", !Game::Save_All(&sink));
	Check("object writer: stopped at the animation types' count", sink.Writes == 7 + 1 + 123 + 1);
	// The map's writer failing at its first write (the display layers'
	// first) is dropped: nothing more of the map, the tubes' count after
	// it, the rest as without the failure.
	Bytes const map = W19gMap::Saved();
	Sink fine;
	Check("object writer: fine", Game::Save_All(&fine));
	Sink failing;
	failing.FailOnly = 7 + 1 + 123 + 1 + 1;
	Check("object writer: the map's failure dropped", Game::Save_All(&failing)
		&& !map.empty() && failing.Data.size() == fine.Data.size() - map.size());
}

void TestComPointers()
{
	// A COM object that counts its releases and answers a fixed QI.
	struct Counted final : ILinkStream
	{
		long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & id, void ** out) override
		{
			Asked = id;
			*out = Answer;
			return Result;
		}
		unsigned long OPENYR_SYSTEM_CALL AddRef() override { return ++References; }
		unsigned long OPENYR_SYSTEM_CALL Release() override
		{
			++Releases;
			return --References;
		}
		long OPENYR_SYSTEM_CALL Link_Stream(Platform::StorageUnknown *) override { return 0; }
		long OPENYR_SYSTEM_CALL Unlink_Stream(Platform::StorageStream **) override { return 0; }
		ClassID Asked{};
		void * Answer = nullptr;
		long Result = 0;
		long References = 1;
		int Releases = 0;
	};
	Counted link;
	Game::Release_Link(static_cast<ILinkStream *>(&link));
	Check("release: one release", link.Releases == 1);
	ILinkStream * none = nullptr;
	Game::Release_Link(none);
	Platform::Storage * noStorage = nullptr;
	Game::Release_Storage(noStorage);
	MemoryStorage storage;
	storage.References = 1;
	Platform::Storage * held = &storage;
	Game::Release_Storage(held);
	Check("release: the storage's, the pointer kept", storage.References == 0 && held == &storage);

	std::vector<unsigned char> bytes;
	int live = 0;
	int commits = 0;
	auto * const old = new W15uStorage::MemoryStream(bytes, live, commits);
	auto * const fresh = new W15uStorage::MemoryStream(bytes, live, commits);
	Platform::StorageStream * stream = old;

	link.Answer = static_cast<Platform::StorageStream *>(fresh);
	link.Result = 0;
	ILinkStream * from = &link;
	Check("query: answered", Game::Query_Stream(stream, from) == 0 && stream == fresh && live == 1
		&& Platform_SameId(link.Asked, Platform::StreamId));

	link.Answer = nullptr;
	link.Result = static_cast<long>(static_cast<int>(0x80004002u));
	Check("query: a failure releases and clears", Game::Query_Stream(stream, from) == link.Result && stream == nullptr
		&& live == 0);

	auto * const third = new W15uStorage::MemoryStream(bytes, live, commits);
	stream = third;
	ILinkStream * nothing = nullptr;
	Check("query: no source, E_NOINTERFACE, released", static_cast<unsigned>(Game::Query_Stream(stream, nothing))
		== 0x80004002u && stream == nullptr && live == 0);
}

} // namespace

int main()
{
	RulesToTheEnd();
	VocClass::TrackedList.InitHead(); // the game's startup makes the list empty
	RulesClass & rules = *RulesClass::Instance;
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	InputManagerClass::Instance = nullptr;
	static QuietMouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;

	TestVectorWriter();
	TestEvade();
	TestRadarEvents();
	TestStorm();
	TestColor();
	TestComPointers();
	TestScenario(scenario);
	TestRules(rules);

	static HouseClass player;
	TestGlobals(player);

	HouseTypeClass * const country = new HouseTypeClass("Americans");
	country->UIName = u"United States";
	player.Type = country;
	HouseClass::CurrentPlayer = &player;
	TacticalClass tactical;
	// A game being saved has its shared vein map (made with the map); the
	// veinhole monsters' writer hands it to the stream, which refuses a
	// null buffer.
	static unsigned char veinMap[16];
	unsigned char * const savedVeins = VeinholeMonsterClass::SharedVeinMap;
	VeinholeMonsterClass::SharedVeinMap = veinMap;
	{
		// The map as a game has it (W19gMap::Ready), without cells.
		W15aMap::NoCells cells;
		W19gMap::Ready map;
		TestSaveGame(scenario, rules, country);
		TestObjectWriterFailing();
	}

	VeinholeMonsterClass::SharedVeinMap = savedVeins;
	TacticalClass::Instance = nullptr;
	HouseClass::CurrentPlayer = nullptr;
	player.Type = nullptr;
	delete country;
	WWMouseClass::Instance = savedMouse;
	ScenarioClass::Instance = savedScenario;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
