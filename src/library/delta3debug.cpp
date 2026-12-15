// Library Delta 3 (Phobos 0.3 and 0.3.0.1), batch d-8c: the developer
// tools. The hotkeys Display Damage Numbers (with [GlobalControls]
// DebugKeysEnabled=), Frame By Frame and Frame Step (1, 5, 10, 15, 30, 60
// frames), and the notes the sync log gets (0.3.0.1: the scenario's
// random number calls, target, destination and facing changes); delta3.h.
// Dump Object Info's target, AI trigger, production and money are Delta
// 2's (delta2ui.cpp, by Delta_Series()).

#include "library/delta3.h"
#include "library/delta2.h"
#include "library/gamma7.h"
#include "library/library.h"

#include "abstract/abstractclass.h"
#include "aitrigger/aitriggertypeclass.h"
#include "facing/facingclass.h"
#include "factory/factoryclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "object/objectclass.h"
#include "runtime/debuglog.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "techno/technoclass.h"
#include "types/objecttypeclass.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace Library {
namespace Delta3 {

bool Sync_Notes = false;

namespace {

bool DamageNumbers = false; // Display Damage Numbers' toggle
bool FrameByFrame = false;  // Frame By Frame's toggle
int StepsLeft = 0;          // frames Frame Step let through

// The notes: the last ones of each kind, a ring each.
enum NoteKind { RandomNote, RangedNote, TargetNote, DestinationNote, FacingNote };

struct Note
{
	int Frame;
	int Kind;
	void const * Caller;   // a random call's
	void const * Facing;   // a facing change's FacingClass
	int Values[3];         // min, max, result; a facing's new value
	char Who[0x20];        // a target or destination change's techno
	char What[0x20];       // and what it took
};

int const RandomRing = 4096;
int const ChangeRing = 1024;
std::vector<Note> Randoms;
std::vector<Note> Changes;
int RandomNext = 0;
int ChangeNext = 0;
int Hushed = 0; // inside a ranged call: its own draws are not noted

void Push(std::vector<Note> & ring, int & next, int size, Note const & note)
{
	if (static_cast<int>(ring.size()) < size) {
		ring.push_back(note);
		next = static_cast<int>(ring.size()) % size;
		return;
	}
	ring[next] = note;
	next = (next + 1) % size;
}

// "TYPE #unique" of an object, the kind and number of anything else.
void Name_Of(AbstractClass const * thing, char * out, std::size_t size)
{
	if (thing == nullptr) {
		std::snprintf(out, size, "none");
		return;
	}
	if ((thing->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) != 0) {
		ObjectTypeClass const * const type = static_cast<ObjectClass const *>(thing)->GetType();
		std::snprintf(out, size, "%s #%d", type != nullptr ? type->ID : "?", thing->UniqueID);
		return;
	}
	std::snprintf(out, size, "kind %d #%d", static_cast<int>(thing->WhatAmI()), thing->UniqueID);
}

} // namespace

// The hotkeys' commands.
void Toggle_Damage_Numbers()
{
	if (!In_Series() || !Delta2::Debug_Keys_Enabled()) {
		return;
	}
	DamageNumbers = !DamageNumbers;
}

void Toggle_Frame_By_Frame()
{
	if (!In_Series()) {
		return;
	}
	FrameByFrame = !FrameByFrame;
	StepsLeft = 0;
}

void Step(int frames)
{
	if (In_Series() && FrameByFrame) {
		StepsLeft += frames;
	}
}

void Step_1()
{
	Step(1);
}
void Step_5()
{
	Step(5);
}
void Step_10()
{
	Step(10);
}
void Step_15()
{
	Step(15);
}
void Step_30()
{
	Step(30);
}
void Step_60()
{
	Step(60);
}

void Read_Debug_Rules(CCINIClass * ini)
{
	if (ini == nullptr || ini != CCINIClass::INI_Rules) {
		return;
	}
	// Noted only where a sync log can be written: a network game.
	int const mode = SessionClass::Instance.GameMode;
	Sync_Notes = In_Series() && mode != 0 && mode != 5;
}

void Add_Debug_Commands()
{
	if (!In_Series()) {
		return;
	}
	Delta2::Add_Command("DisplayDamageNumbers", "TXT_DISPLAY_DAMAGE", u"Display Damage Numbers", "TXT_DISPLAY_DAMAGE_DESC",
		u"Shows the damage dealt to units and buildings.", Toggle_Damage_Numbers);
	Delta2::Add_Command("FrameByFrame", "TXT_FRAME_BY_FRAME", u"Frame By Frame", "TXT_FRAME_BY_FRAME_DESC",
		u"Runs the game a frame at a time (Frame Step moves it on).", Toggle_Frame_By_Frame);
	static struct {
		char const * Name;
		char const * Label;
		WideChar const * Text;
		void (*Run)();
	} const steps[] = {
		{"FrameStep1", "TXT_FRAME_STEP_1", u"Frame Step 1", Step_1},
		{"FrameStep5", "TXT_FRAME_STEP_5", u"Frame Step 5", Step_5},
		{"FrameStep10", "TXT_FRAME_STEP_10", u"Frame Step 10", Step_10},
		{"FrameStep15", "TXT_FRAME_STEP_15", u"Frame Step 15", Step_15},
		{"FrameStep30", "TXT_FRAME_STEP_30", u"Frame Step 30", Step_30},
		{"FrameStep60", "TXT_FRAME_STEP_60", u"Frame Step 60", Step_60},
	};
	for (auto const & step : steps) {
		Delta2::Add_Command(step.Name, step.Label, step.Text, "TXT_FRAME_STEP_DESC",
			u"Moves a game in Frame By Frame mode on by that many frames.", step.Run);
	}
}

bool Damage_Numbers()
{
	return In_Series() && DamageNumbers;
}

void Note_Damage(ObjectClass const * object, int amount, bool shield)
{
	if (!Damage_Numbers() || object == nullptr || amount == 0
		|| (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return;
	}
	CoordStruct where;
	object->GetCoords(&where);
	// Damage red (blue against a shield), healing green (cyan).
	unsigned char const red = amount > 0 && !shield ? 255 : 0;
	unsigned char const green = amount > 0 ? 0 : 255;
	unsigned char const blue = shield ? 255 : 0;
	Gamma7::Add_Number_Text(where.X, where.Y, where.Z, amount < 0 ? -amount : amount, red, green, blue);
}

bool Frame_Held()
{
	if (!In_Series() || !FrameByFrame) {
		return false;
	}
	int const mode = SessionClass::Instance.GameMode;
	if (mode != 0 && mode != 5) {
		return false; // a network game is not held (sync)
	}
	if (StepsLeft > 0) {
		--StepsLeft;
		return false;
	}
	return true;
}

void Note_Random(Randomizer const * from, void const * caller, int min, int max, int result, bool ranged)
{
	if (!Sync_Notes || (Hushed > 0 && !ranged) || ScenarioClass::Instance == nullptr
		|| from != &ScenarioClass::Instance->Random) {
		return;
	}
	Note note{};
	note.Frame = Unsorted::CurrentFrame;
	note.Kind = ranged ? RangedNote : RandomNote;
	note.Caller = caller;
	note.Values[0] = min;
	note.Values[1] = max;
	note.Values[2] = result;
	Push(Randoms, RandomNext, RandomRing, note);
}

void Note_Target(TechnoClass const * techno, AbstractClass const * target, bool destination)
{
	if (!Sync_Notes || techno == nullptr) {
		return;
	}
	Note note{};
	note.Frame = Unsorted::CurrentFrame;
	note.Kind = destination ? DestinationNote : TargetNote;
	Name_Of(techno, note.Who, sizeof(note.Who));
	Name_Of(target, note.What, sizeof(note.What));
	Push(Changes, ChangeNext, ChangeRing, note);
}

void Note_Facing(FacingClass const * facing, int value)
{
	if (!Sync_Notes || facing == nullptr) {
		return;
	}
	Note note{};
	note.Frame = Unsorted::CurrentFrame;
	note.Kind = FacingNote;
	note.Facing = facing;
	note.Values[0] = value;
	Push(Changes, ChangeNext, ChangeRing, note);
}

void Hush_Randoms(bool on)
{
	Hushed += on ? 1 : -1;
	if (Hushed < 0) {
		Hushed = 0;
	}
}

int Sync_Note_Count(bool randoms)
{
	return static_cast<int>(randoms ? Randoms.size() : Changes.size());
}

void Print_Sync_Notes(void (*print)(void * context, char const * line), void * context)
{
	if (!Sync_Notes || print == nullptr) {
		return;
	}
	char line[0x100];
	int const randoms = static_cast<int>(Randoms.size());
	std::snprintf(line, sizeof(line), "\n>>>> PHOBOS: RANDOM NUMBER CALLS (the last %d, oldest first) <<<<\n", randoms);
	print(context, line);
	for (int i = 0; i < randoms; ++i) {
		Note const & note = Randoms[(RandomNext + i) % randoms];
		if (note.Kind == RangedNote) {
			std::snprintf(line, sizeof(line), "Frame %d: Ranged(%d, %d) = %d from %p\n", note.Frame, note.Values[0],
				note.Values[1], note.Values[2], note.Caller);
		} else {
			std::snprintf(line, sizeof(line), "Frame %d: Random() = %d from %p\n", note.Frame, note.Values[2], note.Caller);
		}
		print(context, line);
	}
	int const changes = static_cast<int>(Changes.size());
	std::snprintf(line, sizeof(line),
		"\n>>>> PHOBOS: TARGET, DESTINATION AND FACING CHANGES (the last %d, oldest first) <<<<\n", changes);
	print(context, line);
	for (int i = 0; i < changes; ++i) {
		Note const & note = Changes[(ChangeNext + i) % changes];
		if (note.Kind == FacingNote) {
			// The facing's techno, when one still has it.
			char who[0x30];
			std::snprintf(who, sizeof(who), "%p", note.Facing);
			for (int t = 0; t < TechnoClass::Array.Count; ++t) {
				TechnoClass const * const techno = TechnoClass::Array.Items[t];
				if (&techno->PrimaryFacing == note.Facing || &techno->SecondaryFacing == note.Facing) {
					Name_Of(techno, who, sizeof(who));
					if (&techno->SecondaryFacing == note.Facing) {
						std::strncat(who, " turret", sizeof(who) - std::strlen(who) - 1);
					}
					break;
				}
			}
			std::snprintf(line, sizeof(line), "Frame %d: %s faces %d\n", note.Frame, who, note.Values[0]);
		} else {
			std::snprintf(line, sizeof(line), "Frame %d: %s %s %s\n", note.Frame, note.Who,
				note.Kind == TargetNote ? "targets" : "heads for", note.What);
		}
		print(context, line);
	}
}

namespace {

// The lines Dump_More writes: to the log and, a line feed between, to
// `Out` as far as it goes.
struct Lines
{
	char * Out;
	unsigned Size;
	unsigned Used;
	int Count;
};

void Say_Line(Lines & lines, char const * format, ...) __attribute__((format(printf, 2, 3)));

void Say_Line(Lines & lines, char const * format, ...)
{
	char line[0x100];
	va_list args;
	va_start(args, format);
	std::vsnprintf(line, sizeof(line), format, args);
	va_end(args);
	Debug::Log("  %s\n", line);
	if (lines.Out != nullptr && lines.Used < lines.Size) {
		int const wrote = std::snprintf(lines.Out + lines.Used, lines.Size - lines.Used, "%s%s",
			lines.Count > 0 ? "\n" : "", line);
		if (wrote > 0) {
			lines.Used += static_cast<unsigned>(wrote);
			if (lines.Used > lines.Size) {
				lines.Used = lines.Size;
			}
		}
	}
	++lines.Count;
}

} // namespace

int Dump_More(TechnoClass const * techno, char * out, unsigned size)
{
	Lines lines{out, size, 0u, 0};
	if (out != nullptr && size > 0) {
		out[0] = '\0';
	}
	if (!In_Series() || techno == nullptr) {
		return 0;
	}
	// The target: what it is, its health and cell.
	AbstractClass const * const target = techno->Target;
	if (target != nullptr) {
		char name[0x30];
		Name_Of(target, name, sizeof(name));
		CoordStruct buffer;
		CoordStruct const * const at = target->GetCoords(&buffer);
		if ((target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) != 0) {
			ObjectClass const * const object = static_cast<ObjectClass const *>(target);
			ObjectTypeClass const * const type = object->GetType();
			Say_Line(lines, "target %s, health %d of %d, cell %d,%d", name, object->Health,
				type != nullptr ? type->Strength : 0, at->X / 256, at->Y / 256);
		} else {
			Say_Line(lines, "target %s, cell %d,%d", name, at->X / 256, at->Y / 256);
		}
	} else {
		Say_Line(lines, "target none");
	}
	// The team and the AI triggers that name its type.
	if ((techno->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0) {
		TeamClass const * const team = static_cast<FootClass const *>(techno)->Team;
		if (team != nullptr && team->Type != nullptr) {
			std::string triggers;
			for (int i = 0; i < AITriggerTypeClass::Array.Count; ++i) {
				AITriggerTypeClass const * const trigger = AITriggerTypeClass::Array.Items[i];
				if (trigger != nullptr && (trigger->Team1 == team->Type || trigger->Team2 == team->Type)) {
					if (!triggers.empty()) {
						triggers += ", ";
					}
					triggers += trigger->ID;
				}
			}
			Say_Line(lines, "team %s, AI triggers %s", team->Type->ID, triggers.empty() ? "none" : triggers.c_str());
		} else {
			Say_Line(lines, "team none");
		}
	}
	// The owner's production and money.
	HouseClass * const owner = techno->Owner;
	if (owner != nullptr) {
		int factories = 0;
		for (int i = 0; i < FactoryClass::Array.Count; ++i) {
			FactoryClass const * const factory = FactoryClass::Array.Items[i];
			if (factory == nullptr || factory->Owner != owner) {
				continue;
			}
			TechnoClass const * const made = factory->Object;
			ObjectTypeClass const * const type = made != nullptr ? made->GetType() : nullptr;
			Say_Line(lines, "producing %s, %d%%%s", type != nullptr ? type->ID : "nothing",
				factory->Production.Value * 100 / 54, factory->OnHold ? " (on hold)" : "");
			++factories;
		}
		if (factories == 0) {
			Say_Line(lines, "producing nothing");
		}
		Say_Line(lines, "money %d, available %ld", owner->Balance, static_cast<long>(owner->Available_Money()));
	}
	return lines.Count;
}

void Reset_Debug()
{
	DamageNumbers = false;
	FrameByFrame = false;
	StepsLeft = 0;
	Sync_Notes = false;
	Randoms.clear();
	Changes.clear();
	RandomNext = 0;
	ChangeNext = 0;
	Hushed = 0;
}

} // namespace Delta3
} // namespace Library
