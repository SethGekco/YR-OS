// The saved game's reader (wave 16b): ScenarioClass::LoadGame and the
// object reader under it, run end to end through LoadOptionsClass::LoadMission
// on a game LoadOptionsClass::SaveMission wrote into a storage in memory
// (tests/w15u_memstorage.h), and each reader on its own, checked by a round
// trip through its writer.
// VERIFIES 0x67E440
// VERIFIES 0x67E730
// VERIFIES 0x67F9C0
// VERIFIES 0x67C690
// VERIFIES 0x689470
// VERIFIES 0x683560
// VERIFIES 0x675210
// VERIFIES 0x664D20
// VERIFIES 0x539AE0
// VERIFIES 0x660840
// VERIFIES 0x660F10
// VERIFIES 0x69B560
// VERIFIES 0x69B5B0
// VERIFIES 0x67A600
// VERIFIES 0x67A740
// VERIFIES 0x67A820
// VERIFIES 0x67A8B0
// VERIFIES 0x67B370
// VERIFIES 0x67B480
// VERIFIES 0x68C200
// VERIFIES 0x68C260
//
// Expected values by hand from the disassembly: what each reader reads
// back is what its writer (converted in wave 16a) wrote, except where the
// reader changes it on purpose (the scenario's generator and pause timer,
// the options' ScenarioIndex). Pointers come back through the swizzle
// manager: the test announces the objects (Here_I_Am) as their own loads
// would. The unconverted callees of the object reader are pending seams
// whose handlers read what the writers' seams wrote; the surfaces, the
// window and the sidebar's layout go through tests/w15a_videostage.h.
#include "abstract/abstractclass.h"
#include "abstracttype/abstracttypeclass.h"
#include "aircraft/aircrafttrackerclass.h"
#include "audio/volumestruct.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "bomb/bomblistclass.h"
#include "display/displayclass.h"
#include "evade/evadeclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/abuffer.h"
#include "graphics/zbuffer.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "kamikaze/kamikaze.h"
#include "layer/logicclass.h"
#include "map/mapclass.h"
#include "mapseed/rmgcells.h"
#include "mission/missioncontrolclass.h"
#include "object/objectclass.h"
#include "planning/planningtokenclass.h"
#include "platform/com.h"
#include "platform/storage.h"
#include "radar/radareventclass.h"
#include "techno/technoclass.h"
#include "power/powerclass.h"
#include "rules/powerups.h"
#include "rules/rulesclass.h"
#include "runtime/classfactories.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "runtime/randomizer.h"
#include "saveload/classids.h"
#include "saveload/cstreamclass.h"
#include "saveload/gamesave.h"
#include "scenario/savegameinformation.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "super/chronoscreeneffect.h"
#include "super/lightningstorm.h"
#include "super/nukeflash.h"
#include "super/psydom.h"
#include "swizzle/swizzlemanagerclass.h"
#include "tactical/tacticalclass.h"
#include "terrain/veinholemonsterclass.h"
#include "text/stringtable.h"
#include "theater/theater.h"
#include "theme/themeclass.h"
#include "trigger/triggerimage.h"
#include "ui/progressscreenclass.h"
#include "ui/loadoptionsclass.h"

#include "w12a_typerules.h"
#include "w15a_cellmap.h"
#include "w15a_videostage.h"
#include "w15u_memstorage.h"
#include "w17u_closedseams.h"
#include "w18a_clearprobe.h"
#include "w19g_mapready.h"
#include "w19l_callbackprobe.h"
#include "w25f_mapbuffers.h"
#include "w19l_tileloader.h"
#include "w24l_passcipher.h"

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

long const E_FAIL_ = static_cast<long>(static_cast<int>(0x80004005u));

// A stream over bytes: writes are appended, reads take the next bytes (a
// short read answers S_FALSE); the reads after the first `ReadsAllowed`
// and the writes after the first `WritesAllowed` fail with E_FAIL.
struct Tape final : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		++Reads;
		if (Reads > ReadsAllowed) {
			return E_FAIL_;
		}
		std::size_t const left = Data.size() - At;
		std::size_t const taken = count < left ? count : left;
		std::memcpy(buffer, Data.data() + At, taken);
		At += taken;
		if (read != nullptr) {
			*read = static_cast<unsigned long>(taken);
		}
		return taken == count ? 0 : 1;
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		++Writes;
		if (Writes > WritesAllowed) {
			return E_FAIL_;
		}
		unsigned char const * const at = static_cast<unsigned char const *>(buffer);
		Data.insert(Data.end(), at, at + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	// Read again from the start, the counts cleared.
	void Rewind()
	{
		At = 0;
		Reads = 0;
	}
	Bytes Data;
	std::size_t At = 0;
	int Reads = 0;
	int Writes = 0;
	int ReadsAllowed = 1 << 30;
	int WritesAllowed = 1 << 30;
};

unsigned Word(Bytes const & bytes, std::size_t at)
{
	return TriggerImage::Get32(bytes.data(), static_cast<int>(at));
}

unsigned Half(Bytes const & bytes, std::size_t at)
{
	return TriggerImage::Get16(bytes.data(), static_cast<int>(at));
}

void Announce(void * object)
{
	SwizzleManagerClass::Instance.Here_I_Am(static_cast<long>(TriggerImage::IdOf(object)), object);
}

// Stand-ins the readers only hand on as addresses.
unsigned char Dummies[8][16];

template<class T>
T * Dummy(int index)
{
	return reinterpret_cast<T *>(Dummies[index]);
}

Bytes OptionsImage(GameOptionsType const & options)
{
	Bytes image(GameOptionsType::ImageSize);
	options.Pack_Image(image.data());
	return image;
}

