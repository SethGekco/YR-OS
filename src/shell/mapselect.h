#pragma once

#include "core/basicstructures.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"
#include "runtime/wstring.h"
#include "shell/menusound.h"
#include "shell/msengine.h"

class INIClass;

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
// derives from the shell's engine, shell/msengine.h). Only the members
// the converted functions touch are laid out; the rest are placeholders.
// The executable's constructors (0x5ADD10, 0x5ADE20) and its other members
// are not converted: this constructor makes the members as they are
// declared.
class MapSelect : public MSEngine
{
public:
	MapSelect() = default;

	// Slot 0 (the deleting destructor 0x5AE5A0): PendingName, then Data
	// (0x5CEE60), then the engine (0x5D1B30).
	~MapSelect() override;

	// Slot 2: with a PendingName that is not null and PendingTimer started
	// (StartTime not -1), the system clock is asked for the time
	// (SystemTimer::GetTime) and the answer dropped: what the timer test
	// guarded is compiled out. Nothing else.
	void Process() override;

	unsigned char Unknown_48[8] = {}; // +0x48 (?) not read here
	MapSelectData Data;               // +0x50
	unsigned char Unknown_AC[0x1C] = {}; // +0xAC (?) not read here
	// (?) A name and a countdown on the system clock (the clock word at
	// +0xD0), set by a member that is not converted (0x5AE530: the name,
	// the clock's time, the count). Named by behavior.
	Wstring PendingName;              // +0xC8
	CDTimerClass PendingTimer;        // +0xCC StartTime, +0xD0 Clock, +0xD4 TimeLeft
};
