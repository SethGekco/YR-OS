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
#include "techno/technoclass.h"
#include "text/stringtable.h"
#include "types/technotypeclass.h"

#include <cctype>
#include <cstring>
#include <new>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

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
Stamp liveStamp;
int lastFrame = -1;       // the frame Frame saw last (a smaller one: a new game)
bool liveApplied = false; // the live file read in this game
std::string report;       // Last_Report
unsigned lastCheck = 0;
bool checkedOnce = false;
bool settling = false; // a change seen, the reload waiting for the file to rest
unsigned settleUntil = 0;
bool keyAsked = false;

constexpr unsigned CheckEvery = 1000; // ms between looks at the files
constexpr unsigned CheckSettling = 250; // ms between looks while one settles
constexpr unsigned SettleTime = 500; // ms a changed file must rest

char const ArtFile[] = "ARTMD.INI";
char const LiveFile[] = "OPENYR-LIVE.INI";

// Every key's value, by "SECTION]KEY" in capitals (`prefix` before it:
// the art file's keys apart from the rules').
using Values = std::unordered_map<std::string, std::string>;

// The live file's values as the last reload read them.
Values & lastLive()
{
	static Values values;
	return values;
}

std::string Upper(char const * text)
{
	std::string out = text != nullptr ? text : "";
	for (char & c : out) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return out;
}

std::string Key_Of(char const * prefix, char const * section, char const * key)
{
	return prefix + Upper(section) + "]" + Upper(key);
}

// The live file's own settings ([LiveRules]): not a change of the game.
bool Own_Section(char const * name)
{
	return Upper(name) == "LIVERULES";
}

void Collect(INIClass & ini, char const * prefix, Values & out)
{
	for (INIClass::INISection * section = ini.Sections.First(); section != nullptr && section->IsValid();
		 section = section->Next()) {
		if (Own_Section(section->Name)) {
			continue;
		}
		for (INIClass::INIEntry * entry = section->Entries.First(); entry != nullptr && entry->IsValid();
			 entry = entry->Next()) {
			out[Key_Of(prefix, section->Name, entry->Key)] = entry->Value != nullptr ? entry->Value : "";
		}
	}
}

// The changes from `before` to `after`, in the order of the INIs' lines:
// "[Section] Key=Value" (from the art file: " (art)" after it), then the
// keys gone ("[SECTION] KEY removed (value kept)": nothing reads a key
// that is not there, so the game keeps the value it had).
void Changes(Values const & before, Values const & after, INIClass * const * inis, char const * const * prefixes,
	int count, std::vector<std::string> & out)
{
	std::unordered_set<std::string> seen;
	for (int i = 0; i < count; ++i) {
		if (inis[i] == nullptr) {
			continue;
		}
		for (INIClass::INISection * section = inis[i]->Sections.First(); section != nullptr && section->IsValid();
			 section = section->Next()) {
			if (Own_Section(section->Name)) {
				continue;
			}
			for (INIClass::INIEntry * entry = section->Entries.First(); entry != nullptr && entry->IsValid();
				 entry = entry->Next()) {
				std::string const key = Key_Of(prefixes[i], section->Name, entry->Key);
				if (!seen.insert(key).second) {
					continue;
				}
				Values::const_iterator const now = after.find(key);
				Values::const_iterator const was = before.find(key);
				if (now == after.end() || (was != before.end() && was->second == now->second)) {
					continue;
				}
				std::string line = std::string("[") + section->Name + "] " + entry->Key + "=" + now->second;
				if (prefixes[i][0] != '\0') {
					line += " (art)";
				}
				out.push_back(line);
			}
		}
	}
	for (Values::const_iterator was = before.begin(); was != before.end(); ++was) {
		if (after.find(was->first) == after.end()) {
			std::string const & key = was->first;
			std::size_t const bracket = key.find(']');
			std::size_t const start = key.compare(0, 4, "ART:") == 0 ? 4 : 0;
			out.push_back("[" + key.substr(start, bracket - start) + "] " + key.substr(bracket + 1) + " removed (value kept)");
		}
	}
}

// Each techno type's Strength= now, for the types of the objects on the map.
void Note_Strengths(std::unordered_map<TechnoTypeClass const *, int> & out)
{
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		TechnoClass const * const techno = TechnoClass::Array.Items[i];
		TechnoTypeClass const * const type = techno != nullptr ? techno->GetTechnoType() : nullptr;
		if (type != nullptr) {
			out.emplace(type, type->Strength);
		}
	}
}