void TestOptions()
{
	GameOptionsType options;
	options.MPModeIndex = 3;
	options.ScenarioIndex = 12;
	options.Bases = true;
	options.Money = 10000;
	options.Crates = true;
	options.BuildOffAlly = true;
	options.GameSpeed = 4;
	options.UnitCount = 10;
	options.AIPlayers = 2;
	options.AIDifficulty = 1;
	options.AISlots.Countries[1] = 5;
	options.AISlots.Allies[7] = -1;
	options.FogOfWar = true;
	options.MCVRedeploy = true;
	options.MapDescription[0] = u'A';
	options.MapDescription[44] = u'Z';

	Tape tape;
	Check("options save: true", options.Save(&tape));
	Bytes const & d = tape.Data;
	Check("options save: the size 0x12C, then 0x12C bytes in two writes", d.size() == 4 + 0x12C && Word(d, 0) == 0x12C
		&& tape.Writes == 2);
	Check("options save: the fields at their offsets", Word(d, 4) == 3 && Word(d, 8) == 12 && d[4 + 0x08] == 1
		&& Word(d, 4 + 0x0C) == 10000 && d[4 + 0x10] == 0 && d[4 + 0x11] == 1 && d[4 + 0x14] == 1
		&& Word(d, 4 + 0x18) == 4 && Word(d, 4 + 0x20) == 10 && Word(d, 4 + 0x24) == 2 && Word(d, 4 + 0x28) == 1
		&& Word(d, 4 + 0x2C + 0x20 + 4) == 5 && Word(d, 4 + 0x2C + 0x80 + 28) == 0xFFFFFFFFu && d[4 + 0xCF] == 1
		&& d[4 + 0xD0] == 1 && Half(d, 4 + 0xD2) == u'A' && Half(d, 4 + 0xD2 + 88) == u'Z');
	Check("options save: the padding zero", d[4 + 0x09] == 0 && d[4 + 0x0B] == 0 && d[4 + 0x15] == 0
		&& d[4 + 0x17] == 0 && d[4 + 0x1D] == 0 && d[4 + 0x1F] == 0);

	GameOptionsType back;
	Check("options load: true", back.Load(&tape));
	Bytes wanted = OptionsImage(options);
	TriggerImage::Put32(wanted.data(), 0x04, 0xFFFFFFFFu);
	Check("options load: everything back, ScenarioIndex -1", OptionsImage(back) == wanted && back.ScenarioIndex == -1
		&& back.Money == 10000 && back.MapDescription[44] == u'Z');

	Check("options: no stream, false", !options.Save(nullptr) && !back.Load(nullptr));
	Tape firstFails;
	firstFails.WritesAllowed = 0;
	Check("options save: the size's write failing, false, nothing more", !options.Save(&firstFails)
		&& firstFails.Writes == 1);
	Tape secondFails;
	secondFails.WritesAllowed = 1;
	Check("options save: the image's write failing, false", !options.Save(&secondFails) && secondFails.Writes == 2);

	// Another size: false, the object untouched.
	Tape other;
	other.Data = d;
	TriggerImage::Put32(other.Data.data(), 0, 0x12B);
	GameOptionsType kept;
	kept.Money = 55;
	kept.ScenarioIndex = 9;
	Check("options load: another size, false, untouched", !kept.Load(&other) && kept.Money == 55
		&& kept.ScenarioIndex == 9 && other.Reads == 1);
	// The size's read failing: false, untouched.
	tape.Rewind();
	tape.ReadsAllowed = 0;
	Check("options load: the size's read failing, false, untouched", !kept.Load(&tape) && kept.Money == 55
		&& kept.ScenarioIndex == 9);
	// The image's read failing: false, ScenarioIndex -1 all the same.
	tape.Rewind();
	tape.ReadsAllowed = 1;
	Check("options load: the image's read failing, false, ScenarioIndex -1", !kept.Load(&tape) && kept.Money == 55
		&& kept.ScenarioIndex == -1);
}

Bytes EventImage(RadarEventClass const & event)
{
	Bytes image(RadarEventClass::ImageSize);
	event.Pack_Image(image.data());
	return image;
}

void TestRadarEvents()
{
	CellStruct const savedCell = RadarEventClass::SavedCell;
	RadarEventClass * const first = new RadarEventClass(4, CellStruct{10, 20});
	first->Speed = 1.5f;
	first->DurationTimer = CDTimerClass{100, 0, 30};
	first->Visible = false;
	RadarEventClass * const second = new RadarEventClass(7, CellStruct{3, 4});
	second->ColorValue = 2.0f;
	second->Rotating = false;
	RadarEventClass::SavedCell = CellStruct{3, -2};
	Tape tape;
	RadarEventClass::SaveVector(&tape);
	Bytes const firstImage = EventImage(*first);
	Bytes const secondImage = EventImage(*second);

	// Another event joins and a null entry; the loader drops all three
	// (the events' memory freed) and makes the two saved ones again.
	new RadarEventClass(1, CellStruct{8, 8});
	RadarEventClass::Array.AddItem(nullptr);
	RadarEventClass::SavedCell = CellStruct{0, 0};
	RadarEventClass::LastEventIndex = 2;
	Check("radar events load: true", RadarEventClass::LoadVector(&tape));
	Check("radar events load: the two saved events, in order", RadarEventClass::Array.Count == 2
		&& EventImage(*RadarEventClass::Array.Items[0]) == firstImage
		&& EventImage(*RadarEventClass::Array.Items[1]) == secondImage);
	Check("radar events load: the saved cell", RadarEventClass::SavedCell.X == 3 && RadarEventClass::SavedCell.Y == -2);
	// Each made by the constructor at cell 0,0: the ring moved on twice.
	Check("radar events load: the constructor noted cell 0,0 twice", RadarEventClass::LastEventIndex == 4
		&& RadarEventClass::LastEventCells[4].X == 0 && RadarEventClass::LastEventCells[4].Y == 0
		&& RadarEventClass::LastEventCells[3].X == 0);

	// The count's read failing: the events dropped all the same, false.
	tape.Rewind();
	tape.ReadsAllowed = 0;
	Check("radar events load: the count failing, false, none left", !RadarEventClass::LoadVector(&tape)
		&& RadarEventClass::Array.Count == 0);
	// The second event's read failing: false, the first and the second
	// (as the constructor left it, then as read) in the list.
	tape.Rewind();
	tape.ReadsAllowed = 2;
	Check("radar events load: an event failing, false", !RadarEventClass::LoadVector(&tape)
		&& RadarEventClass::Array.Count == 2 && EventImage(*RadarEventClass::Array.Items[0]) == firstImage
		&& RadarEventClass::Array.Items[1]->Type == -1);
	// The saved cell's read failing: false.
	tape.Rewind();
	tape.ReadsAllowed = 3;
	RadarEventClass::SavedCell = CellStruct{1, 1};
	Check("radar events load: the cell failing, false, kept", !RadarEventClass::LoadVector(&tape)
		&& RadarEventClass::SavedCell.X == 1 && RadarEventClass::Array.Count == 2);

	for (int i = RadarEventClass::Array.Count - 1; i >= 0; --i) {
		RadarEventClass * const event = RadarEventClass::Array.Items[i];
		RadarEventClass::Array.RemoveItem(i);
		delete event;
	}
	RadarEventClass::SavedCell = savedCell;
}

