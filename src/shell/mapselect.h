#pragma once

#include "core/basicstructures.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"
#include "runtime/wstring.h"
#include "shell/menusound.h"
#include "shell/msengine.h"

class INIClass;
class MSAnim;
class MSFont;
class ScenarioClass;

// The campaign's map selection (wave 23a, dialog pass): MAPSELMD.INI's
// stages, animations and sounds (MSChoice.cpp in the executable) and the
// map selection screen's few converted members. YRpp has none of these;
// the class names are the RTTI's (MapSelect, MapStage, MapSelection,
// MSTextEntry, MSAnimEntry, MSSfxEntry), the data class's and every field
// name are chosen by behavior. The class keys are the RTTI's ("V": class).

// (?) A numbered choice of a stage (RTTI MapSelection, the element of the
// stage's vector; 0xC bytes, no vtable, built in line by MapStage's
// constructor): the value of the key "<n>" and n. Named by behavior.
class MapSelection
{
public:
	Wstring Value;            // +0x00 a copy of the key's value
	unsigned char Number = 0; // +0x04 the key's number, 0 to 255
	// +0x05 to +0x0B are not written.
};

// (?) A line of text of a stage (RTTI MSTextEntry; 0x10 bytes, no vtable)
// from a key "Text1" to "Text7": "<a>,<b>,<c>,<text>". The three numbers
// are not read by anything converted. Named by behavior.
class MSTextEntry
{
public:
	// Every field 0 and Text empty (u"", not null). Then the value's
	// L","-separated tokens: the first three, when not empty, are read as
	// numbers (wcstol) into Field00, Field04 and Field08; a fourth that is
	// not empty becomes Text. Missing tokens keep the defaults.
	explicit MSTextEntry(WideWstring const & value);

	int Field00 = 0;  // +0x00 (?)
	int Field04 = 0;  // +0x04 (?)
	int Field08 = 0;  // +0x08 (?)
	WideWstring Text; // +0x0C
};

// (?) An animation of the map selection screen (RTTI MSAnimEntry; 0x10
// bytes, no vtable) from a numbered key of the "Anims" section:
// "<name>,<a>,<b>,<c>". The numbers are not read by anything converted.
// Named by behavior.
class MSAnimEntry
{
public:
	// Name empty ("", not null) and the numbers 0; then the value's
	// ","-separated tokens: the first, when not empty, becomes Name; the
	// next three, when not empty, are read as numbers (atoi) into Field04,
	// Field08 and Field0C.
	explicit MSAnimEntry(Wstring const & value);

	Wstring Name;    // +0x00
	int Field04 = 0; // +0x04 (?)
	int Field08 = 0; // +0x08 (?)
	int Field0C = 0; // +0x0C (?)
};

// A sound of the map selection screen (RTTI MSSfxEntry; 0x10 bytes): the
// same object as the graphic menus' MenuSound (shell/menusound.h, its
// constructor 0x5D0470, destructor 0x5D0580 and Play 0x5D0590), which
// wave 22b named by behavior. MERGE: one class under the RTTI's name.
class MSSfxEntry : public MenuSound
{
public:
	using MenuSound::MenuSound;
};

// (?) A stage of the campaign map selection (RTTI MapStage; 0x6C bytes,
// no vtable): one section of MAPSELMD.INI. Named fields by the keys they
// come from.
class MapStage
{
public:
	// The fields read from `section` of `ini` (the section's name kept in
	// Name), each through INIClass::ReadString with a null default; a key
	// that is missing or empty leaves its field empty ("" or u"", not
	// null):
	// - "Scenario", "VoiceOver", "MapVQ", "ClickMap" as they are;
	// - "Description" a string table label (StringTable::LoadString,
	//   MSChoice.cpp line 0x1E2);
	// - "Overlays": up to two ","-separated names; OverlayCount is how many
	//   were taken (a token loop that stops at the first empty one);
	//   Quirk kept (Wstring::GetToken leaves the token as it was at the
	//   end, here and in every token list of this file): a missing token
	//   repeats the one before, so a lone overlay is taken twice;
	// - "Text1" to "Text7": each present one widened (FromNarrow) and made
	//   an MSTextEntry, appended to Texts;
	// - "Targets": "<count>,<x>,<y>,...": count points appended to
	//   Targets, each coordinate -1 when its token is empty (a missing
	//   one repeats the token before);
	// - "0" to "255": each present one a MapSelection (the value and the
	//   number) appended to Selections.
	// The vectors grow by 10. A text, point or choice the vector has no
	// room for is dropped (a text or choice not freed: kept).
	MapStage(INIClass & ini, Wstring & section);

