#include "shell/mapselect.h"

#include "audio/audiocontroller.h"
#include "file/ccfileclass.h"
#include "ini/iniclass.h"
#include "runtime/debuglog.h"
#include "runtime/systemtimer.h"
#include "text/stringtable.h"

// The campaign map selection's data (wave 23a, dialog pass; MSChoice.cpp in
// the executable). See shell/mapselect.h.

namespace {

char const ChoiceFile[] = "D:\\ra2mdpost\\MSChoice.cpp"; // 0x8304E0

// The key `name` of `section` read into `value` with a null default
// (Wstring(char const *) of 0: an empty string): its length above 0. The
// executable builds the default and the key as temporaries around each
// INIClass::ReadString (0x528C00).
bool Read(INIClass & ini, Wstring & section, Wstring & key, Wstring & value)
{
	Wstring none(static_cast<char const *>(nullptr)); // 0x7B4630
	return ini.ReadString(section, key, none, value) > 0;
}

bool Read(INIClass & ini, Wstring & section, char const * name, Wstring & value)
{
	Wstring key(name); // 0x7B4630
	return Read(ini, section, key, value);
}

// The key "<n>".
Wstring Number_Key(int n)
{
	Wstring key;
	key.FromInteger(n); // 0x7B6290
	return key;
}

// The next ","-separated token of `value` from `at` into `token`, the
// position after it answered (Wstring::GetToken, 0x7B5F10, with the
// delimiters at 0x817F70). Quirk kept (GetToken's): at the end the token
// is left as it was, so a missing token repeats the one before.
int Next(Wstring const & value, int at, Wstring & token)
{
	return value.GetToken(at, ",", token);
}

} // namespace

// gamemd 0x5D0290 MSTextEntry::MSTextEntry(WideWstring const &) (?)
MSTextEntry::MSTextEntry(WideWstring const & value) : Text(static_cast<WideChar const *>(nullptr)) // 0x7B66D0
{
	WideChar const delimiters[] = {u',', 0}; // 0x8304FC
	WideWstring token; // 0x7B66C0
	int at = value.GetToken(0, delimiters, token); // 0x7B7A60
	if (token.Length() > 0) {                     // 0x7B71B0
		Field00 = token.ToInteger();              // 0x7B7D80
	}
	at = value.GetToken(at, delimiters, token);
	if (token.Length() > 0) {
		Field04 = token.ToInteger();
	}
	at = value.GetToken(at, delimiters, token);
	if (token.Length() > 0) {
		Field08 = token.ToInteger();
	}
	value.GetToken(at, delimiters, token);
	if (token.Length() > 0) {
		Text = token; // 0x7B68E0
	}
}

// gamemd 0x5D0380 MSAnimEntry::MSAnimEntry(Wstring const &) (?)
MSAnimEntry::MSAnimEntry(Wstring const & value) : Name(static_cast<char const *>(nullptr)) // 0x7B4630
{
	Wstring token; // 0x7B4620
	int at = Next(value, 0, token);
	if (token.Length() > 0) { // 0x7B54B0
		Name = token;         // 0x7B4940
	}
	at = Next(value, at, token);
	if (token.Length() > 0) {
		Field04 = token.ToInteger(); // 0x7B6280
	}
	at = Next(value, at, token);
	if (token.Length() > 0) {
		Field08 = token.ToInteger();
	}
	Next(value, at, token);
	if (token.Length() > 0) {
		Field0C = token.ToInteger();
	}
}

