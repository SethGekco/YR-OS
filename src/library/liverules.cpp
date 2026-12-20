// Library LiveRules (YR OS's own plugin); liverules.h.

#include "library/liverules.h"

#include "command/commandclass.h"
#include "convert/colorscheme.h"
#include "file/ccfileclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "messagelist/messagelistclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/findfile.h"
#include "platform/time.h"
#include "rules/rulesclass.h"
#include "runtime/debuglog.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"

#include <cstring>
#include <new>
#include <string>
#include <unordered_map>

namespace Library {
namespace LiveRules {

namespace {

// A watched file's last write time and size, as Find_First gives them.
struct Stamp
{
	bool Known = false;
	unsigned Time[2] = {};
	unsigned Size = 0;
};

std::unordered_map<CCINIClass const *, std::string> rulesFiles; // Note_Rules_File
Stamp rulesStamp;
Stamp artStamp;
unsigned lastCheck = 0;
bool checkedOnce = false;
bool settling = false; // a change seen, the reload waiting for the file to rest
unsigned settleUntil = 0;
bool keyAsked = false;

constexpr unsigned CheckEvery = 1000; // ms between looks at the files
constexpr unsigned CheckSettling = 250; // ms between looks while one settles
constexpr unsigned SettleTime = 500; // ms a changed file must rest

char const ArtFile[] = "ARTMD.INI";

// Whether the file's time or size differs from `stamp` (false the first
// time, and while the file is missing: an editor may delete and write it
// again); `stamp` takes the file's.
bool Changed(char const * name, Stamp & stamp)
{
	Platform::FindData data;
	void * const handle = Platform::Find_First(name, &data);
	if (handle == Platform::Find_Invalid()) {
		return false;
	}
	Platform::Find_Close(handle);
	bool const changed = stamp.Known
		&& (data.LastWriteTime[0] != stamp.Time[0] || data.LastWriteTime[1] != stamp.Time[1] || data.FileSizeLow != stamp.Size);
	stamp.Known = true;
	stamp.Time[0] = data.LastWriteTime[0];
	stamp.Time[1] = data.LastWriteTime[1];
	stamp.Size = data.FileSizeLow;
	return changed;
}

// A white line in the game's message list.
void Show(char16_t const * text)
{
	if (RulesClass::Instance == nullptr) {
		return;
	}
	int scheme = ColorScheme::FindIndex("White", 0x35);
	if (scheme < 0) {
		scheme = 0;
	}
	int const timeout = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MessageDelay, 900.0));
	MessageListClass::Instance.AddMessage(nullptr, 0, text, scheme, 0x4046, timeout, false);
}

// `file`'s INI read into a new object and handed to Read_File (nothing
// when the file is not there).
void Read_Rules_Of(char const * name)
{
	CCFileClass file(name);
	if (!file.Exists(false)) {
		return;
	}
	CCINIClass ini;
	ini.ReadCCFile(&file, false, false);
	RulesClass::Instance->Read_File(&ini);
}

// A campaign mission's own INI: the map's name without its folder and
// extension (no more than 27 characters, as the scenario's read takes
// it), with ".INI".
void Mission_INI_Name(char const * map, char * out, std::size_t size)
{
	char const * start = map;
	for (char const * c = map; *c != '\0'; ++c) {
		if (*c == '\\' || *c == '/' || *c == ':') {
			start = c + 1;
		}
	}
	char const * end = std::strrchr(start, '.');
	if (end == nullptr) {
		end = start + std::strlen(start);
	}
	std::size_t length = static_cast<std::size_t>(end - start);
	if (length > 0x1B) {
		length = 0x1B;
	}
	if (length + 5 > size) {
		length = size > 5 ? size - 5 : 0;
	}
	std::memcpy(out, start, length);
	std::memcpy(out + length, ".INI", 5);
}

// The "Reload rules" key.
class ReloadRulesCommand : public CommandClass
{
public:
	ReloadRulesCommand() {}
	virtual ~ReloadRulesCommand() {}

	virtual char const * GetName() const
	{
		return "ReloadRules";
	}
	virtual WideChar const * GetUIName() const
	{
		return u"Reload rules";
	}
	virtual WideChar const * GetUICategory() const
	{
		return StringTable::LoadString("TXT_INTERFACE", nullptr, "liverules.cpp", 0);
	}
	virtual WideChar const * GetUIDescription() const
	{
		return u"Reads the rules and art files again (LiveRules plugin).";
	}
	virtual void Execute(unsigned) const
	{
		keyAsked = true;
	}
};

} // namespace

