// The command list and its hot keys (Init.CPP, wave 23a): every keyboard
// command made once at start-up into CommandClass::Array, the keys of
// KEYBOARDMD.INI bound to them in CommandClass::Hotkeys, and three keys
// that are always bound.

#include "command/commands.h"
#include "file/ccfileclass.h"
#include "game/globals.h"
#include "game/init.h"
#include "ini/cciniclass.h"
#include "library/liverules.h"
#include "library/alpha7.h"
#include "library/beta2.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"

#include <cstring>
#include <new>

namespace {

// The inline append of a new command (DynamicVectorClass::AddItem, in line
// for the first ones and 0x538780 for the rest): a command whose
// allocation failed is appended as null, and nothing is appended when the
// list is full and may not grow.
template<class T, class... Args>
T * Add(Args... args)
{
	T * const command = new (std::nothrow) T(args...); // 0x7C8E17
	CommandClass::Array.AddItem(command); // 0x87F658
	return command;
}

// A key always bound: an earlier binding of the key (one, the first the
// search meets) is dropped first (Is_Present 0x538980, Remove_Index
// 0x5388A0, Add_Index 0x5387D0).
void Bind(int key, CommandClass * command)
{
	IndexClass<CommandClass *> & keys = CommandClass::Hotkeys; // 0x87F680
	if (keys.Is_Present(key)) {
		keys.Remove_Index(key);
	}
	keys.Add_Index(key, command);
}

} // namespace

// gamemd 0x532150 Game::Init_Commands() (?)
void Game::Init_Commands()
{
	if (Unsorted::EnableMPDebug) { // 0xA8B8B4
		Add<MultiplayerDebugCommandClass>();
		Add<MultiplayerSyncCommandClass>();
	}
	Add<FollowCommandClass>();
	Add<View1CommandClass>();
	Add<View2CommandClass>();
	Add<View3CommandClass>();
	Add<View4CommandClass>();
	Add<SetView1CommandClass>();
	Add<SetView2CommandClass>();
	Add<SetView3CommandClass>();
	Add<SetView4CommandClass>();
	CommandClass * const options = Add<OptionsCommandClass>();
	Add<SidebarUpCommandClass>();
	Add<SidebarDownCommandClass>();
	CommandClass * const event = Add<CenterREventCommandClass>();
	Add<BeaconPlacementCommandClass>();
	Add<ToggleSellCommandClass>();
	Add<ToggleRepairCommandClass>();
	Add<AllianceCommandClass>();
	Add<CenterBaseCommandClass>();
	Add<CenterViewCommandClass>();
	Add<ScatterCommandClass>();
	Add<GuardCommandClass>();
	Add<StopCommandClass>();
	Add<AllToCheerCommandClass>();
	Add<DeployCommandClass>();
	Add<PrevObjectCommandClass>();
	Add<NextObjectCommandClass>();
	Add<PlanningModeCommandClass>();
	Add<CombatantSelectCommandClass>();
	Add<TypeSelectCommandClass>();
	Add<HealthNavCommandClass>();
	Add<VeterancyNavCommandClass>();
	Add<SetStructureTabCommandClass>();
	Add<SetDefenseTabCommandClass>();
	Add<SetUnitTabCommandClass>();
	Add<SetInfantryTabCommandClass>();
	// The teams 1 to 10 (the first five team-creating ones in line, the
	// rest through the constructors 0x535C00, 0x535FC0, 0x5360B0,
	// 0x5361A0), then the taunts 1 to 8 (0x536290).
	for (int team = 1; team <= 10; ++team) {
		Add<CreateTeamCommandClass>(team);
	}
	for (int team = 1; team <= 10; ++team) {
		Add<SelectTeamCommandClass>(team);
	}
	for (int team = 1; team <= 10; ++team) {
		Add<AddTeamCommandClass>(team);
	}
	for (int team = 1; team <= 10; ++team) {
		Add<CenterTeamCommandClass>(team);
	}
	for (int taunt = 1; taunt <= 8; ++taunt) {
		Add<TauntCommandClass>(taunt);
	}
	Add<ScreenCaptureCommandClass>();   // 0x537B40
	Add<PageUserCommandClass>();        // 0x537DD0
	Add<CursorPositionCommandClass>();  // 0x537E70
	CommandClass * const erase = Add<DeleteCommandClass>(); // 0x537F10
	if constexpr (Library::Points) {
		// LIBRARY Alpha7 MapSnapshot (CE): its command, before the keys
		// are read.
		Library::Alpha7::Add_Commands();
		// LIBRARY Beta2 toggle power (NPatch SE): its command.
		Library::Beta2::Add_Commands();
		// LIBRARY LiveRules (YR OS's own): Reload rules.
		Library::LiveRules::Add_Commands();
		// LIBRARY Gamma1 hotkeys (0.1): its four commands.
		Library::Gamma1::Add_Commands();
		// LIBRARY Gamma6 Toggle Power (Ares 0.8): its command.
		Library::Gamma6::Add_Power_Command();
		// LIBRARY Delta2 hotkeys (Phobos 0.2): Next Idle Harvester and
		// Dump Object Info.
		Library::Delta2::Add_UI_Commands();
		// LIBRARY Delta3 Quicksave (Phobos 0.3).
		Library::Delta3::Add_UI_Commands();
		Library::Delta3::Add_Debug_Commands();
		// LIBRARY Delta4 Toggle Designator Range (Phobos 0.4).
		Library::Delta4::Add_Commands();
		// LIBRARY Delta6 Deselect Object, Deselect 5 Objects (Phobos 0.5).
		Library::Delta6::Add_Commands();
	}

	Load_Keyboard_Settings(); // 0x533D20; the answer dropped
	Bind(0x2E, erase);   // VK_DELETE
	Bind(0x1B, options); // VK_ESCAPE
	Bind(0x20, event);   // VK_SPACE
}