void TestStorm()
{
	LightningStorm::Active = true;
	LightningStorm::StartTime = 100;
	LightningStorm::Duration = 200;
	LightningStorm::Deferment = 3;
	LightningStorm::TimeToEnd = true;
	NukeFlash::StartTime = 7;
	NukeFlash::Duration = 8;
	NukeFlash::Status = 2;
	PsyDom::Status = 4;
	PsyDom::Anim = Dummy<AnimClass>(0);
	LightningStorm::Coords = CellStruct{5, 6};
	PsyDom::Coords = CellStruct{7, -8};
	LightningStorm::Owner = Dummy<HouseClass>(1);
	PsyDom::Owner = nullptr;
	LightningStorm::CloudsPresent.AddItem(Dummy<AnimClass const>(2));
	LightningStorm::BoltsPresent.AddItem(Dummy<AnimClass const>(3));
	LightningStorm::BoltsPresent.AddItem(Dummy<AnimClass const>(4));
	Tape tape;
	LightningStorm::Save(&tape);

	// Everything changed; one cloud forming already (kept, the read one
	// appended; entry 0 is the one handed to the swizzle manager).
	LightningStorm::Active = false;
	LightningStorm::StartTime = -1;
	LightningStorm::Duration = -1;
	LightningStorm::Deferment = 0;
	LightningStorm::TimeToEnd = false;
	NukeFlash::StartTime = -1;
	NukeFlash::Duration = -1;
	NukeFlash::Status = 0;
	PsyDom::Status = 0;
	PsyDom::Anim = nullptr;
	LightningStorm::Coords = CellStruct{0, 0};
	PsyDom::Coords = CellStruct{0, 0};
	LightningStorm::Owner = nullptr;
	PsyDom::Owner = Dummy<HouseClass>(5);
	LightningStorm::CloudsPresent.Clear();
	LightningStorm::BoltsPresent.Clear();
	LightningStorm::CloudsManifesting.AddItem(Dummy<AnimClass const>(6));
	ChronoScreenEffect::Snapshot = Dummy<Surface>(7);

	long const answer = LightningStorm::Load(&tape);
	for (int i : {0, 1, 2, 3, 4}) {
		Announce(Dummies[i]);
	}
	// The forming cloud there was is asked for by its address (its id is
	// the address itself here).
	SwizzleManagerClass::Instance.Here_I_Am(static_cast<long>(reinterpret_cast<std::uintptr_t>(Dummies[6])), Dummies[6]);
	SwizzleManagerClass::Instance.Reset();
	Check("storm load: 0", answer == 0 && tape.At == tape.Data.size());
	Check("storm load: the values back", LightningStorm::Active && LightningStorm::StartTime == 100
		&& LightningStorm::Duration == 200 && LightningStorm::Deferment == 3 && LightningStorm::TimeToEnd
		&& NukeFlash::StartTime == 7 && NukeFlash::Duration == 8 && NukeFlash::Status == 2 && PsyDom::Status == 4
		&& LightningStorm::Coords.X == 5 && LightningStorm::Coords.Y == 6 && PsyDom::Coords.Y == -8);
	Check("storm load: the pointers swizzled", PsyDom::Anim == Dummy<AnimClass>(0)
		&& LightningStorm::Owner == Dummy<HouseClass>(1) && PsyDom::Owner == nullptr);
	Check("storm load: the lists appended to", LightningStorm::CloudsManifesting.Count == 1
		&& LightningStorm::CloudsManifesting.Items[0] == Dummy<AnimClass const>(6)
		&& LightningStorm::CloudsPresent.Count == 1 && LightningStorm::CloudsPresent.Items[0] == Dummy<AnimClass const>(2)
		&& LightningStorm::BoltsPresent.Count == 2 && LightningStorm::BoltsPresent.Items[1] == Dummy<AnimClass const>(4));
	Check("storm load: the chrono snapshot forgotten", ChronoScreenEffect::Snapshot == nullptr);

	// A list already holding an entry: the swizzles go to entries 0 to the
	// count read, so the entry appended is not handed over (quirk).
	LightningStorm::CloudsPresent.Clear();
	LightningStorm::BoltsPresent.Clear();
	LightningStorm::CloudsPresent.AddItem(Dummy<AnimClass const>(6));
	tape.Rewind();
	LightningStorm::Load(&tape);
	SwizzleManagerClass::Instance.Here_I_Am(static_cast<long>(reinterpret_cast<std::uintptr_t>(Dummies[6])), Dummies[6]);
	// Every object the load asks for announced (an id nobody announces
	// would fault in the executable's ResolvePointers).
	for (int i : {0, 1, 2, 3, 4}) {
		Announce(Dummies[i]);
	}
	SwizzleManagerClass::Instance.Reset();
	Check("storm load: the first entry swizzled, the appended one left as its id",
		LightningStorm::CloudsPresent.Count == 2 && LightningStorm::CloudsPresent.Items[0] == Dummy<AnimClass const>(6)
		&& TriggerImage::IdOf(LightningStorm::CloudsPresent.Items[1]) == TriggerImage::IdOf(Dummies[2]));

	// The first failure answers at once: the Deferment's read.
	tape.Rewind();
	tape.ReadsAllowed = 3;
	LightningStorm::Deferment = 99;
	ChronoScreenEffect::Snapshot = Dummy<Surface>(7);
	Check("storm load: a failure answered, the rest left", LightningStorm::Load(&tape) == E_FAIL_
		&& LightningStorm::Deferment == 99 && tape.Reads == 4 && ChronoScreenEffect::Snapshot == Dummy<Surface>(7));
	SwizzleManagerClass::Instance.Reset();

	ChronoScreenEffect::Snapshot = nullptr;
	LightningStorm::CloudsManifesting.Clear();
	LightningStorm::CloudsPresent.Clear();
	LightningStorm::BoltsPresent.Clear();
	LightningStorm::Active = false;
	LightningStorm::StartTime = -1;
	LightningStorm::Duration = -1;
	LightningStorm::Deferment = 0;
	LightningStorm::TimeToEnd = false;
	LightningStorm::Owner = nullptr;
	NukeFlash::StartTime = -1;
	NukeFlash::Duration = -1;
	NukeFlash::Status = 0;
	PsyDom::Status = 0;
	PsyDom::Anim = nullptr;
	PsyDom::Owner = nullptr;
}

