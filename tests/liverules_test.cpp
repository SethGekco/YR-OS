// Library LiveRules (YR OS's own plugin): the rules read again while a
// game runs. The rules file, the art file and the map are written to the
// test's folder; Reload replays the scenario's reads (the map's values
// win over the rules file's), refuses a network game and does nothing
// unchosen; Frame reloads after a watched file changed and rested, or at
// once when the key asked. The stamps come from a fake FindFirstFile, the
// time from the test's clock.
#include "command/commandclass.h"
#include "file/ccfileclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "library/liverules.h"
#include "platform/findfile.h"
#include "platform/time.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"
#include "fakes.h"
#include "w12a_typerules.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void Write(char const * name, std::string const & text)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file != nullptr) {
		std::fwrite(text.data(), 1, text.size(), file);
		std::fclose(file);
	}
}

// The rules file with the gun's damage, and the art file.
void Write_Rules(int damage)
{
	Write("W40RULES.INI", "[W40GUN]\nDamage=" + std::to_string(damage) + "\nROF=30\n");
	Write("ARTMD.INI", "[W40GUN]\nW40Art=yes\n");
}

unsigned clock = 1000;
unsigned Clock()
{
	return clock;
}

// The fake files' stamps: one counter for every file.
unsigned stamp = 1;
void * Find(char const * pattern, Platform::FindData * data)
{
	(void)pattern;
	*data = Platform::FindData{};
	data->LastWriteTime[0] = stamp;
	data->FileSizeLow = 100;
	return reinterpret_cast<void *>(1);
}
int Close(void *)
{
	return 1;
}

WeaponTypeClass * Gun()
{
	for (int i = 0; i < WeaponTypeClass::Array.Count; ++i) {
		if (std::strcmp(WeaponTypeClass::Array.Items[i]->ID, "W40GUN") == 0) {
			return WeaponTypeClass::Array.Items[i];
		}
	}
	return nullptr;
}