	// (?) The choice whose Value is `value` without case (0x5D0190; both
	// lowered, ToLower; a null Value passed over); null for none. No
	// caller. Named by behavior.
	MapSelection * Find_Selection(char const * value) const;

	// (?) A copy of the Value of the first choice numbered `number`
	// (0x5D0240); for none an empty string (the string of a null text,
	// 0x7B4630). No caller. Named by behavior.
	Wstring Selection_Value(unsigned char number) const;

	// Every text (its Text's destructor, then the block) and every choice
	// (its Value's destructor, then the block) freed; then the vectors'
	// storage and the strings, as their own destructors do.
	~MapStage();

	Wstring Name;                                  // +0x00 the section
	Wstring Scenario;                              // +0x04 "Scenario"
	Wstring MapVQ;                                 // +0x08 "MapVQ"
	Wstring VoiceOver;                             // +0x0C "VoiceOver"
	WideWstring Description;                       // +0x10 "Description", looked up
	int OverlayCount = 0;                          // +0x14
	Wstring Overlays[2];                           // +0x18 "Overlays"
	Wstring ClickMap;                              // +0x20 "ClickMap"
	DynamicVectorClass<Point2D> Targets;           // +0x24 vtable 0x7EEB54; Items +0x28, Count +0x34
	DynamicVectorClass<MSTextEntry *> Texts;       // +0x3C vtable 0x7EEB34; Items +0x40, Count +0x4C
	DynamicVectorClass<MapSelection *> Selections; // +0x54 vtable 0x7EEB14; Items +0x58, Count +0x64
};

// (?) The map selection screen's data (no RTTI of its own: the first
// member is a vector; 0x5C bytes, MapSelect +0x50): MAPSELMD.INI's stages,
// the text box, the palette, the animations and the sounds. Named by
// behavior.
class MapSelectData
{
public:
	// The vectors empty with a growth of 10 (the stages' and the
	// animations' cleared through their vtables) and Palette null
	// (ReleaseBuffer). The executable leaves TextRect unset; it is zero
	// here (Clear and Load set it).
	MapSelectData();

	// Clear, then the vectors' storage and Palette freed as their own
	// destructors do.
	~MapSelectData();

	// Clear, then MAPSELMD.INI read (CCFileClass, opened for reading, into
	// a plain INIClass): not loaded, false (logged). Each key "1" to "100"
	// of `section` names a stage's section; the first missing or empty key
	// ends the list; each named one becomes a MapStage appended to Stages
	// (false, logged, when it cannot be made). No stage: false (logged).
	// Then the key "Anims" of `section` names the animations' section;
	// when there is one: its "TextRect" ("x,y,w,h", each part only when
	// its token is not empty) into TextRect, its "Palette" into Palette,
	// and its keys "1" to "100" (the first missing one ending the list)
	// made MSAnimEntry objects appended to Anims. With a sound device
	// (Audio::HasDevice) the key "Sounds" of `section` names the sounds'
	// section: every key of it with a value that is not empty becomes an
	// MSSfxEntry (the key and the value), appended to Sounds unless its
	// name is null (never: MenuSound's name is "" at least). True. Quirks
	// kept: the stages read before a failure stay; an entry the vector has
	// no room for is dropped without being freed.
	bool Load(Wstring & section);

	// Every sound freed (its name's destructor, then the block) and Sounds
	// cleared (slot 3); TextRect 0, 0, 640, 400; every animation freed (its
	// name's destructor, then the block) and Anims cleared; every stage
	// destroyed and freed and Stages cleared. Palette is kept.
	void Clear();

	// (?) The stage whose Name is `name` (compared after both are copied
	// and lowered, Wstring::ToLower), the first one; null for a null
	// `name` or none. Named by behavior.
	MapStage * Find_Stage(Wstring const & name) const;

	// (?) As Find_Stage on the stages' Scenario. Named by behavior.
	MapStage * Find_Scenario(Wstring const & scenario) const;

	// (?) The stage at `index`, null past the last one (Count compared
	// signed). Named by behavior.
	MapStage * Stage_At(unsigned short index) const;

	// (?) The index of `stage` among the stages (Stages' FindItemIndex,
	// slot 4), -1 when it is not there. Named by behavior.
	int Index_Of(MapStage * stage) const;

	// (?) With a sound device (Audio::HasDevice): the sound whose name is
	// `name` (both copied and lowered), the first one; null without a
	// device or when there is none. Unlike the stage lookups a null `name`
	// is compared too (it matches a null name only). Named by behavior.
	MSSfxEntry * Find_Sound(Wstring const & name) const;