void TestGlobals(HouseClass & player)
{
	Game::ScenarioParticleSystem = Dummy<AbstractClass>(0);
	HouseClass::CurrentPlayer = &player;
	Unsorted::CurrentFrame = 1234;
	ObjectClass::CurrentObjects.AddItem(Dummy<ObjectClass>(1));
	GroundType::Array[3].Cost[2] = 0.5f;
	GroundType::Array[3].Buildable = true;
	LogicClass::LogicTags.AddItem(Dummy<TagClass>(2));
	Powerups::Weights[2] = 77;
	Powerups::Anims[18] = -5;
	Powerups::Arguments[4] = 2.5;
	Powerups::Naval[1] = true;
	MissionControlClass & control = MissionControlClass::Array[7];
	control.ArrayIndex = 7;
	control.Recruitable = true;
	control.Rate = 0.5;
	control.AARate = 0.25;
	ScenarioClass::InputUnlockFrame = 4321;
	LightningStorm::Deferment = 6;
	Tape tape;
	Check("globals: written", Game::Save_Globals(&tape) == 0);

	Game::ScenarioParticleSystem = nullptr;
	HouseClass::CurrentPlayer = nullptr;
	Unsorted::CurrentFrame = 1;
	ObjectClass::CurrentObjects.Clear();
	ObjectClass::CurrentObjects.AddItem(Dummy<ObjectClass>(3)); // kept, and swizzled again
	GroundType::Array[3].Cost[2] = 1.0f;
	GroundType::Array[3].Buildable = false;
	LogicClass::LogicTags.Clear();
	Powerups::Weights[2] = 0;
	Powerups::Anims[18] = 0;
	Powerups::Arguments[4] = 0.0;
	Powerups::Naval[1] = false;
	control.Recruitable = false;
	control.Rate = 0.0;
	control.AARate = 0.0;
	ScenarioClass::InputUnlockFrame = 0;
	LightningStorm::Deferment = 0;

	long const answer = Game::Load_Globals(&tape);
	Announce(Dummies[0]);
	Announce(&player);
	Announce(Dummies[1]);
	Announce(Dummies[2]);
	SwizzleManagerClass::Instance.Here_I_Am(static_cast<long>(reinterpret_cast<std::uintptr_t>(Dummies[3])), Dummies[3]);
	SwizzleManagerClass::Instance.Reset();
	Check("globals load: 0, every byte read", answer == 0 && tape.At == tape.Data.size());
	Check("globals load: the two pointers", Game::ScenarioParticleSystem == Dummy<AbstractClass>(0)
		&& HouseClass::CurrentPlayer == &player);
	Check("globals load: the frame and the unlock frame", Unsorted::CurrentFrame == 1234
		&& ScenarioClass::InputUnlockFrame == 4321);
	Check("globals load: the selection appended to, every entry swizzled", ObjectClass::CurrentObjects.Count == 2
		&& ObjectClass::CurrentObjects.Items[0] == Dummy<ObjectClass>(3)
		&& ObjectClass::CurrentObjects.Items[1] == Dummy<ObjectClass>(1));
	Check("globals load: the tags", LogicClass::LogicTags.Count == 1 && LogicClass::LogicTags.Items[0] == Dummy<TagClass>(2)
		&& MapClass::MapTags.Count == 0);
	Check("globals load: the ground types", GroundType::Array[3].Cost[2] == 0.5f && GroundType::Array[3].Buildable);
	Check("globals load: the power-ups", Powerups::Weights[2] == 77 && Powerups::Anims[18] == -5
		&& Powerups::Arguments[4] == 2.5 && Powerups::Naval[1]);
	Check("globals load: the mission controls", control.ArrayIndex == 7 && control.Recruitable && control.Rate == 0.5
		&& control.AARate == 0.25);
	Check("globals load: the storm through its reader", LightningStorm::Deferment == 6);

	// The frame's read failing (the third read): its HRESULT, the frame
	// kept.
	tape.Rewind();
	tape.ReadsAllowed = 2;
	Unsorted::CurrentFrame = 5;
	Check("globals load: a failure answered", Game::Load_Globals(&tape) == E_FAIL_ && Unsorted::CurrentFrame == 5
		&& tape.Reads == 3);
	// The two pointers read before the failure announced (an id nobody
	// announces would fault in the executable's ResolvePointers).
	Announce(Dummies[0]);
	Announce(&player);
	SwizzleManagerClass::Instance.Reset();
	// The last read failing: its HRESULT.
	tape.Rewind();
	tape.ReadsAllowed = 1 << 30;
	tape.Data.resize(tape.Data.size() - 4);
	ObjectClass::CurrentObjects.Clear();
	LogicClass::LogicTags.Clear();
	Check("globals load: a short last read (S_FALSE) still 0", Game::Load_Globals(&tape) == 0);
	Announce(Dummies[0]);
	Announce(&player);
	Announce(Dummies[1]);
	Announce(Dummies[2]);
	SwizzleManagerClass::Instance.Reset();

	Game::ScenarioParticleSystem = nullptr;
	HouseClass::CurrentPlayer = nullptr;
	Unsorted::CurrentFrame = 0;
	ObjectClass::CurrentObjects.Clear();
	LogicClass::LogicTags.Clear();
	GroundType::Array[3] = GroundType::Data{};
	Powerups::Weights[2] = 0;
	Powerups::Anims[18] = 0;
	Powerups::Arguments[4] = 0.0;
	Powerups::Naval[1] = false;
	control = MissionControlClass();
	ScenarioClass::InputUnlockFrame = 0;
	LightningStorm::Deferment = 0;
	LightningStorm::CloudsManifesting.Clear();
	LightningStorm::CloudsPresent.Clear();
	LightningStorm::BoltsPresent.Clear();
}

// A game object for the vector reader: it answers its kind's id and reads
// one word in its Load.
ClassID const ProbeId{0x16B16B16u, 0x1234, 0x5678, {1, 2, 3, 4, 5, 6, 7, 8}};

struct Probe final : AbstractClass
{
	AbstractType WhatAmI() const override { return AbstractType::None; }
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override
	{
		*id = ProbeId;
		return 0;
	}
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override
	{
		unsigned char word[4] = {};
		long const result = stream->Read(word, 4, nullptr);
		Value = TriggerImage::Get32(word, 0);
		return result;
	}
	unsigned Value = 0;
	static inline std::vector<Probe *> Made;
	static inline bool AskedForUnknown = false;
};

long MakeProbe(ClassID const & interfaceId, void ** out)
{
	Probe::AskedForUnknown = Platform_SameId(interfaceId, Platform::UnknownId);
	Probe * const probe = new Probe;
	Probe::Made.push_back(probe);
	*out = static_cast<AbstractClass *>(probe);
	return 0;
}

void PutWord(Bytes & bytes, unsigned value)
{
	unsigned char word[4];
	TriggerImage::Put32(word, 0, value);
	bytes.insert(bytes.end(), word, word + 4);
}

void PutId(Bytes & bytes, ClassID const & id)
{
	PutWord(bytes, id.Data1);
	bytes.push_back(static_cast<unsigned char>(id.Data2));
	bytes.push_back(static_cast<unsigned char>(id.Data2 >> 8));
	bytes.push_back(static_cast<unsigned char>(id.Data3));
	bytes.push_back(static_cast<unsigned char>(id.Data3 >> 8));
	bytes.insert(bytes.end(), id.Data4, id.Data4 + 8);
}

void TestObjects()
{
	Platform_RegisterComClass(ProbeId, MakeProbe);
	Tape tape;
	PutWord(tape.Data, 2);
	PutId(tape.Data, ProbeId);
	PutWord(tape.Data, 0xAAAA);
	PutId(tape.Data, ProbeId);
	PutWord(tape.Data, 0xBBBB);
	Check("objects: 0", Game::Load_Objects(&tape) == 0);
	Check("objects: two made through the class, asked for IUnknown, each loaded", Probe::Made.size() == 2
		&& Probe::AskedForUnknown && Probe::Made[0]->Value == 0xAAAA && Probe::Made[1]->Value == 0xBBBB);
	// The second object's class id short: STG_E_READFAULT, the first made.
	tape.Rewind();
	tape.Data.resize(4 + 20 + 8);
	Check("objects: a short class id answered", static_cast<unsigned>(Game::Load_Objects(&tape)) == 0x8003001Eu
		&& Probe::Made.size() == 3);
	// No count: its read's failure.
	tape.Rewind();
	tape.ReadsAllowed = 0;
	Check("objects: the count failing", Game::Load_Objects(&tape) == E_FAIL_ && Probe::Made.size() == 3);
	// A class nobody registered: REGDB_E_CLASSNOTREG.
	Tape unknown;
	PutWord(unknown.Data, 1);
	PutId(unknown.Data, ClassID{1, 2, 3, {4, 5, 6, 7, 8, 9, 10, 11}});
	Check("objects: an unknown class answered", static_cast<unsigned>(Game::Load_Objects(&unknown)) == 0x80040154u);
	for (Probe * probe : Probe::Made) {
		delete probe;
	}
	Probe::Made.clear();
	Platform_ClearComClasses();
}

Bytes ScenarioImage(ScenarioClass const & scenario)
{
	Bytes image(ScenarioClass::ImageSize);
	scenario.Pack_Image(image.data());
	// The timers (+0x614 .. +0x62C) and the caption's pointer (+0x11F4)
	// are the loader's own.
	std::memset(image.data() + 0x614, 0, 0x18);
	std::memset(image.data() + 0x11F4, 0, 4);
	return image;
}