void Reset()
{
	rulesStamp = Stamp{};
	artStamp = Stamp{};
	lastCheck = 0;
	checkedOnce = false;
	settling = false;
	settleUntil = 0;
	keyAsked = false;
}

void Note_Rules_File(CCINIClass const * ini, char const * name)
{
	if (!Active(Id::LiveRules) || ini == nullptr || name == nullptr) {
		return;
	}
	rulesFiles[ini] = name;
	// The files as the game read them at start: a change before the first
	// game is seen in its first frame (a rules file not chosen in the end
	// costs one reload there).
	Changed(name, rulesStamp);
	Changed(ArtFile, artStamp);
}

char const * Rules_File()
{
	if (CCINIClass::INI_Rules != nullptr) {
		auto const found = rulesFiles.find(CCINIClass::INI_Rules);
		if (found != rulesFiles.end()) {
			return found->second.c_str();
		}
	}
	return "RULESMD.INI";
}

bool Reload(bool quiet)
{
	if (!Active(Id::LiveRules)) {
		return false;
	}
	ScenarioClass * const scenario = ScenarioClass::Instance;
	RulesClass * const game = RulesClass::Instance;
	CCINIClass * const rules = CCINIClass::INI_Rules;
	if (!Game::IsActive || scenario == nullptr || game == nullptr || rules == nullptr) {
		return false;
	}
	SessionClass & session = SessionClass::Instance;
	int const mode = session.GameMode;
	if (mode != static_cast<int>(GameMode::Campaign) && mode != static_cast<int>(GameMode::Skirmish)) {
		if (!quiet) {
			Show(u"LiveRules: rules are not reloaded in a network game.");
		}
		return false;
	}

	// The rules file and the art file, from the disk again.
	rules->Clear(nullptr, nullptr);
	{
		CCFileClass file(Rules_File());
		rules->ReadCCFile(&file, false, false);
	}
	Gamma1::Read_Includes(rules);
	CCINIClass::INI_Art.Clear(nullptr, nullptr);
	{
		CCFileClass file(ArtFile);
		CCINIClass::INI_Art.ReadCCFile(&file, false, false);
	}

	// The reads a scenario's start makes, in its order.
	game->Read_File(rules);
	{
		CCFileClass file("LANGRULE.INI");
		if (file.Exists(false)) {
			CCINIClass language;
			if (language.ReadCCFile(&file, true, false) <= 1) {
				game->Read_File(&language);
			}
		}
	}
	if (mode != static_cast<int>(GameMode::Campaign) && session.MPGameMode != nullptr) {
		game->Read_File(session.MPGameMode->GetINI());
	}
	if (mode == static_cast<int>(GameMode::Campaign)) {
		char own[0x20];
		Mission_INI_Name(scenario->FileName, own, sizeof own);
		Read_Rules_Of(own);
	}
	Read_Rules_Of(scenario->FileName);
	if (mode == static_cast<int>(GameMode::Skirmish) && ScenarioClass::ReadSkirmishRules) {
		Read_Rules_Of("TMCJ4F.INI");
	}

	Debug::Log("LiveRules: %s and %s read again at frame %d\n", Rules_File(), ArtFile, Unsorted::CurrentFrame);
	if (!quiet) {
		Show(u"LiveRules: rules reloaded.");
	}
	return true;
}

void Frame()
{
	if (!Active(Id::LiveRules)) {
		return;
	}
	unsigned const now = Platform_TimeGetTime();
	if (keyAsked) {
		keyAsked = false;
		settling = false;
		Reload(false);
		Changed(Rules_File(), rulesStamp);
		Changed(ArtFile, artStamp);
		lastCheck = now;
		checkedOnce = true;
		return;
	}
	if (checkedOnce && now - lastCheck < (settling ? CheckSettling : CheckEvery)) {
		return;
	}
	checkedOnce = true;
	lastCheck = now;
	bool changed = Changed(Rules_File(), rulesStamp);
	changed = Changed(ArtFile, artStamp) || changed;
	if (changed) {
		settling = true;
		settleUntil = now + SettleTime;
		return;
	}
	if (settling && static_cast<int>(now - settleUntil) >= 0) {
		settling = false;
		Reload(false);
	}
}

void Add_Commands()
{
	if (!Active(Id::LiveRules)) {
		return;
	}
	CommandClass * const command = new (std::nothrow) ReloadRulesCommand;
	if (command != nullptr) {
		CommandClass::Array.AddItem(command);
	}
}

} // namespace LiveRules
} // namespace Library