	DynamicVectorClass<MapStage *> Stages;    // +0x00 vtable 0x7EEA94; Items +0x04, Count +0x10
	RectangleStruct TextRect{0, 0, 0, 0};     // +0x18 "TextRect"
	Wstring Palette;                          // +0x28 "Palette"
	DynamicVectorClass<MSAnimEntry *> Anims;  // +0x2C vtable 0x7EEA74; Items +0x30, Count +0x3C
	DynamicVectorClass<MSSfxEntry *> Sounds;  // +0x44 vtable 0x7EEA54; Items +0x48, Count +0x54
};

// The campaign's map selection screen (RTTI MapSelect, vtable 0x7EDB4C;
// 0xDC bytes; derives from the shell's engine, shell/msengine.h). The
// executable makes it only on the stack of Map_Selection (0x5ADD10) and
// Next_Mission (0x5ADE20), with the constructor inlined; nothing of the
// screen is ever drawn: Run takes the stage's first choice at once (wave
// 23b, middle range, shell/mapselectrun.cpp).
class MapSelect : public MSEngine
{
public:
	// The constructor inlined in 0x5ADD10 and 0x5ADE20: the engine
	// (0x5D1AA0), Data (0x5CEDD0), PendingName empty (null, 0x7B4620) and
	// PendingTimer's StartTime the system clock's time (SystemTimer::
	// GetTime) with TimeLeft 0 (its clock word is not written), then the
	// vtable. The other fields are not written (zero here).
	MapSelect();

	// Slot 0 (the deleting destructor 0x5AE5A0): PendingName, then Data
	// (0x5CEE60), then the engine (0x5D1B30).
	~MapSelect() override;

	// Slot 2: with a PendingName that is not null and PendingTimer started
	// (StartTime not -1), the system clock is asked for the time
	// (SystemTimer::GetTime) and the answer dropped: what the timer test
	// guarded is compiled out. Nothing else.
	void Process() override;

	// A stub of this build that answers 0 and ignores its one dword
	// argument (0x5AE4F0, `xor eax, eax / ret 4`; no caller and no vtable
	// slot reaches it).
	int Stub_5AE4F0(int);

	// (?) The map selection after a won campaign mission (0x5ADD10, a
	// __thiscall of the scenario: ScenarioClass::Map_Selection to the
	// callers): a screen made (as the constructor), Run with `scenario`,
	// the screen destroyed. When Run fails a message box ("MSG:UnableMapSelect"
	// with a TXT_OK button, MapSel.CPP line 0x86) and null; otherwise the
	// scenario's FileName when it is not empty (logged with its Stage),
	// else null. Named by behavior.
	static char const * Map_Selection(ScenarioClass * scenario);

	// (?) The next mission named by the scenario itself (0x5ADE20: the
	// scenario in ECX, `name` in EDX; Do_Win takes it when SkipMapSelect
	// is set): a screen made, Choose_Next with the scenario and `name`, the
	// screen destroyed. When that fails the message box (line 0x98) and
	// null; otherwise `name` itself. Named by behavior.
	static char const * Next_Mission(ScenarioClass * scenario, char const * name);

	// (?) The stage after the scenario's own, chosen by name (0x5ADF20):
	// false for a null scenario or a null `name`. The side of the player's
	// house type (SideClass::Array at HouseTypeClass SideIndex of the
	// scenario's HumanPlayerHouseTypeIndex) names Data's section (Load);
	// no side, a failed load or no stage at the scenario's Stage (Stage_At)
	// is false (logged; Data cleared after a load). The scenario's file name
	// emptied, then the first choice of that stage whose stage (Find_Stage
	// of the choice) has the Scenario `name` (both compared lowered) gives
	// the scenario that file name and its index as Stage. Data cleared; true
	// when the scenario has a file name. Named by behavior.
	bool Choose_Next(ScenarioClass * scenario, Wstring const & name);

	// (?) The screen's work (0x5AE100): Init with `scenario` (false when
	// it fails); ScenarioClass::WasGameSaved cleared; the stage whose
	// Scenario is the scenario's file name (Find_Scenario) logged; when its
	// MapVQ is not null (never: a stage's strings are at least "") the
	// LOADING theme played and the stage's first choice taken: the stage it
	// names (Find_Stage) gives the scenario its Scenario as the file name
	// and its index as Stage when that Scenario is not empty. Shutdown,
	// true. The executable reads through null or past the vector for no
	// stage for the file name, a stage without choices and a choice that
	// names no stage (FIX MapSelectRunNoStage, MapSelectRunNoChoice,
	// MapSelectNoNextStage: they end the choosing). Named by behavior.
	bool Run(ScenarioClass * scenario);