void TestScenario(ScenarioClass & scenario)
{
	scenario.Random = Randomizer(0); // what the loader makes it
	scenario.PlayerSideIndex = 1;
	scenario.Theater = 2;
	scenario.UserInputLocked = true;
	scenario.Waypoints[5] = CellStruct{7, 9};
	std::strcpy(scenario.GlobalVariables[3].Name, "Flag");
	scenario.GlobalVariables[3].Value = true;
	std::strcpy(scenario.MissionTimerText, "TXT_TIMER");
	scenario.ElapsedTimer.StartTime = -1;
	scenario.ElapsedTimer.TimeLeft = 500;
	scenario.AllowableUnits.AddItem(Dummy<TechnoTypeClass>(0));
	scenario.AllowableUnitMaximums.AddItem(4);
	scenario.DropshipUnitCounts.AddItem(2);
	scenario.DropshipUnitCounts.AddItem(3);
	Tape tape;
	scenario.Save(&tape);
	Bytes const before = ScenarioImage(scenario);

	scenario.PlayerSideIndex = 0;
	scenario.Theater = 0;
	scenario.UserInputLocked = false;
	scenario.Waypoints[5] = CellStruct{0, 0};
	scenario.GlobalVariables[3] = ScenarioVariable{};
	scenario.Random = Randomizer(77);
	scenario.AllowableUnits.Clear();
	scenario.AllowableUnits.AddItem(Dummy<TechnoTypeClass>(1));
	scenario.AllowableUnitMaximums.Clear();
	scenario.DropshipUnitCounts.Clear();
	scenario.ElapsedTimer.StartTime = 3; // running: folded before the read
	scenario.MissionTimerTextCSF = nullptr;

	scenario.Load(&tape);
	Announce(Dummies[0]);
	SwizzleManagerClass::Instance.Reset();
	Check("scenario load: every byte read", tape.At == tape.Data.size());
	Check("scenario load: the image back (the generator made again with seed 0)", ScenarioImage(scenario) == before);
	Check("scenario load: the fields", scenario.PlayerSideIndex == 1 && scenario.Theater == 2
		&& scenario.UserInputLocked && scenario.Waypoints[5].X == 7 && scenario.GlobalVariables[3].Value
		&& std::strcmp(scenario.GlobalVariables[3].Name, "Flag") == 0);
	Check("scenario load: the lists made again and read", scenario.AllowableUnits.Count == 1
		&& scenario.AllowableUnits.Items[0] == Dummy<TechnoTypeClass>(0) && scenario.AllowableUnitMaximums.Count == 1
		&& scenario.AllowableUnitMaximums.Items[0] == 4 && scenario.DropshipUnitCounts.Count == 2
		&& scenario.DropshipUnitCounts.Items[1] == 3 && scenario.AllowableUnits.CapacityIncrement == 10);
	Check("scenario load: the elapsed timer started again, its ticks as saved",
		scenario.ElapsedTimer.StartTime != -1 && scenario.ElapsedTimer.TimeLeft == 500);
	Check("scenario load: the pause timer started now with nothing left", scenario.PauseTimer.TimeLeft == 0);
	Check("scenario load: the caption looked up", scenario.MissionTimerTextCSF != nullptr);

	scenario.AllowableUnits.Clear();
	scenario.AllowableUnitMaximums.Clear();
	scenario.DropshipUnitCounts.Clear();
	scenario.GlobalVariables[3] = ScenarioVariable{};
	scenario.Waypoints[5] = CellStruct{0, 0};
	scenario.MissionTimerText[0] = '\0';
	scenario.MissionTimerTextCSF = nullptr;
	scenario.UserInputLocked = false;
	scenario.PlayerSideIndex = 0;
	scenario.Theater = 0;
}

Bytes RulesImage(RulesClass const & rules)
{
	Bytes image(RulesClass::ImageSize);
	rules.Pack_Image(image.data());
	return image;
}

void TestRules(RulesClass & rules)
{
	rules.Gravity = 7;
	rules.VeteranRatio = 2.5;
	rules.TeamDelays.AddItem(30);
	rules.TeamDelays.AddItem(60);
	rules.NukeWarhead = Dummy<WarheadTypeClass>(0);
	rules.AnimToInfantry.AddItem(Dummy<InfantryTypeClass>(1));
	rules.ColorAdd[3] = ColorStruct{1, 2, 3};
	Tape tape;
	rules.Save(&tape);
	Bytes const before = RulesImage(rules);

	rules.Gravity = 1;
	rules.VeteranRatio = 0.0;
	rules.TeamDelays.Clear();
	rules.TeamDelays.AddItem(5);
	rules.NukeWarhead = nullptr;
	rules.AnimToInfantry.Clear();
	rules.ColorAdd[3] = ColorStruct{0, 0, 0};

	rules.Load(&tape);
	Announce(Dummies[0]);
	Announce(Dummies[1]);
	SwizzleManagerClass::Instance.Reset();
	Check("rules load: every byte read", tape.At == tape.Data.size());
	Bytes const after = RulesImage(rules);
	// The loading constructor zeroes LocalRadarColor (+0x1860), which is not
	// read again (quirk kept).
	Bytes wanted = before;
	wanted[0x1860] = 0;
	wanted[0x1861] = 0;
	wanted[0x1862] = 0;
	Check("rules load: the image back, LocalRadarColor black", after == wanted);
	Check("rules load: the fields", rules.Gravity == 7 && rules.VeteranRatio == 2.5 && rules.ColorAdd[3].G == 2
		&& rules.NukeWarhead == Dummy<WarheadTypeClass>(0));
	Check("rules load: the lists made again and read", rules.TeamDelays.Count == 2 && rules.TeamDelays.Items[1] == 60
		&& rules.AnimToInfantry.Count == 1 && rules.AnimToInfantry.Items[0] == Dummy<InfantryTypeClass>(1)
		&& rules.TeamDelays.CapacityIncrement == 10);

	rules.Gravity = 3;
	rules.VeteranRatio = 10.0;
	rules.TeamDelays.Clear();
	rules.NukeWarhead = nullptr;
	rules.AnimToInfantry.Clear();
	rules.ColorAdd[3] = ColorStruct{0, 0, 0};
}

// The whole load: the world the save leaves.
MemoryStorage * Made = nullptr;
std::vector<unsigned long> OpenModes;
std::u16string OpenName;
bool FailSecondOpen = false;

long MakeStorage(WideChar const *, unsigned long, Platform::Storage ** out)
{
	Made = new MemoryStorage;
	Made->References = 1;
	*out = Made;
	return 0;
}

long OpenStorage(WideChar const * name, unsigned long mode, Platform::Storage ** out)
{
	OpenName = name;
	OpenModes.push_back(mode);
	if (FailSecondOpen && OpenModes.size() == 2) {
		*out = nullptr;
		return static_cast<long>(static_cast<int>(0x80030020u)); // STG_E_SHAREVIOLATION
	}
	++Made->References;
	*out = Made;
	return 0;
}

struct Seen
{
	int Clears = 0;
	int InitAtClear = -1; // Unsorted::ScenarioInit at the object clear
	int Theater = -1;
	bool Map = false;
	bool ClearedBeforeScenario = false;
	bool MapCleared = false;
	bool CursorReset = false; // the map's Init_Clear (0x5BDF50) seen by the theater's callback after it
	bool Tiles = false;       // the map's reader loaded the theater's tiles
};
Seen seen;
int VocWritten = 0;
HouseClass * Player = nullptr;

class QuietMouse final : public WWMouseClass
{
public:
	void HideCursor() override { --RefCount; }
	void ShowCursor() override { ++RefCount; }
};

// The sidebar's and power's layers marked; the map's Init_Clear (through
// SidebarClass::Init_Clear, PowerClass::Init_Clear) clears both marks.
void MarkLayers()
{
	PowerClass::Instance.PowerOutput = 7; // +0x153C
	ScrollClass::Instance.ActiveTabIndex = 3; // +0x539C
}