void Test()
{
	if (!GameNewWorks<WeaponTypeClass>) {
		return;
	}
	// The files the game started with.
	Write_Rules(10);
	Write("W40MAP.MAP", "[Basic]\nName=Live\n");
	std::remove("OPENYR-LIVE.INI"); // one an interrupted run left
	CCINIClass rulesIni;
	{
		CCFileClass file("W40RULES.INI");
		rulesIni.ReadCCFile(&file, false, false);
	}
	CCINIClass * const savedRules = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rulesIni;
	Library::Clear();
	Library::Select(Library::Id::LiveRules); // the game chooses before it reads the rules
	Library::LiveRules::Note_Rules_File(&rulesIni, "W40RULES.INI");
	Library::Clear();
	Library::LiveRules::Note_Rules_File(&rulesIni, "W40OTHER.INI");
	Check("unchosen: nothing noted", std::strcmp(Library::LiveRules::Rules_File(), "W40RULES.INI") == 0);
	WeaponTypeClass * const gun = WeaponTypeClass::FindOrAllocate("W40GUN"); // as a unit's Primary= makes it
	RulesClass::Instance->Read_File(&rulesIni);
	Check("start: the gun from the rules file", Gun() != nullptr && Gun()->Damage == 10);

	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass * const scenario = ScenarioClass::Instance != nullptr ? ScenarioClass::Instance : new ScenarioClass();
	ScenarioClass::Instance = scenario;
	std::strcpy(scenario->FileName, "W40MAP.MAP");
	bool const savedActive = Game::IsActive;
	Game::IsActive = true;
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Skirmish);
	SessionClass::Instance.MPGameMode = nullptr;
	bool const savedSkirmishRules = ScenarioClass::ReadSkirmishRules;
	ScenarioClass::ReadSkirmishRules = false;

	// Not chosen: nothing.
	Write_Rules(25);
	Check("not chosen: refused", !Library::LiveRules::Reload(true));
	Check("not chosen: the gun as it was", Gun()->Damage == 10);

	// Chosen: the new value; the art file read again too.
	Library::Select(Library::Id::LiveRules);
	Check("chosen: reloaded", Library::LiveRules::Reload(true));
	Check("chosen: the rules file's new damage", Gun() != nullptr && Gun()->Damage == 25);
	Check("chosen: the same gun object", Gun() == gun);
	Check("chosen: the art file read", CCINIClass::INI_Art.ReadBool("W40GUN", "W40Art", false));

	// The map's own value wins, as at the scenario's start.
	Write("W40MAP.MAP", "[Basic]\nName=Live\n\n[W40GUN]\nDamage=40\n");
	Library::LiveRules::Reload(true);
	Check("map: its value over the rules file's", Gun()->Damage == 40);
	Write("W40MAP.MAP", "[Basic]\nName=Live\n");

	// A campaign mission's own INI comes before the map.
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Campaign);
	Write("W40MAP.INI", "[W40GUN]\nDamage=33\n");
	Library::LiveRules::Reload(true);
	Check("campaign: the mission's own INI", Gun()->Damage == 33);
	std::remove("W40MAP.INI");

	// A network game never reloads.
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::LAN);
	Write_Rules(50);
	Check("LAN: refused", !Library::LiveRules::Reload(true));
	Check("LAN: the gun as it was", Gun()->Damage == 33);
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Skirmish);
	Write_Rules(33);

	// The live file: read last, over the rules file and the map; the
	// message names what changed.
	Library::LiveRules::Reload(true);
	Write("OPENYR-LIVE.INI", "[W40GUN]\nDamage=99\n");
	Library::LiveRules::Reload(true);
	Check("live: its value over everything", Gun()->Damage == 99);
	Check("live: the change named",
		std::strcmp(Library::LiveRules::Last_Report(), "LiveRules: rules reloaded, 1 change: [W40GUN] Damage=99") == 0);
	Library::LiveRules::Reload(true);
	Check("live: again: nothing changed",
		std::strcmp(Library::LiveRules::Last_Report(), "LiveRules: rules reloaded, nothing changed.") == 0);
	Write_Rules(34);
	Library::LiveRules::Reload(true);
	Check("live: still over the rules file", Gun()->Damage == 99);
	Check("live: the rules file's change named, not applied",
		std::strstr(Library::LiveRules::Last_Report(), "[W40GUN] Damage=34") == nullptr
			&& std::strstr(Library::LiveRules::Last_Report(), "nothing changed") != nullptr);

	// Strength=: an object keeps its share.
	UnitTypeClass & tankType = *new UnitTypeClass("W40TANK"); // kept: types outlive the arrays
	tankType.Strength = 200;
	{
		// Kept alive: ~UnitClass asks its owner house, and these have none.
		FakeUnit & tank = *new FakeUnit;
		tank.Type = &tankType;
		tank.Health = 100;
		tank.EstimatedHealth = 100;
		FakeUnit & wreck = *new FakeUnit;
		wreck.Type = &tankType;
		wreck.Health = 0;
		Write("OPENYR-LIVE.INI", "[W40GUN]\nDamage=99\n\n[W40TANK]\nStrength=400\n");
		Library::LiveRules::Reload(true);
		Check("health: the new strength", tankType.Strength == 400);
		Check("health: half of it, as before", tank.Health == 200 && tank.EstimatedHealth == 200);
		Check("health: a dead one stays dead", wreck.Health == 0);
		Check("health: the change named", std::strstr(Library::LiveRules::Last_Report(), "[W40TANK] Strength=400") != nullptr);
		Write("OPENYR-LIVE.INI", "[LiveRules]\nKeepHealthShare=no\n\n[W40GUN]\nDamage=99\n\n[W40TANK]\nStrength=800\n");
		Library::LiveRules::Reload(true);
		Check("health: KeepHealthShare=no: the points kept", tankType.Strength == 800 && tank.Health == 200);
		Check("health: [LiveRules] not named a change",
			std::strcmp(Library::LiveRules::Last_Report(), "LiveRules: rules reloaded, 1 change: [W40TANK] Strength=800") == 0);
		Write("OPENYR-LIVE.INI", "[LiveRules]\nKeepHealthShare=no\n\n[W40GUN]\nDamage=99\n\n[W40TANK]\nStrength=150\n");
		Library::LiveRules::Reload(true);
		Check("health: KeepHealthShare=no: no more than the strength", tank.Health == 150 && tank.EstimatedHealth == 150);
		tank.Health = 50;
		Write("OPENYR-LIVE.INI", "[W40GUN]\nDamage=99\n\n[W40TANK]\nStrength=1\n");
		Library::LiveRules::Reload(true);
		Check("health: at least 1 point", tank.Health == 1);
	}
	std::remove("OPENYR-LIVE.INI");
	Library::LiveRules::Reload(true);
	Check("live: gone: the rules file's value", Gun()->Damage == 34);
	Check("live: gone: its keys named removed", std::strstr(Library::LiveRules::Last_Report(), "removed") != nullptr);
	Write_Rules(33);
	Library::LiveRules::Reload(true);

	// Frame: the files watched by their stamps.
	auto const savedClock = TimeGetTimeHandler;
	auto const savedFind = Platform::FindFirstHandler;
	auto const savedClose = Platform::FindCloseHandler;
	TimeGetTimeHandler = Clock;
	Platform::FindFirstHandler = Find;
	Platform::FindCloseHandler = Close;
	Library::LiveRules::Reset();
	clock = 1000;
	Library::LiveRules::Frame(); // the first look: the stamps taken
	Check("frame: nothing at the first look", Gun()->Damage == 33);
	Write_Rules(60);
	++stamp;
	clock += 500;
	Library::LiveRules::Frame();
	Check("frame: no look before a second passed", Gun()->Damage == 33);
	clock += 600;
	Library::LiveRules::Frame(); // the change seen: it must rest
	Check("frame: a change seen waits for the file to rest", Gun()->Damage == 33);
	clock += 300;
	Library::LiveRules::Frame(); // still the same stamp, not yet rested
	Check("frame: not rested yet", Gun()->Damage == 33);
	clock += 300;
	Library::LiveRules::Frame();
	Check("frame: rested: reloaded", Gun()->Damage == 60);
	clock += 2000;
	Library::LiveRules::Frame();
	Write_Rules(70);
	clock += 2000;
	Library::LiveRules::Frame();
	Check("frame: no new stamp, no reload", Gun()->Damage == 60);

	// A new game with a live file: read at its first frame.
	Write("OPENYR-LIVE.INI", "[W40GUN]\nDamage=65\n");
	Library::LiveRules::Reset();
	clock += 2000;
	Library::LiveRules::Frame();
	Check("first frame: the live file read", Gun()->Damage == 65);
	Library::LiveRules::Frame(); // the same game: not again
	Check("first frame: once a game", Gun()->Damage == 65);
	std::remove("OPENYR-LIVE.INI");
	Write_Rules(60);
	Library::LiveRules::Reload(true);
	Check("first frame: gone again", Gun()->Damage == 60);
	Write_Rules(70); // the key below reads it (the stamps stay)

	// The key: at the next frame.
	int const commands = CommandClass::Array.Count;
	Library::LiveRules::Add_Commands();
	Check("key: the command added", CommandClass::Array.Count == commands + 1);
	if (CommandClass::Array.Count == commands + 1) {
		CommandClass const * const command = CommandClass::Array.Items[commands];
		Check("key: its name", std::strcmp(command->GetName(), "ReloadRules") == 0);
		command->Execute(0);
		Check("key: nothing before the frame", Gun()->Damage == 60);
		clock += 10;
		Library::LiveRules::Frame();
		Check("key: reloaded at the frame", Gun()->Damage == 70);
	}
	Library::Clear();
	int const after = CommandClass::Array.Count;
	Library::LiveRules::Add_Commands();
	Check("not chosen: no command", CommandClass::Array.Count == after);

	TimeGetTimeHandler = savedClock;
	Platform::FindFirstHandler = savedFind;
	Platform::FindCloseHandler = savedClose;
	Game::IsActive = savedActive;
	ScenarioClass::ReadSkirmishRules = savedSkirmishRules;
	ScenarioClass::Instance = savedScenario;
	CCINIClass::INI_Rules = savedRules;
	std::remove("W40RULES.INI");
	std::remove("ARTMD.INI");
	std::remove("W40MAP.MAP");
}

} // namespace

int main()
{
	RulesToTheEnd();
	Test();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