	// (?) The screen set up (0x5AE220): Unknown_AC, Unknown_B0 and Font
	// cleared; false (logged) for a null scenario or a missing side; Data
	// loaded from the side's section (as Choose_Next; Cleared and false
	// when it fails); the stage of the scenario's file name looked for
	// (none: logged, Shutdown, false); the font made (MSFont(true); none:
	// logged, Shutdown, false); OffsetX and OffsetY centre 640 x 400 on
	// DSurface::Hidden (halved toward zero); TextRect is Data's moved by
	// them; each stage's Description from that stage on (then stages 1, 2,
	// ... by index until Stage_At answers null) wrapped to TextRect's width
	// in a copy that is dropped (Wrap_Text, its answer dropped as well);
	// PendingName emptied, PendingTimer started with no time left (its
	// clock word left as it is: the executable copies an unset stack word
	// there) and Unknown_D8 -1. True. Named by behavior.
	bool Init(ScenarioClass * scenario);

	// (?) The screen's objects released (0x5AE460): Font, Unknown_B0 and
	// Unknown_AC each deleted (slot 0 with 1) when there is one and
	// cleared, then Data cleared. Named by behavior.
	void Shutdown();

	// (?) The sound `name` played (called by nothing): with a name that is
	// not null, the sound Data finds for it (Find_Sound) played
	// (MenuSound::Play). Named by behavior.
	void Play_Sound(Wstring const & name);

	// (?) `name` kept with a countdown of `time` (called by nothing):
	// PendingName a copy of `name`, PendingTimer started now with `time`
	// left (its clock word left as it is: the executable copies an unset
	// stack word there).
	// Named by behavior.
	void Set_Pending(Wstring const & name, int time);

	// (?) `text` wrapped to `width` pixels of `font` (0x5CD850: `text` in
	// ECX, `font` in EDX): 0 for a null text, a null font or a width not
	// above the font's Width. The limit is the width less the font's
	// Width. Line by line: characters are measured (GetCharWidth) up to a
	// 0, '\n' or '@' or until the limit is reached; then the position
	// backs up to a space or line end of that line; when it cannot (a
	// word longer than the line) the word is measured on to a 0, ' ',
	// '\n', '@' or '-'. A line break ("\n") is inserted where the line
	// ends (after the separator found by the forward measure, at the
	// position itself otherwise), the character there made '\n' and
	// passed. The widest line's measure is answered. Quirks kept: when the
	// limit is passed the width of the character after the last one
	// measured is taken off; a line ended by '\n' that is not wider than
	// the limit has its '\n' set again. Named by behavior.
	static int Wrap_Text(WideWstring & text, MSFont * font, int width);

	// (?) The pages of `text` at `height` pixels a page (0x5CDB90; the text
	// in ECX, the font in EDX; no caller): 0 for a null text or font or a
	// height below the font's Height. Else the text is walked line by
	// line: a line's end adds the font's Height, and once that reaches
	// `height` a page is counted, the count starts again and the character
	// there is set to 0x0C (SetChar, which does nothing at the text's end).
	// Quirk kept: the walk never steps past a line break, so a text with
	// one never ends (FIX MapSelectPageTextLineBreak: the break is passed
	// over); only the text's end counts. Named by behavior.
	static int Page_Text(WideWstring & text, MSFont * font, int height);

	int OffsetX = 0;                     // +0x48 (?) the 640 x 400 screen's left on DSurface::Hidden
	int OffsetY = 0;                     // +0x4C (?) its top
	MapSelectData Data;                  // +0x50
	// (?) Two objects deleted through slot 0 by Shutdown; the executable
	// only ever clears them (no store of anything else). Typed as the
	// engine's animations, which are deleted the same way. Named by
	// behavior.
	MSAnim * Unknown_AC = nullptr;       // +0xAC
	MSAnim * Unknown_B0 = nullptr;       // +0xB0
	MSFont * Font = nullptr;             // +0xB4 (?) made by Init
	RectangleStruct TextRect{0, 0, 0, 0}; // +0xB8 (?) Data's TextRect moved by OffsetX, OffsetY
	// (?) A name and a countdown on the system clock (the clock word at
	// +0xD0), set by Set_Pending (0x5AE530). Named by behavior.
	Wstring PendingName;                 // +0xC8
	CDTimerClass PendingTimer;           // +0xCC StartTime, +0xD0 Clock, +0xD4 TimeLeft
	int Unknown_D8 = 0;                  // +0xD8 (?) -1 after Init; read by nothing converted
};