bool LayersCleared()
{
	return PowerClass::Instance.PowerOutput == -1 && ScrollClass::Instance.ActiveTabIndex == 0;
}

// What the map's writer (MouseClass::Save, real since wave 19g) puts out
// for the game saved (W19gMap::Saved).
std::vector<unsigned char> MapBytes;

// What Game::CallBack sees (through tests/w19l_callbackprobe.h; see
// InstallSeams).
void IdleSeen()
{
	seen.Theater = ScenarioClass::Instance->Theater;
	seen.CursorReset = !DisplayClass::Instance.MouseCursorIsMini && DisplayClass::Instance.MouseCursorLastIndex == 0;
	seen.MapCleared = LayersCleared();
}

// Marks the map's cell maker (MapClass::CreateEmptyMap, 0x565C10) undoes:
// the generator's copy of the map's size (RMG::MapWidth, MapLimit) and the
// invalid cell's tile (its constructor puts 0xFFFF back).
void MarkCellMaker()
{
	RMG::MapWidth = -1;
	RMG::MapLimit = -1;
	MapClass::InvalidCell.IsoTileTypeIndex = 7;
}

// The cell maker's effects on the map's own rectangle: the size copied for
// the generator, the bounds 1, 1 and Height - 1 + Width, the invalid cell
// made anew.
bool CellMakerRan()
{
	MapClass const & map = MapClass::Instance;
	int const extent = map.MapRect.Height - 1 + map.MapRect.Width;
	return RMG::MapWidth == map.MapRect.Width && RMG::MapLimit == map.MapRect.Width + map.MapRect.Height * 2
		&& map.MapCoordBounds.Left == 1 && map.MapCoordBounds.Top == 1 && map.MapCoordBounds.Right == extent
		&& map.MapCoordBounds.Bottom == extent && MapClass::InvalidCell.IsoTileTypeIndex == 0xFFFF;
}

void InstallSeams(W15aVideo::Stage &)
{
	// The map's reader (MouseClass::Load, 0x5BDF70) is real since wave 19g
	// and Game::Load_All calls it since wave 19a: it reads back what its
	// writer wrote, and is seen through its cell maker (MapClass::
	// CreateEmptyMap, 0x565C10, real since wave 19b, on the map with its
	// rectangle: the marks MarkCellMaker sets, which it undoes) and through
	// the tile loader (IsometricTileTypeClass::LoadTiles, 0x545150, real
	// since wave 19b: the desert theater's INI, written for the load, sets
	// RampBase and makes one tile loading on demand, which the scenario's
	// theater read back before it must have chosen; tests/w19l_tileloader.h).
	// Clear_Scenario (0x6851F0) is real since wave 17a. The deletion of
	// every object (0x534450), the planning tokens' clear (0x6370B0), the
	// map's Init_Clear (0x5BDF50, seen through the sidebar's Init_Clear it
	// calls first, 0x6A5030, real since wave 18g, by the layers below it
	// cleared: the power layer's output -1, the tab showing 0, MarkLayers
	// having set 7 and 3; and the cursor it resets), the campaigns
	// (0x52CB90, seen through their search, W17uClosed::CampaignSearch) and
	// the side's mixfiles (0x534FA0, seen through the side the owner-draw
	// colour is set for, W17uClosed::SideFiles) are real since wave 17b.
	// The deletion is counted as the clear by the probe it deletes first
	// (W18aClear, armed before each load; the SHP references' clear,
	// 0x69E210, where it was seen before, is real since wave 18a).
	MarkLayers();
	// Theater::Init (0x5349C0) is real since wave 17a: it sets the
	// scenario's theater and reports 8 % (SessionClass::SetProgress, which
	// raises the progress screen's own progress when below, real since
	// wave 17b, and ends with Game::CallBack, the only callback of the
	// load: it records the theater asked). The tests mark the theater as
	// loaded already (Theater::LastTheater), so no archive or palette is
	// loaded here.
	// The map's Init_Clear seen here too (the load runs the theater's
	// before the map's reader): the layers' marks cleared, the cursor reset.
	// (Seen through the sound service's clock since wave 19b, when the
	// service became real: IdleSeen, tests/w19l_callbackprobe.h.)
}

// The object clear seen begin (Game::Clear_All_Objects, before it deletes
// anything but the probe).
void OnClear()
{
	++seen.Clears;
	seen.InitAtClear = Unsorted::ScenarioInit;
	seen.ClearedBeforeScenario = ScenarioClass::Instance->PlayerSideIndex == 0;
	// The player's house as its own load would announce it.
	Announce(Player);
}

// The subzone tables Game::Load_All rebuilds (MapClass::RebuildAllSubzones)
// over a map without cells: one bucket each, freed again at the end.
struct ZoneTables
{
	ZoneTables()
	{
		MapClass & map = MapClass::Instance;
		map.ValidMapCellCount = 0;
		for (int level = 0; level < 3; ++level) {
			Saved[level] = map.unknown_80[level];
			map.unknown_80[level] = new HashTable<unsigned, SubzoneConnectionStruct>;
			// The game's tables have 256 buckets; the neighbour loop of
			// RebuildSubzones walks all 256.
			map.unknown_80[level]->Buckets = new DynamicVectorClass<HashObject<unsigned, SubzoneConnectionStruct>>[256];
			map.unknown_80[level]->BucketCount = 256;
		}
	}
	~ZoneTables()
	{
		MapClass & map = MapClass::Instance;
		for (int level = 0; level < 3; ++level) {
			delete[] map.unknown_80[level]->Buckets;
			map.unknown_80[level]->Buckets = nullptr;
			map.unknown_80[level]->BucketCount = 0;
			delete map.unknown_80[level];
			map.unknown_80[level] = Saved[level];
			map.SubzoneTracking[level].Clear();
		}
	}
	HashTable<unsigned, SubzoneConnectionStruct> * Saved[3] = {};
};