// gamemd 0x533D20 Game::Load_Keyboard_Settings() (?)
bool Game::Load_Keyboard_Settings()
{
	CCINIClass ini;                     // 0x535AA0
	CCFileClass file("KEYBOARDMD.INI"); // 0x4739F0; 0x827B88
	if (ini.ReadCCFile(&file, false, false) == 0) { // 0x4741F0
		Debug::Log("Unable to load KEYBOARDMD.INI\n"); // 0x4068E0; 0x827B60
		return false;
	}
	// The bindings start over (IndexClass::Clear in line: the table freed,
	// everything zeroed).
	IndexClass<CommandClass *> & keys = CommandClass::Hotkeys; // 0x87F680
	keys.Clear();
	char const section[] = "Hotkey"; // 0x827B80
	// The count is asked again after each key.
	for (int index = 0; index < ini.GetKeyCount(section); ++index) { // 0x526960
		char const * const name = ini.GetKeyName(section, index); // 0x526CC0
		int const key = ini.ReadInteger(section, name, 0); // 0x5276D0
		// The first command whose INI name (slot 1) is the key's name,
		// compared with case (strcmp in line).
		for (int i = 0; i < CommandClass::Array.Count; ++i) { // 0x87F668
			CommandClass * const command = CommandClass::Array.Items[i];
			if constexpr (Fixes::Enabled) {
				// FIX KeyboardNullCommand: the executable asks a null
				// command (its allocation failed) for its name through no
				// object; this passes it over.
				if (command == nullptr) {
					continue;
				}
			}
			if (std::strcmp(command->GetName(), name) != 0) {
				continue;
			}
			// The key 0 binds nothing; nor does a table that cannot grow
			// (Add_Index in line, growing through 0x538B80).
			if (key != 0) {
				keys.Add_Index(key, command);
			}
			break;
		}
	}
	return true;
} // the file's and the INI's destructors in line
