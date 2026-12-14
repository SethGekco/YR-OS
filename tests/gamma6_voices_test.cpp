// Library Gamma 6: Ares 0.7's airstrike voices and 0.8's EnemyWrench=.
// VoiceAirstrikeAttack= and VoiceAirstrikeAbort= of the designator, then of
// the aircraft, over the [AudioVisual] globals.
// EnemyWrench=no hides the repair wrench from players not allied with the
// owner (never from an observer). The hooks (AirstrikeClass's two voices,
// TechnoClass::DrawExtras' wrench through Wrench_Hidden) are checked by the
// code review.

#include "w12n_common.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void TestVoices()
{
	// The sounds' names are kept only with the audio system started.
	int const savedStarted = AudioController::SystemStarted;
	AudioController::SystemStarted = 1;
	AudioEventClassTag::List.InitHead();
	VocClass::TrackedList.InitHead();
	new VocClass("G6CALLIN"); // kept: registered
	new VocClass("G6PLANECALL"); // kept
	int const callIn = VocClass::FindIndex("G6CALLIN");
	int const planeCall = VocClass::FindIndex("G6PLANECALL");
	Check("the sounds are found", callIn >= 0 && planeCall >= 0 && callIn != planeCall);
	UnitTypeClass & borisType = *new UnitTypeClass("G6BORIS"); // kept
	UnitTypeClass & plainType = *new UnitTypeClass("G6PLAIN2"); // kept
	AircraftTypeClass & planeType = *new AircraftTypeClass("G6PLANE"); // kept
	FakeUnit boris;
	boris.Type = &borisType;
	FakeUnit plain;
	plain.Type = &plainType;
	FakeAircraft plane;
	plane.Type = &planeType;
	CCINIClass ini;
	ini.WriteString("G6BORIS", "VoiceAirstrikeAttack", "G6CALLIN");
	ini.WriteString("G6BORIS", "VoiceAirstrikeAbort", "G6NOSUCHSOUND");
	ini.WriteString("G6PLANE", "VoiceAirstrikeAttack", "G6PLANECALL");
	ini.WriteString("G6PLANE", "VoiceAirstrikeAbort", "G6PLANECALL");

	Library::Clear();
	Library::Read_Techno_Type(&borisType, &ini);
	Check("gamemd: the global", Library::Gamma6::Airstrike_Voice(&boris, &plane, false, 3) == 3);
	Library::Select(Library::Id::Gamma6);
	for (TechnoTypeClass * type : {static_cast<TechnoTypeClass *>(&borisType), static_cast<TechnoTypeClass *>(&plainType),
			 static_cast<TechnoTypeClass *>(&planeType)}) {
		Library::Read_Techno_Type(type, &ini);
	}
	Check("gamma6: the designator's first", Library::Gamma6::Airstrike_Voice(&boris, &plane, false, 3) == callIn);
	Check("gamma6: no such sound, the aircraft's", Library::Gamma6::Airstrike_Voice(&boris, &plane, true, 3) == planeCall);
	Check("gamma6: else the aircraft's", Library::Gamma6::Airstrike_Voice(&plain, &plane, false, 3) == planeCall
		&& Library::Gamma6::Airstrike_Voice(&plain, &plane, true, 3) == planeCall);
	Check("gamma6: neither, the global", Library::Gamma6::Airstrike_Voice(&plain, nullptr, false, 3) == 3
		&& Library::Gamma6::Airstrike_Voice(nullptr, nullptr, true, 4) == 4);
	Library::Clear();
	AudioController::SystemStarted = savedStarted;
}

void TestWrench()
{
	static HouseTypeClass plainType;
	HouseClass & mine = *new HouseClass; // kept
	HouseClass & theirs = *new HouseClass; // kept
	HouseClass & watcher = *new HouseClass; // kept
	mine.Type = &plainType;
	theirs.Type = &plainType;
	watcher.Type = &plainType;
	mine.ArrayIndex = 0;
	theirs.ArrayIndex = 1;
	watcher.ArrayIndex = 2;
	mine.Allies = 0;
	theirs.Allies = 0;
	watcher.Allies = 0;
	FakeBuilding building;
	building.Owner = &theirs;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass * const savedObserver = HouseClass::Observer;
	HouseClass::CurrentPlayer = &mine;
	HouseClass::Observer = &watcher;
	CCINIClass ini;
	ini.WriteString("General", "EnemyWrench", "no");

	Library::Clear();
	Library::Read_General(&ini);
	Check("gamemd: shown", !Library::Gamma6::Wrench_Hidden(&building));
	Library::Select(Library::Id::Gamma6);
	CCINIClass empty;
	Library::Read_General(&empty);
	Check("gamma6: EnemyWrench defaults to yes", !Library::Gamma6::Wrench_Hidden(&building));
	Library::Read_General(&ini);
	Check("gamma6: EnemyWrench=no, hidden from an enemy", Library::Gamma6::Wrench_Hidden(&building));
	mine.Allies = 1u << 1;
	Check("gamma6: shown to an ally", !Library::Gamma6::Wrench_Hidden(&building));
	mine.Allies = 0;
	building.Owner = &mine;
	Check("gamma6: shown to the owner", !Library::Gamma6::Wrench_Hidden(&building));
	building.Owner = &theirs;
	HouseClass::CurrentPlayer = &watcher;
	Check("gamma6: shown to the observer", !Library::Gamma6::Wrench_Hidden(&building));
	Library::Clear();
	HouseClass::CurrentPlayer = savedPlayer;
	HouseClass::Observer = savedObserver;
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestVoices();
	TestWrench();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