void TestLoadMission(ScenarioClass & scenario, HouseClass & player)
{
	// Post_Load_Game (real since wave 17a) walks the map's cells for the
	// radar: a map without cells.
	W15aMap::NoCells cells;
	// The map's reader (real since wave 19a here) makes the cell array
	// anew for MaxNumCells (saved in the image) and walks the map's cells
	// for the tiles: the whole array, as a loaded map has.
	MapClass::Instance.MaxNumCells = 0x40000; // +0x154
	ZoneTables zones;
	W19gMap::Ready map;
	W15aVideo::Stage stage(true);
	InstallSeams(stage);
	CallBackProbe::ClockProbe idle(IdleSeen);
	TileLoader::DeleteWatch tileDeletes;
	IsometricTileTypeClass::RampBase = -1;
	W18aClear::Watch clears(&OnClear);
	W17uClosed::SideFiles sides("w16u_loadgame.d");
	// Written in the side files' directory, where the load runs.
	TileLoader::TheaterFile desertIni("DESERTMD.INI",
		"[General]\nClearTile=0\nRampBase=0\n[TileSet0000]\nTilesInSet=1\nFileName=W16ULG\n");
	W17uClosed::CampaignSearch campaigns;
	GameOptionsClass::Instance.ScreenWidth = 800; // the window's size: no mode change
	GameOptionsClass::Instance.ScreenHeight = 600;
	AudioLevelsTag levels{};
	SessionClass::PausedLevels = &levels;
	Platform::StgCreateDocfileHandler = &MakeStorage;
	Platform::StgOpenStorageHandler = &OpenStorage;
	Platform_RegisterComClass(ClassIds::CStream, TClassFactory<CStreamClass>::Create_Instance);
	// The side archives are read through the Blowfish straw: a cipher class
	// must be registered (the executable raises without one, 0x437F50).
	W24lPassCipher::Register();
	ClassID tacticalId{};
	new TacticalClass;
	TacticalClass::Instance->GetClassID(&tacticalId);
	Platform_RegisterComClass(tacticalId, TClassFactory<TacticalClass>::Create_Instance);
	{
		Tape voc;
		VocClass::SaveTracked(&voc);
		VocWritten = static_cast<int>(voc.Data.size());
	}

	// The game as saved: a few values of each part.
	Player = &player;
	HouseClass::CurrentPlayer = &player;
	SessionClass::Instance.GameMode = 0;
	scenario.PlayerSideIndex = 1;
	scenario.Theater = 3;
	scenario.UserInputLocked = true;
	scenario.Waypoints[9] = CellStruct{40, 41};
	RulesClass::Instance->Gravity = 9;
	Unsorted::CurrentFrame = 777;
	EvadeClass::Instance.CarryOverMoney = 4321;
	EvadeClass::Instance.CarryOverStage = 2;
	ScenarioClass::WasGameSaved = false;
	TacticalClass::Instance->EndGameGraphicsFrame = 1234; // the view as saved
	LoadOptionsClass dialog;
	WideChar const description[] = u"Lost in Moscow";
	MapBytes = W19gMap::Saved();
	Check("load mission: saved first", dialog.SaveMission("SAVE0101.SAV", description));
	if (Made == nullptr) {
		return;
	}
	MemoryStorage * const saved = Made;

	// Changed since.
	scenario.PlayerSideIndex = 0;
	scenario.Theater = 0;
	scenario.UserInputLocked = false;
	scenario.Waypoints[9] = CellStruct{0, 0};
	RulesClass::Instance->Gravity = 3;
	Unsorted::CurrentFrame = 5;
	EvadeClass::Instance = EvadeClass{};
	HouseClass::CurrentPlayer = nullptr;
	Unsorted::UserInputLocked = false;
	Game::ScenarioStarted = true;
	// The old view marked: the new one (which the heap may well put at
	// the old one's address) is read back by TacticalClass::Load.
	TacticalClass::Instance->EndGameGraphicsFrame = 4321;
	DSurface::Hidden = new BSurface(8, 8); // the progress screen clears it
	RadarEventClass::LastEventIndex = 3;
	TechnoClass::TeamSelectNumber = 5;
	seen = Seen{};
	W17uClosed::CampaignSearches() = 0;
	W17uClosed::MarkColors();
	DisplayClass::Instance.MouseCursorIsMini = true; // the map's Init_Clear resets the cursor
	DisplayClass::Instance.MouseCursorLastIndex = 7;
	OpenModes.clear();

	Theater::LastTheater = 3; // loaded already: Theater::Init loads nothing
	PlanningNodeClass::PlanningModeActive = true; // the planning mode's clear (0x6370B0) ends it
	Planning::PendingRefusal = 2;
	ProgressScreenClass::Instance.PlayerProgresses[0] = 0.0;
	W17uClosed::DoomedType::Deaths() = 0;
	new W17uClosed::DoomedType; // after the save: the clear's to delete
	int const initBefore = Unsorted::ScenarioInit;
	clears.Arm();
	MarkCellMaker();
	bool const loaded = dialog.LoadMission("SAVE0101.SAV");
	seen.Map = CellMakerRan();
	Check("load mission: true", loaded);
	Check("load mission: the file opened twice by its wide name, 0x12 then 0x20", OpenName == u"SAVE0101.SAV"
		&& OpenModes == std::vector<unsigned long>{0x12, 0x20});
	Check("load mission: the scenario cleared first", seen.Clears == 1 && seen.ClearedBeforeScenario
		&& seen.MapCleared && seen.CursorReset && W17uClosed::CampaignSearches() == 1);
	Check("load mission: the object clear (0x534450) deleted the types, the setup counter raised meanwhile",
		W17uClosed::DoomedType::Deaths() == 1 && seen.InitAtClear == initBefore + 1
		&& Unsorted::ScenarioInit == initBefore);
	Check("load mission: the planning mode cleared (0x6370B0, real since wave 17b)",
		!PlanningNodeClass::PlanningModeActive && Planning::PendingRefusal == -1);
	Check("load mission: the scenario back", scenario.PlayerSideIndex == 1 && scenario.Theater == 3
		&& scenario.UserInputLocked && scenario.Waypoints[9].X == 40 && scenario.Waypoints[9].Y == 41);
	Check("load mission: the input lock copied", Unsorted::UserInputLocked);
	Check("load mission: the side's mixfiles and the theater for the loaded scenario", W17uClosed::ColorSide() == 1
		&& MixFileClass::SideC != nullptr && std::strcmp(MixFileClass::SideC->FileName, "SIDEC02.MIX") == 0
		&& seen.Theater == 3);
	// The progress screen started for no players: its share is then the
	// whole (100), so the theater's 8 % raises nothing (0x643C50 not reached).
	Check("load mission: the progress screen's share whole, nothing raised",
		ProgressScreenClass::Instance.TotalPlayers == 0 && ProgressScreenClass::Instance.MainProgress == 100.0
		&& ProgressScreenClass::Instance.PlayerProgresses[0] == 0.0);
	Check("load mission: the carry-over read back (0x4C6320, real since wave 17a)",
		EvadeClass::Instance.CarryOverMoney == 4321 && EvadeClass::Instance.CarryOverStage == 2);
	{
		DynamicVectorClass<IsometricTileTypeClass *> const & tiles = IsometricTileTypeClass::Array;
		seen.Tiles = IsometricTileTypeClass::RampBase == 0 && tiles.Count == 1
			&& std::strcmp(tiles.Items[0]->ID, "W16ULG01") == 0 && tiles.Items[0]->DemandLoad;
	}
	Check("load mission: the map read back (its cells made, the theater's tiles loaded)", seen.Map && seen.Tiles);
	// 0x751710 (VocClass::LoadTracked) is real since wave 17a: the count
	// SaveTracked wrote (none tracked) read back, nothing tracked.
	Check("load mission: the tracked sounds read back", VocWritten == 4 && VocClass::TrackedCount == 0);
	Check("load mission: the rules and the globals back", RulesClass::Instance->Gravity == 9
		&& Unsorted::CurrentFrame == 777);
	Check("load mission: the player swizzled", HouseClass::CurrentPlayer == &player);
	Check("load mission: a new tactical view, as saved", TacticalClass::Instance != nullptr
		&& TacticalClass::Instance->EndGameGraphicsFrame == 1234 && TacticalClass::Instance->Redrawing);
	Check("load mission: the surfaces made for the window", stage.Allocations == 1
		&& DSurface::ViewBounds.Width > 0);
	Check("load mission: the scenario started, the battlefield on", Game::ScenarioStarted && Unsorted::TacticalActive);
	// Post_Load_Game (0x685120) is real since wave 17a: the ring of last
	// radar events emptied and the hotkey timers reset.
	Check("load mission: after the load, the state rebuilt and the sidebar laid out",
		RadarEventClass::LastEventIndex == -1 && TechnoClass::TeamSelectNumber == -1 && stage.LaidOut());
	Check("load mission: a campaign game counts as saved", ScenarioClass::WasGameSaved);
	Check("load mission: the game mode from the summary", SessionClass::Instance.GameMode == 0);
	Check("load mission: everything let go", saved->References == 0 && saved->LiveStreams == 0);

	// Skirmish: the options read back too.
	delete saved;
	Made = nullptr;
	SessionClass::Instance.GameMode = 5;
	SessionClass::Instance.Config.Money = 7777;
	SessionClass::Instance.Config.ScenarioIndex = 4;
	Check("load mission, skirmish: saved", dialog.SaveMission("SAVE0102.SAV", description));
	MemoryStorage * const skirmish = Made;
	SessionClass::Instance.Config.Money = 0;
	SessionClass::Instance.GameMode = 0;
	ScenarioClass::WasGameSaved = false;
	OpenModes.clear();
	clears.Arm();
	Check("load mission, skirmish: true", dialog.LoadMission("SAVE0102.SAV"));
	Check("load mission, skirmish: the mode and the options, ScenarioIndex -1", SessionClass::Instance.GameMode == 5
		&& SessionClass::Instance.Config.Money == 7777 && SessionClass::Instance.Config.ScenarioIndex == -1);
	Check("load mission, skirmish: not a campaign", !ScenarioClass::WasGameSaved);

	// The file not opened the second time: false, nothing read.
	FailSecondOpen = true;
	seen = Seen{};
	OpenModes.clear();
	clears.Arm();
	Check("load mission: the second open failing, false", !dialog.LoadMission("SAVE0102.SAV"));
	Check("load mission: nothing read", clears.Armed() && seen.Clears == 0 && OpenModes.size() == 2 && skirmish->References == 0);
	FailSecondOpen = false;

	delete skirmish;
	Made = nullptr;
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.Config = GameOptionsType{};
	delete TacticalClass::Instance;
	TacticalClass::Instance = nullptr;
	delete ZBuffer::Instance;
	ZBuffer::Instance = nullptr;
	delete ABuffer::Instance;
	ABuffer::Instance = nullptr;
	Platform::StgCreateDocfileHandler = nullptr;
	Platform::StgOpenStorageHandler = nullptr;
	Platform_ClearComClasses();
	SessionClass::PausedLevels = nullptr;
	HouseClass::CurrentPlayer = nullptr;
	scenario.UserInputLocked = false;
	scenario.PlayerSideIndex = 0;
	scenario.Theater = 0;
	scenario.Waypoints[9] = CellStruct{0, 0};
	RulesClass::Instance->Gravity = 3;
	Unsorted::CurrentFrame = 0;
	Unsorted::UserInputLocked = false;
	EvadeClass::Instance = EvadeClass{};
}