// gamemd 0x5CF8E0 MapStage::MapStage(INIClass &, Wstring &) (?)
MapStage::MapStage(INIClass & ini, Wstring & section)
{
	Wstring value;
	WideWstring wide;
	Wstring unused; // made and destroyed, never used (0x7B4620)
	Name = section; // 0x7B4940

	Scenario = static_cast<char const *>(nullptr); // "" (0x7B48D0)
	if (Read(ini, section, "Scenario", value)) { // 0x81B1BC
		Scenario = value;
	}
	Description = static_cast<WideChar const *>(nullptr); // u"" (0x7B6880)
	if (Read(ini, section, "Description", value)) { // 0x81B1A4
		Description = StringTable::LoadString(value.PeekBuffer(), nullptr, ChoiceFile, 0x1E2); // 0x7B5400, 0x734E60
	}
	VoiceOver = static_cast<char const *>(nullptr);
	if (Read(ini, section, "VoiceOver", value)) { // 0x8304D4
		VoiceOver = value;
	}
	MapVQ = static_cast<char const *>(nullptr);
	if (Read(ini, section, "MapVQ", value)) { // 0x8304CC
		MapVQ = value;
	}

	OverlayCount = 0;
	for (Wstring & overlay : Overlays) {
		overlay = static_cast<char const *>(nullptr);
	}
	if (Read(ini, section, "Overlays", value)) { // 0x8304C0
		int count = 0;
		Wstring token;
		int at = Next(value, 0, token);
		if (token.Length() > 0) {
			while (count < 2) {
				Overlays[count] = token;
				at = Next(value, at, token);
				++count;
				if (token.Length() == 0) {
					break;
				}
			}
		}
		OverlayCount = count;
	}

	ClickMap = static_cast<char const *>(nullptr);
	if (Read(ini, section, "ClickMap", value)) { // 0x8304B4
		ClickMap = value;
	}

	for (int n = 1; n < 8; ++n) {
		Wstring const number = Number_Key(n);
		Wstring key = "Text" + number; // 0x8304AC; 0x7B63C0
		if (!Read(ini, section, key, value)) {
			continue;
		}
		WideWstring widened;
		widened.FromNarrow(value); // 0x7B7ED0
		wide = widened;            // 0x7B68E0
		MSTextEntry * const text = new MSTextEntry(wide); // operator new 0x10
		Texts.AddItem(text); // in line: grows by the increment
	}

	if (Read(ini, section, "Targets", value)) { // 0x8304A4
		Wstring token;
		int count = 0;
		int at = Next(value, 0, token);
		if (token.Length() > 0) {
			count = token.ToInteger();
		}
		for (int left = count; left > 0; --left) {
			Point2D point{-1, -1};
			at = Next(value, at, token);
			if (token.Length() > 0) {
				point.X = token.ToInteger();
			}
			at = Next(value, at, token);
			if (token.Length() > 0) {
				point.Y = token.ToInteger();
			}
			Targets.AddItem(point); // +0x28, 8 bytes each
		}
	}

	for (int n = 0; n < 0x100; ++n) {
		Wstring key = Number_Key(n);
		if (!Read(ini, section, key, value)) {
			continue;
		}
		// operator new 0xC; the choice built in line (0x7B4690).
		MapSelection * const choice = new MapSelection{value, static_cast<unsigned char>(n)};
		Selections.AddItem(choice);
	}
}

// gamemd 0x5D0070 MapStage::~MapStage() (?)
MapStage::~MapStage()
{
	for (int i = 0; i < Texts.Count; ++i) {
		MSTextEntry * const text = Texts.Items[i];
		if (text != nullptr) {
			delete text; // ~WideWstring 0x7B6760, 0x7C8B3D
		}
	}
	for (int i = 0; i < Selections.Count; ++i) {
		MapSelection * const choice = Selections.Items[i];
		if (choice != nullptr) {
			delete choice; // ~Wstring 0x7B46F0, 0x7C8B3D
		}
	}
	// The vectors (their storage when owned) and the strings go as the
	// members' destructors, last member first.
}

