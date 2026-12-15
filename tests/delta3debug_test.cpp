// Library Delta 3 (Phobos 0.3 and 0.3.0.1), batch d-8c: the developer
// tools (src/library/delta3debug.cpp): Display Damage Numbers (through
// ObjectClass::ReceiveDamage, and Note_Damage's shield colours), Frame By
// Frame and Frame Step (Frame_Held), the sync log's notes (through
// Randomizer, FacingClass::SetDesired, TechnoClass::SetTarget and
// FootClass::SetDestination; Print_Sync_Notes) and Dump Object Info's
// additions (Dump_More). The main loop's hold, the shields' calls and the
// sync log's printing are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "aitrigger/aitriggertypeclass.h"
#include "drawing/drawing.h"
#include "facing/facingclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

using namespace W12n;

namespace Library {
namespace Delta3 {
void Toggle_Damage_Numbers();
void Toggle_Frame_By_Frame();
void Step(int frames);
} // namespace Delta3
} // namespace Library

namespace {

void Choose(Library::Id id)
{
	Library::Clear();
	Library::Select(id);
}

void Debug_Keys(bool on)
{
	CCINIClass rules;
	rules.WriteString("GlobalControls", "DebugKeysEnabled", on ? "yes" : "no");
	CCINIClass * const saved = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	Library::Delta2::Read_UI_Rules(&rules);
	CCINIClass::INI_Rules = saved;
}

bool Last(int * amount, unsigned * color)
{
	*amount = 0;
	*color = 0;
	return Library::Gamma7::Last_Shown_Text(amount, color);
}

void TestDamageNumbers(Vehicle & tank)
{
	Choose(Library::Id::Delta2);
	Library::Delta3::Toggle_Damage_Numbers();
	Check("Delta2: no damage numbers", !Library::Delta3::Damage_Numbers());

	Choose(Library::Id::Delta3);
	Debug_Keys(false);
	Library::Delta3::Toggle_Damage_Numbers();
	Check("DebugKeysEnabled=no: not toggled", !Library::Delta3::Damage_Numbers());
	Debug_Keys(true);
	Check("off at first", !Library::Delta3::Damage_Numbers());
	int texts = Library::Gamma7::Cash_Texts();
	int damage = 10;
	tank.Health = 100;
	tank.ObjectClass::ReceiveDamage(&damage, 0, nullptr, nullptr, true, false, nullptr);
	Check("off: no number", Library::Gamma7::Cash_Texts() == texts && tank.Health == 90);

	Library::Delta3::Toggle_Damage_Numbers();
	Check("toggled on", Library::Delta3::Damage_Numbers());
	damage = 10;
	tank.ObjectClass::ReceiveDamage(&damage, 0, nullptr, nullptr, true, false, nullptr);
	int amount = 0;
	unsigned color = 0;
	Check("a hit: 10 in red", Library::Gamma7::Cash_Texts() == texts + 1 && Last(&amount, &color) && amount == 10
		&& color == Drawing::RGB_To_Int(255, 0, 0) && tank.Health == 80);
	damage = -30;
	tank.ObjectClass::ReceiveDamage(&damage, 0, nullptr, nullptr, true, false, nullptr);
	Check("healing up to the strength: 20 in green", Library::Gamma7::Cash_Texts() == texts + 2
		&& Last(&amount, &color) && amount == 20 && color == Drawing::RGB_To_Int(0, 255, 0) && tank.Health == 100);
	damage = -5;
	tank.ObjectClass::ReceiveDamage(&damage, 0, nullptr, nullptr, true, false, nullptr);
	Check("healing at full strength: none", Library::Gamma7::Cash_Texts() == texts + 2);
	Library::Delta3::Note_Damage(&tank, 7, true);
	Check("a shield's damage in blue", Last(&amount, &color) && amount == 7 && color == Drawing::RGB_To_Int(0, 0, 255));
	Library::Delta3::Note_Damage(&tank, -4, true);
	Check("a shield's healing in cyan", Last(&amount, &color) && amount == 4
		&& color == Drawing::RGB_To_Int(0, 255, 255));
	Library::Delta3::Toggle_Damage_Numbers();
	Check("toggled off", !Library::Delta3::Damage_Numbers());
	Library::Clear();
	Check("cleared: off", !Library::Delta3::Damage_Numbers());
}

void TestFrameStep()
{
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	Choose(Library::Id::Delta2);
	Library::Delta3::Toggle_Frame_By_Frame();
	Check("Delta2: never held", !Library::Delta3::Frame_Held());

	Choose(Library::Id::Delta3);
	Check("not held at first", !Library::Delta3::Frame_Held());
	Library::Delta3::Toggle_Frame_By_Frame();
	Check("Frame By Frame: held", Library::Delta3::Frame_Held() && Library::Delta3::Frame_Held());
	Library::Delta3::Step(5);
	int ran = 0;
	while (!Library::Delta3::Frame_Held() && ran < 100) {
		++ran;
	}
	Check("Frame Step 5: five frames run", ran == 5);
	Library::Delta3::Step(1);
	Library::Delta3::Step(10);
	ran = 0;
	while (!Library::Delta3::Frame_Held() && ran < 100) {
		++ran;
	}
	Check("1 and 10: eleven", ran == 11);
	SessionClass::Instance.GameMode = 5;
	Check("skirmish: held", Library::Delta3::Frame_Held());
	SessionClass::Instance.GameMode = 3;
	Check("LAN: not held", !Library::Delta3::Frame_Held());
	SessionClass::Instance.GameMode = 0;
	Library::Delta3::Toggle_Frame_By_Frame();
	Check("toggled off: runs", !Library::Delta3::Frame_Held());
	Library::Delta3::Step(5);
	Check("a step out of the mode does nothing", !Library::Delta3::Frame_Held());
	Library::Delta3::Toggle_Frame_By_Frame();
	Check("on again: held, no steps saved", Library::Delta3::Frame_Held());
	Library::Clear();
	Check("cleared: runs", !Library::Delta3::Frame_Held());
	SessionClass::Instance.GameMode = savedMode;
}

void Collect(void * context, char const * line)
{
	*static_cast<std::string *>(context) += line;
}

void Read_Rules_In(int mode)
{
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = mode;
	CCINIClass rules;
	CCINIClass * const saved = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	Library::Delta3::Read_Debug_Rules(&rules);
	CCINIClass::INI_Rules = saved;
	SessionClass::Instance.GameMode = savedMode;
}

void TestSyncNotes(Vehicle & tank, Vehicle & other)
{
	Choose(Library::Id::Delta3);
	Read_Rules_In(0);
	Check("campaign: no notes", !Library::Delta3::Sync_Notes);
	ScenarioClass::Instance->Random.RandomRanged(1, 6);
	Check("campaign: nothing kept", Library::Delta3::Sync_Note_Count(true) == 0);
	Choose(Library::Id::Delta2);
	Read_Rules_In(3);
	Check("Delta2: no notes", !Library::Delta3::Sync_Notes);

	Choose(Library::Id::Delta3);
	Read_Rules_In(4);
	Check("internet: notes", Library::Delta3::Sync_Notes);
	Unsorted::CurrentFrame = 300;
	int const rolled = ScenarioClass::Instance->Random.RandomRanged(1, 6);
	Check("a ranged call: one note, not its draws", Library::Delta3::Sync_Note_Count(true) == 1 && rolled >= 1
		&& rolled <= 6);
	ScenarioClass::Instance->Random.Random();
	Check("a plain call: noted", Library::Delta3::Sync_Note_Count(true) == 2);
	Randomizer other_generator(99u);
	other_generator.Random();
	other_generator.RandomRanged(0, 10);
	Check("another generator: not noted", Library::Delta3::Sync_Note_Count(true) == 2);

	FacingClass facing;
	facing.SetDesired(DirStruct{0x4000, 0});
	Check("a facing change: noted", Library::Delta3::Sync_Note_Count(false) == 1);
	facing.SetDesired(DirStruct{0x4000, 0});
	Check("the same facing: not", Library::Delta3::Sync_Note_Count(false) == 1);
	tank.PrimaryFacing.SetDesired(DirStruct{0x2000, 0});
	tank.TechnoClass::SetTarget(&other);
	Check("a target change: noted", Library::Delta3::Sync_Note_Count(false) == 3);
	tank.TechnoClass::SetTarget(&other);
	Check("the same target: not", Library::Delta3::Sync_Note_Count(false) == 3);
	tank.FootClass::SetDestination(&other, true);
	Check("a destination change: noted", Library::Delta3::Sync_Note_Count(false) == 4);
	tank.FootClass::SetDestination(&other, true);
	Check("the same destination: not", Library::Delta3::Sync_Note_Count(false) == 4);

	std::string log;
	Library::Delta3::Print_Sync_Notes(Collect, &log);
	char ranged[64];
	std::snprintf(ranged, sizeof(ranged), "Frame 300: Ranged(1, 6) = %d from ", rolled);
	Check("the log: the ranged call", log.find(ranged) != std::string::npos);
	Check("the log: the plain call", log.find("Frame 300: Random() = ") != std::string::npos);
	Check("the log: the facing by address", log.find("faces 16384") != std::string::npos);
	char who[64];
	std::snprintf(who, sizeof(who), "D3DBTANK #%d faces 8192", tank.UniqueID);
	Check("the log: a techno's facing by name", log.find(who) != std::string::npos);
	std::snprintf(who, sizeof(who), "D3DBTANK #%d targets D3DBTANK #%d", tank.UniqueID, other.UniqueID);
	Check("the log: the target", log.find(who) != std::string::npos);
	std::snprintf(who, sizeof(who), "D3DBTANK #%d heads for D3DBTANK #%d", tank.UniqueID, other.UniqueID);
	Check("the log: the destination", log.find(who) != std::string::npos);
	tank.TechnoClass::SetTarget(nullptr);
	tank.FootClass::SetDestination(nullptr, true);

	for (int i = 0; i < 5000; ++i) {
		ScenarioClass::Instance->Random.Random();
	}
	Check("the last 4,096 calls", Library::Delta3::Sync_Note_Count(true) == 4096);
	Unsorted::CurrentFrame = 301;
	ScenarioClass::Instance->Random.Random();
	log.clear();
	Library::Delta3::Print_Sync_Notes(Collect, &log);
	std::size_t const first = log.find("Frame ");
	std::size_t const last = log.rfind("Random() = ");
	Check("oldest first", first != std::string::npos && log.compare(first, 10, "Frame 300:") == 0
		&& last != std::string::npos && log.rfind("Frame 301: Random() = ") != std::string::npos);
	Read_Rules_In(0);
	Library::Clear();
	Check("cleared: no notes", !Library::Delta3::Sync_Notes && Library::Delta3::Sync_Note_Count(true) == 0
		&& Library::Delta3::Sync_Note_Count(false) == 0);
	log.clear();
	Library::Delta3::Print_Sync_Notes(Collect, &log);
	Check("cleared: nothing printed", log.empty());
}

void TestDump(Vehicle & tank, Vehicle & other, HouseClass & house)
{
	char out[0x400];
	Choose(Library::Id::Delta2);
	Check("Delta2: nothing more", Library::Delta3::Dump_More(&tank, out, sizeof(out)) == 0 && out[0] == '\0');

	Choose(Library::Id::Delta3);
	other.Health = 40;
	tank.Target = &other;
	house.Balance = 1234;
	FactoryClass factory;
	factory.Owner = &house;
	factory.Object = &other;
	factory.Production.Value = 27;
	int lines = Library::Delta3::Dump_More(&tank, out, sizeof(out));
	char target[96];
	std::snprintf(target, sizeof(target), "target D3DBTANK #%d, health 40 of 100, cell 10,12", other.UniqueID);
	Check("the target", std::strstr(out, target) != nullptr);
	Check("no team", std::strstr(out, "team none") != nullptr);
	Check("the factory", std::strstr(out, "producing D3DBTANK, 50%") != nullptr);
	char money[64];
	std::snprintf(money, sizeof(money), "money 1234, available %ld", static_cast<long>(house.Available_Money()));
	Check("the money", std::strstr(out, money) != nullptr && lines == 4);

	TeamTypeClass & teamType = *new TeamTypeClass("D3DBTEAM"); // kept
	AITriggerTypeClass & first = *new AITriggerTypeClass("D3DBAI1"); // kept
	AITriggerTypeClass & second = *new AITriggerTypeClass("D3DBAI2"); // kept
	AITriggerTypeClass & third = *new AITriggerTypeClass("D3DBAI3"); // kept
	first.Team1 = &teamType;
	second.Team2 = &teamType;
	(void)third;
	TeamClass team;
	team.Type = &teamType;
	tank.Team = &team;
	factory.OnHold = true;
	factory.Object = nullptr;
	tank.Target = nullptr;
	lines = Library::Delta3::Dump_More(&tank, out, sizeof(out));
	Check("no target", std::strstr(out, "target none") != nullptr);
	Check("the team and its triggers", std::strstr(out, "team D3DBTEAM, AI triggers D3DBAI1, D3DBAI2") != nullptr);
	Check("nothing produced, on hold", std::strstr(out, "producing nothing, 50% (on hold)") != nullptr);
	char small[12];
	Library::Delta3::Dump_More(&tank, small, sizeof(small));
	Check("a short buffer: cut", std::strlen(small) == sizeof(small) - 1);
	tank.Team = nullptr;
	team.Type = nullptr;
	factory.Owner = nullptr;
	first.Team1 = nullptr;
	second.Team2 = nullptr;
	char line[0x100];
	Check("Delta2's dump still answers", Library::Delta2::Dump_Object_Info(&tank, line, sizeof(line)));
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	scenario.Random = Randomizer(1234u);
	HouseTypeClass & country = *new HouseTypeClass("D3DBLAND"); // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	UnitTypeClass & type = *new UnitTypeClass("D3DBTANK"); // kept
	type.Strength = 100;
	Vehicle tank;
	Vehicle other;
	// Legs for SetDestination: without them a stock build raises a COM
	// error, and the legs' heading is their linked object's position.
	static Motor legs[2];
	int leg = 0;
	for (Vehicle * v : {&tank, &other}) {
		legs[leg].RefCount = 1;
		legs[leg].Link_To_Object(v);
		v->Locomotor = &legs[leg++];
		v->Type = &type;
		v->Owner = house.get();
		v->IsAlive = true;
		v->IsOnMap = true;
		v->InLimbo = false;
		v->Health = 100;
	}
	other.Location = CoordStruct{10 * 256 + 128, 12 * 256 + 128, 0};
	TestDamageNumbers(tank);
	TestFrameStep();
	TestSyncNotes(tank, other);
	TestDump(tank, other, *house);
	tank.Locomotor = nullptr; // not released into a delete
	other.Locomotor = nullptr;
	ScenarioClass::Instance = savedScenario;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