// The object reader on its own: a stream that ends at once fails at the
// animation types' count (the first answer it looks at after the scenario,
// the side's mixfiles, the carry-over and the rules).
void TestObjectReaderFailing()
{
	// Clear_Scenario (real since wave 17a) sets the paused volume (the
	// pointer unchecked) and destructs the map's cells.
	W15aMap::NoCells cells;
	AudioLevelsTag levels{};
	SessionClass::PausedLevels = &levels;
	W15aVideo::Stage stage(true);
	InstallSeams(stage);
	CallBackProbe::ClockProbe idle(IdleSeen);
	W18aClear::Watch clears(&OnClear);
	W17uClosed::SideFiles sides("w16u_loadgame.d");
	W17uClosed::CampaignSearch campaigns;
	W24lPassCipher::Register(); // the side archives (0x437F50 raises without a cipher class)
	new TacticalClass;
	Tape empty;
	empty.ReadsAllowed = 0;
	// Nothing to read: Load_All reads the scenario first, whose reader
	// reads its saved lists through stack words it never sets when a read
	// fails (FIX SavedListReadZeroed zeroes them), so the default build
	// would run on a garbage count: both cases with the empty tape run
	// only under the fix.
	if constexpr (Fixes::Enabled) {
		seen = Seen{};
		clears.Arm();
		Check("object reader: nothing to read, false", !Game::Load_All(&empty));
		// The clear's defaults (Set_Defaults: side 0, theater -1) stay, the
		// scenario's read failing over them.
		Check("object reader: the mixfiles and the theater asked first", seen.Clears == 1
			&& W17uClosed::ColorSide() == 0 && seen.Theater == -1);
		Check("object reader: a tactical view (the clear's new one)", TacticalClass::Instance != nullptr);

		// The side's mixfiles failing (no SIDEC01.MIX for side 0): false
		// before anything else.
		W17uClosed::RemoveFile("SIDEC01.MIX");
		W17uClosed::MarkColors();
		seen = Seen{};
		clears.Arm();
		int const allocations = stage.Allocations;
		Check("object reader: the side's mixfiles failing, false", !Game::Load_All(&empty));
		Check("object reader: no surfaces then", stage.Allocations == allocations && seen.Theater == -1
			&& W17uClosed::ColorSide() == -1 && MixFileClass::SideC == nullptr);
	}
	SwizzleManagerClass::Instance.Reset();
	delete TacticalClass::Instance;
	TacticalClass::Instance = nullptr;
	delete ZBuffer::Instance;
	ZBuffer::Instance = nullptr;
	delete ABuffer::Instance;
	ABuffer::Instance = nullptr;
	SessionClass::PausedLevels = nullptr;
}

} // namespace

int main()
{
	// The archives' CD check (CD::ForceAvailable) asks for no disc, as
	// Bootstrap has it for the game's own archives.
	Game::RequiredCD = -2;
#ifdef _WIN32
	// The game has OLE running before any of this (WinMain's OleInitialize);
	// without it the system's CoCreateInstance answers CO_E_NOTINITIALIZED
	// for a class the game does not register.
	Platform_OleInitialize(nullptr);
#endif
	RulesToTheEnd();
	VocClass::TrackedList.InitHead(); // the game's startup makes the list empty
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	static QuietMouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	static HouseClass player;

	TestOptions();
	TestRadarEvents();
	TestStorm();
	TestGlobals(player);
	TestObjects();
	TestScenario(scenario);
	TestRules(*RulesClass::Instance);

	HouseTypeClass * const country = new HouseTypeClass("Russians");
	country->UIName = u"Russia";
	// Not among the saved objects: the reader would need its class. Nor
	// among the types the scenario's object clear deletes (0x534450, real
	// since wave 17b): the player, not read back, keeps its type.
	int const countryIndex = HouseTypeClass::Array.FindItemIndex(country);
	if (countryIndex != -1) {
		HouseTypeClass::Array.RemoveItem(countryIndex);
	}
	int const countryType = AbstractTypeClass::Array.FindItemIndex(country);
	if (countryType != -1) {
		AbstractTypeClass::Array.RemoveItem(countryType);
	}
	player.Type = country;
	static unsigned char veinMap[16];
	unsigned char * const savedVeins = VeinholeMonsterClass::SharedVeinMap;
	VeinholeMonsterClass::SharedVeinMap = veinMap;
	TestLoadMission(scenario, player);
	TestObjectReaderFailing();

	VeinholeMonsterClass::SharedVeinMap = savedVeins;
	player.Type = nullptr;
	delete country;
	StringTable::Unload();
	WWMouseClass::Instance = savedMouse;
	ScenarioClass::Instance = savedScenario;
	Theater::LastTheater = -1;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