// gamemd 0x5D0190 MapStage::Find_Selection(char const *) const (?)
MapSelection * MapStage::Find_Selection(char const * value) const
{
	Wstring wanted(value); // 0x7B4630
	wanted.ToLower();      // 0x7B5B30
	for (int i = 0; i < Selections.Count; ++i) { // +0x64
		if (Selections.Items[i]->Value != nullptr) { // +0x58; 0x7B47F0
			Wstring have(Selections.Items[i]->Value); // 0x7B4690
			have.ToLower();
			if (have == wanted) { // 0x7B4780
				return Selections.Items[i];
			}
		}
	}
	return nullptr;
}

// gamemd 0x5D0240 MapStage::Selection_Value(unsigned char) const (?)
Wstring MapStage::Selection_Value(unsigned char number) const
{
	for (int i = 0; i < Selections.Count; ++i) {
		if (Selections.Items[i]->Number == number) { // +0x04
			return Wstring(Selections.Items[i]->Value); // 0x7B4690
		}
	}
	return Wstring(static_cast<char const *>(nullptr)); // 0x7B4630 with 0
}

// gamemd 0x5CEDD0 MapSelectData::MapSelectData() (?)
MapSelectData::MapSelectData()
{
	Stages.Clear();         // slot 3
	Palette.ReleaseBuffer(); // 0x7B5340
	Anims.Clear();          // slot 3
}

// gamemd 0x5CEE60 MapSelectData::~MapSelectData() (?)
MapSelectData::~MapSelectData()
{
	Clear();
}

// gamemd 0x5CF5F0 MapSelectData::Clear() (?)
void MapSelectData::Clear()
{
	for (int i = 0; i < Sounds.Count; ++i) {
		MSSfxEntry * const sound = Sounds.Items[i];
		if (sound != nullptr) {
			delete sound; // the name's ~Wstring 0x7B46F0, 0x7C8B3D
		}
	}
	Sounds.Clear(); // slot 3
	TextRect = RectangleStruct{0, 0, 0x280, 400};
	for (int i = 0; i < Anims.Count; ++i) {
		MSAnimEntry * const anim = Anims.Items[i];
		if (anim != nullptr) {
			delete anim;
		}
	}
	Anims.Clear();
	for (int i = 0; i < Stages.Count; ++i) {
		MapStage * const stage = Stages.Items[i];
		if (stage != nullptr) {
			delete stage; // 0x5D0070, 0x7C8B3D
		}
	}
	Stages.Clear();
}

// gamemd 0x5CEEF0 MapSelectData::Load(Wstring &) (?)
bool MapSelectData::Load(Wstring & section)
{
	CCFileClass file; // 0x473A80
	// A plain INIClass (vtable 0x7EA5F4), its constructor in line.
	INIClass ini;
	Wstring list;  // the animations' section, then the sounds'
	Wstring value;
	Clear();
	file.SetFileName("MAPSELMD.INI"); // slot 2; 0x830370
	file.Open(FileAccessMode::Read);  // slot 7
	if (!ini.Load(file, false)) { // 0x525A10
		Debug::Log("Failed to load MAPSELMD.INI\n"); // 0x830350
		return false;
	}
	// The executable logs "MapSelect: Failed to create stage %s" and fails
	// when operator new answers null; it cannot here.
	for (int n = 1; n <= 100; ++n) {
		Wstring key = Number_Key(n);
		if (!Read(ini, section, key, value)) {
			break;
		}
		MapStage * const stage = new MapStage(ini, value); // operator new 0x6C
		Stages.AddItem(stage);
	}
	if (Stages.Count == 0) {
		Debug::Log("MapSelect: There isn't any stages!\n"); // 0x830304
		return false;
	}

	if (Read(ini, section, "Anims", list)) { // 0x8302FC
		if (Read(ini, list, "TextRect", value)) { // 0x8302F0
			Wstring token;
			int at = Next(value, 0, token);
			if (token.Length() > 0) {
				TextRect.X = token.ToInteger(); // +0x18
			}
			at = Next(value, at, token);
			if (token.Length() > 0) {
				TextRect.Y = token.ToInteger(); // +0x1C
			}
			at = Next(value, at, token);
			if (token.Length() > 0) {
				TextRect.Width = token.ToInteger(); // +0x20
			}
			Next(value, at, token);
			if (token.Length() > 0) {
				TextRect.Height = token.ToInteger(); // +0x24
			}
		}
		if (Read(ini, list, "Palette", value)) { // 0x824254
			Palette = value; // +0x28
		}
		// As for the stages, "Failed to create anim %s" for a null block.
		for (int n = 1; n <= 100; ++n) {
			Wstring key = Number_Key(n);
			if (!Read(ini, list, key, value)) {
				break;
			}
			MSAnimEntry * const anim = new MSAnimEntry(value); // operator new 0x10
			Anims.AddItem(anim);
		}
	}

	if (Audio::HasDevice()) { // 0x407000
		Wstring name; // 0x7B4620
		if (Read(ini, section, "Sounds", list)) { // 0x8302CC
			for (int i = 0; i < ini.GetKeyCount(list); ++i) { // 0x526A30
				name = ini.GetKeyName(list, i);                // 0x526D90, 0x7B4940
				if (!(name != static_cast<char const *>(nullptr))) { // 0x7B47F0
					continue;
				}
				if (!Read(ini, list, name, value)) {
					continue;
				}
				MSSfxEntry * const sound = new MSSfxEntry(name, value); // operator new 0x10; 0x5D0470
				if (sound->Name == static_cast<char const *>(nullptr)) { // 0x7B4710
					delete sound;
				} else {
					Sounds.AddItem(sound);
				}
			}
		}
	}
	return true;
}