// An object whose type's Strength= changed keeps its share of it: health
// and estimated health scaled by new / old (at least 1 point while alive,
// no more than the new strength). With `share` false the points stay,
// no more than the new strength.
void Keep_Health_Shares(std::unordered_map<TechnoTypeClass const *, int> const & strengths, bool share)
{
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i];
		TechnoTypeClass const * const type = techno != nullptr ? techno->GetTechnoType() : nullptr;
		if (type == nullptr) {
			continue;
		}
		std::unordered_map<TechnoTypeClass const *, int>::const_iterator const found = strengths.find(type);
		int const old = found != strengths.end() ? found->second : 0;
		int const now = type->Strength;
		if (old <= 0 || now <= 0 || old == now || techno->Health <= 0) {
			continue;
		}
		long long health = share ? static_cast<long long>(techno->Health) * now / old : techno->Health;
		health = health < 1 ? 1 : (health > now ? now : health);
		long long estimate = share ? static_cast<long long>(techno->EstimatedHealth) * now / old : techno->EstimatedHealth;
		estimate = estimate > now ? now : estimate;
		techno->Health = static_cast<int>(health);
		techno->EstimatedHealth = static_cast<int>(estimate);
	}
}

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
	liveStamp = Stamp{};
	lastFrame = -1;
	liveApplied = false;
	report.clear();
	lastLive().clear();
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
	Changed(LiveFile, liveStamp);
}

char const * Last_Report()
{
	return report.c_str();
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

	// What the game has now: every key of the rules, art and live files,
	// and the strengths of the types on the map.
	Values before;
	Collect(*rules, "", before);
	Collect(CCINIClass::INI_Art, "ART:", before);
	for (Values::const_iterator live = lastLive().begin(); live != lastLive().end(); ++live) {
		before[live->first] = live->second;
	}
	std::unordered_map<TechnoTypeClass const *, int> strengths;
	Note_Strengths(strengths);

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

	// The live file last: a modder's changes over everything.
	CCINIClass live;
	bool keepHealth = true;
	{
		CCFileClass file(LiveFile);
		if (file.Exists(false)) {
			live.ReadCCFile(&file, false, false);
			game->Read_File(&live);
			keepHealth = live.ReadBool("LiveRules", "KeepHealthShare", true);
		}
	}
	Keep_Health_Shares(strengths, keepHealth);

	// What changed.
	Values after;
	Collect(*rules, "", after);
	Collect(CCINIClass::INI_Art, "ART:", after);
	Values liveValues;
	Collect(live, "", liveValues);
	for (Values::const_iterator value = liveValues.begin(); value != liveValues.end(); ++value) {
		after[value->first] = value->second;
	}
	lastLive() = liveValues;
	INIClass * const inis[] = {rules, &CCINIClass::INI_Art, &live};
	char const * const prefixes[] = {"", "ART:", ""};
	std::vector<std::string> changes;
	Changes(before, after, inis, prefixes, 3, changes);

	Debug::Log("LiveRules: %s, %s and %s read again at frame %d: %d changes\n", Rules_File(), ArtFile, LiveFile,
		Unsorted::CurrentFrame, static_cast<int>(changes.size()));
	for (std::size_t i = 0; i < changes.size() && i < 200; ++i) {
		Debug::Log("LiveRules:   %s\n", changes[i].c_str());
	}
	if (changes.empty()) {
		report = "LiveRules: rules reloaded, nothing changed.";
	} else {
		report = "LiveRules: rules reloaded, " + std::to_string(changes.size())
			+ (changes.size() == 1 ? " change: " : " changes: ");
		for (std::size_t i = 0; i < changes.size() && i < 3; ++i) {
			report += (i == 0 ? "" : ", ") + changes[i];
		}
		if (changes.size() > 3) {
			report += ", ...";
		}
		if (report.size() > 150) {
			report.resize(147);
			report += "...";
		}
	}
	if (!quiet) {
		std::u16string text;
		for (char const c : report) {
			text += static_cast<char16_t>(static_cast<unsigned char>(c));
		}
		Show(text.c_str());
	}
	return true;
}

void Frame()
{
	if (!Active(Id::LiveRules)) {
		return;
	}
	unsigned const now = Platform_TimeGetTime();
	// A new game (the frame went back, or jumped ahead as a saved game's
	// does): the live file, when there is one, read at its first frame,
	// its keys all named.
	if (Unsorted::CurrentFrame < lastFrame || Unsorted::CurrentFrame > lastFrame + 30) {
		liveApplied = false;
		lastLive().clear();
	}
	lastFrame = Unsorted::CurrentFrame;
	if (!liveApplied && Game::IsActive) {
		liveApplied = true;
		CCFileClass file(LiveFile);
		if (file.Exists(false)) {
			Reload(false);
			Changed(Rules_File(), rulesStamp);
			Changed(ArtFile, artStamp);
			Changed(LiveFile, liveStamp);
			lastCheck = now;
			checkedOnce = true;
			return;
		}
	}
	if (keyAsked) {
		keyAsked = false;
		settling = false;
		Reload(false);
		Changed(Rules_File(), rulesStamp);
		Changed(ArtFile, artStamp);
		Changed(LiveFile, liveStamp);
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
	changed = Changed(LiveFile, liveStamp) || changed;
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