// gamemd 0x5CF6B0 MapSelectData::Find_Stage(Wstring const &) const (?)
MapStage * MapSelectData::Find_Stage(Wstring const & name) const
{
	if (!(name != static_cast<char const *>(nullptr))) { // 0x7B47F0
		return nullptr;
	}
	for (int i = 0; i < Stages.Count; ++i) {
		Wstring wanted(name); // 0x7B4690
		wanted.ToLower();     // 0x7B5B30
		Wstring have(Stages.Items[i]->Name); // +0x00
		have.ToLower();
		if (wanted == have) { // 0x7B4780
			return Stages.Items[i];
		}
	}
	return nullptr;
}

// gamemd 0x5CF760 MapSelectData::Find_Scenario(Wstring const &) const (?)
MapStage * MapSelectData::Find_Scenario(Wstring const & scenario) const
{
	if (!(scenario != static_cast<char const *>(nullptr))) {
		return nullptr;
	}
	for (int i = 0; i < Stages.Count; ++i) {
		Wstring wanted(scenario);
		wanted.ToLower();
		Wstring have(Stages.Items[i]->Scenario); // +0x04
		have.ToLower();
		if (wanted == have) {
			return Stages.Items[i];
		}
	}
	return nullptr;
}

// gamemd 0x5CF810 MapSelectData::Stage_At(unsigned short) const (?)
MapStage * MapSelectData::Stage_At(unsigned short index) const
{
	int const at = index; // and 0xFFFF
	if (Stages.Count > at) { // +0x10, compared signed
		return Stages.Items[at];
	}
	return nullptr;
}

// gamemd 0x5CF830 MapSelectData::Index_Of(MapStage *) const (?)
int MapSelectData::Index_Of(MapStage * stage) const
{
	return Stages.FindItemIndex(stage); // slot 4
}

// gamemd 0x5CF840 MapSelectData::Find_Sound(Wstring const &) const (?)
MSSfxEntry * MapSelectData::Find_Sound(Wstring const & name) const
{
	if (!Audio::HasDevice()) { // 0x407000
		return nullptr;
	}
	for (int i = 0; i < Sounds.Count; ++i) {
		MSSfxEntry * const sound = Sounds.Items[i];
		Wstring have(sound->Name); // +0x00
		have.ToLower();
		Wstring wanted(name);
		wanted.ToLower();
		if (have == wanted) {
			return sound;
		}
	}
	return nullptr;
}

