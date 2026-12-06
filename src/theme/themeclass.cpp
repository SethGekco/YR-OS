#include "theme/themeclass.h"

#include "text/stricmp.h"

namespace {

// The texts the executable carries at 0x844770 and 0x817694.
char const NoThemeText[] = "No theme";
char const NoneText[] = "none";
// The zero-initialized storage at 0x889F64: the empty string.
char const EmptyText[1] = {0};

} // namespace

// gamemd 0x720940 ThemeClass::GetName(unsigned index) const
char const * ThemeClass::GetName(unsigned index) const
{
	if (index < static_cast<unsigned>(Themes_Count)) {
		return Themes_Items[index]->ID;
	}
	return NoThemeText;
}

// gamemd 0x721270 ThemeClass::GetID(int index) const
char const * ThemeClass::GetID(int index) const
{
	if (index >= 0 && index < Themes_Count) {
		return Themes_Items[index]->ID;
	}
	return NoneText;
}

// gamemd 0x7209B0 ThemeClass::GetUIName(unsigned index) const
WideChar const * ThemeClass::GetUIName(unsigned index) const
{
	if (index < static_cast<unsigned>(Themes_Count)) {
		return Themes_Items[index]->UIName;
	}
	return nullptr;
}

// gamemd 0x720E50 ThemeClass::GetLength(unsigned index) const
int ThemeClass::GetLength(unsigned index) const
{
	if (index < static_cast<unsigned>(Themes_Count)) {
		// The float truncated toward zero (the _ftol at 0x7C5F00).
		return static_cast<int>(Themes_Items[index]->Length);
	}
	return 0;
}

// gamemd 0x721210 ThemeClass::FindIndex(char const * id) const
int ThemeClass::FindIndex(char const * id) const
{
	if (id != nullptr && id[0] != 0) {
		for (int i = 0; i < Themes_Count; ++i) {
			if (Game_stricmp(Themes_Items[i]->ID, id) == 0) {
				return i;
			}
		}
	}
	return -1;
}

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"

// gamemd 0x721140 ThemeClass::IsAvailable(int)
bool ThemeClass::IsAvailable(int index) const
{
	// The two special indices (-2 and -3) are always available; the compare
	// against the count is unsigned, so any other negative index is not.
	if (index == -3 || index == -2) {
		return true;
	}
	if (static_cast<unsigned>(Themes_Count) <= static_cast<unsigned>(index)) {
		return false;
	}
	ThemeControl const * theme = Themes_Items[index];
	if (!theme->Exists) {
		return false;
	}
	if (!theme->Normal) {
		return false;
	}
	// A theme bound to a side plays for that side's player only.
	if (HouseClass::CurrentPlayer != nullptr && theme->Side != -1
		&& HouseClass::CurrentPlayer->Type->SideIndex != theme->Side) {
		return false;
	}
	// In the campaign, a theme waits for the scenario it is introduced in.
	if (SessionClass::Instance.GameMode == 0 && ScenarioClass::Instance->TechLevel < theme->Scenario) {
		return false;
	}
	return true;
}

// gamemd 0x7211E0 ThemeClass::IsNormal(int)
bool ThemeClass::IsNormal(int index) const
{
	if (index != -3 && index != -2 && static_cast<unsigned>(index) < static_cast<unsigned>(Themes_Count)) {
		return Themes_Items[index]->Normal;
	}
	return false;
}

#include "runtime/randomizer.h"

#include <cstdio>

char ThemeClass::FilenameBuffer[260] = {};

// gamemd 0x720A80 ThemeClass::GetRandomIndex(unsigned int)
int ThemeClass::GetRandomIndex(int lastTheme)
{
	if ((lastTheme >= 0 && !Themes_Items[lastTheme]->Repeat && !IsScoreRepeat) || lastTheme < 0) {
		if (IsScoreShuffle) {
			int draws = 0;
			int pick;
			do {
				// The global randomizer at 0x886B88, inclusive range.
				pick = Randomizer::Global.RandomRanged(0, Themes_Count - 1);
				++draws;
				if (draws > 999) {
					break;
				}
			} while (pick == lastTheme || !IsAvailable(pick));
			if (draws == 1000) {
				pick = 0;
			}
			return pick;
		}
		int left = Themes_Count + 1;
		do {
			++lastTheme;
			if (Themes_Count <= lastTheme) {
				lastTheme = 0;
			}
			if (--left == 0) {
				return 0;
			}
		} while (!IsAvailable(lastTheme));
	}
	return lastTheme;
}

// gamemd 0x720E10 ThemeClass::GetFilename(unsigned int)
char const * ThemeClass::GetFilename(unsigned index) const
{
	if (index < static_cast<unsigned>(Themes_Count)) {
		// _makepath(buffer, null, null, Sound, ".WAV"): the name, a dot
		// and the extension; a dot the extension carries is not doubled.
		std::snprintf(FilenameBuffer, sizeof(FilenameBuffer), "%s.WAV", Themes_Items[index]->Sound);
		return FilenameBuffer;
	}
	return EmptyText;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for ThemeControl *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4EF940 VectorClass<ThemeControl *>::~VectorClass() (deleting)
// gamemd 0x7213E0 DynamicVectorClass<ThemeControl *>::~DynamicVectorClass() (deleting)
template VectorClass<ThemeControl *>::~VectorClass();
// gamemd 0x4EA2A0 VectorClass<ThemeControl *>::operator==(VectorClass<ThemeControl *> const &) const
template bool VectorClass<ThemeControl *>::operator==(VectorClass<ThemeControl *> const &) const;
// gamemd 0x4EA2E0 VectorClass<ThemeControl *>::SetCapacity(int, ThemeControl * *)
template bool VectorClass<ThemeControl *>::SetCapacity(int, ThemeControl * *);
// gamemd 0x721300 DynamicVectorClass<ThemeControl *>::SetCapacity(int, ThemeControl * *)
template bool DynamicVectorClass<ThemeControl *>::SetCapacity(int, ThemeControl * *);
// gamemd 0x4EA390 VectorClass<ThemeControl *>::Clear()
template void VectorClass<ThemeControl *>::Clear();
// gamemd 0x7212B0 DynamicVectorClass<ThemeControl *>::Clear()
template void DynamicVectorClass<ThemeControl *>::Clear();
// gamemd 0x4EA3C0 VectorClass<ThemeControl *>::FindItemIndex(ThemeControl * const &) const
template int VectorClass<ThemeControl *>::FindItemIndex(ThemeControl * const &) const;
// gamemd 0x7213B0 DynamicVectorClass<ThemeControl *>::FindItemIndex(ThemeControl * const &) const
template int DynamicVectorClass<ThemeControl *>::FindItemIndex(ThemeControl * const &) const;
// gamemd 0x4EA400 VectorClass<ThemeControl *>::GetItemIndex(ThemeControl * const *) const
// gamemd 0x7212E0 VectorClass<ThemeControl *>::GetItemIndex(ThemeControl * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ThemeControl *>::GetItemIndex(ThemeControl * const *) const;
// gamemd 0x4E8530 VectorClass<ThemeControl *>::GetItem(int) const
template ThemeControl * VectorClass<ThemeControl *>::GetItem(int) const;

#include "audio/audiocontroller.h"
#include "audio/audiostream.h"

bool ThemeClass::ScoresPresent = false; // 0xA8EC74
bool ThemeClass::MusicOff = false;      // 0xA8ED64

// gamemd 0x720B20 ThemeClass::Queue(int)
void ThemeClass::Queue(int index)
{
	if (!ScoresPresent || !Audio::HasDevice() || MusicOff) {
		return;
	}
	QueuedTheme = index; // +0x08
	if (index == -1 || index == -2 || index == LastTheme) { // +0x04
		return;
	}
	// ("Theme::QueueSong(%d)" goes to the debug log, a no-op.)
	if (Stream == nullptr) { // +0x2C
		return;
	}
	if (IsFading && Stream->IsFading() == 0) { // +0x11
		Stream->Halt();
	}
	if (Stream->IsPlaying() != 0) {
		// The stream is tested for null a second time here.
		Stream->FadeOut();
		IsFading = true;
	}
}

// gamemd 0x720960 ThemeClass::ThemeClass()
ThemeClass::ThemeClass()
{
	CurrentTheme = -1;    // +0x00
	LastTheme = -1;       // +0x04
	QueuedTheme = -1;     // +0x08
	Volume = 0xFF;        // +0x0C
	IsScoreRepeat = false; // +0x10
	IsFading = false;     // +0x11
	IsScoreShuffle = false; // +0x12
	// The list at +0x14 (its vtable 0x7F568C): no storage, initialized,
	// not allocated, a growth step of 10, empty.
	Themes_Items = nullptr;
	Themes_Capacity = 0;
	Themes_IsInitialized = true;
	Themes_IsAllocated = false;
	Themes_CapacityIncrement = 10;
	Themes_Count = 0;
	Stream = nullptr;     // +0x2C
}

ThemeClass::~ThemeClass()
{
	// The exit routine 0x4E7E50 (the vector's vtable 0x7EA584 put back).
	if (Themes_Items != nullptr && Themes_IsAllocated) {
		::operator delete(Themes_Items); // 0x7C8B3D
		Themes_Items = nullptr;
	}
	Themes_IsAllocated = false;
	Themes_Capacity = 0;
}

// gamemd 0x4E7E30 ThemeClass::Instance initializer (?)
// gamemd 0x4E7E50 ThemeClass::Instance exit routine (?)
ThemeClass ThemeClass::Instance{}; // 0xA83D10

#include "audio/audioidxdata.h"
#include "file/ccfileclass.h"

// gamemd 0x7207F0 ThemeClass::Scan()
void ThemeClass::Scan()
{
	if (!ScoresPresent || !Audio::HasDevice() || MusicOff) { // 0xA8EC74; 0x407000; 0xA8ED64
		return;
	}
	for (int i = 0; i < Themes_Count; ++i) { // +0x24
		// _makepath(buffer, null, null, Sound, ".WAV") into 512 bytes.
		char name[512];
		std::snprintf(name, sizeof(name), "%s.WAV", Themes_Items[i]->Sound); // +0x18; theme +0x100
		CCFileClass file(name); // 0x4739F0
		Themes_Items[i]->Exists = file.Exists(false); // theme +0x28A; 0x473C50
		if (Themes_Items[i]->Exists) {
			AudioSampleData sample;
			sample.Clear(); // 0x4085A0
			file.Open(FileAccessMode::Read); // 0x473D10
			int dataSize = 0;
			if (Audio::ReadWAVFile(&file, &sample, &dataSize)) { // 0x408610
				// The time in milliseconds (64 bits) over 1000, its low
				// dword as a whole number of seconds.
				unsigned long long const milliseconds = sample.TimeForBytes(dataSize); // 0x408560
				Themes_Items[i]->Length = static_cast<float>(static_cast<int>(milliseconds / 1000)); // theme +0x284
			}
		}
		// (The file object is destroyed here.)
	}
}

// gamemd 0x720EA0 ThemeClass::Stop(bool)
void ThemeClass::Stop(bool fade)
{
	if (!ScoresPresent || !Audio::HasDevice() || MusicOff) {
		return;
	}
	if (CurrentTheme == -1) { // +0x00
		return;
	}
	bool fading = false;
	if (fade && Stream != nullptr) { // +0x2C
		if (IsFading && Stream->IsFading() == 0) { // +0x11; 0x4080D0
			Stream->Halt(); // 0x407F40
		}
		if (Stream->IsPlaying() != 0) { // 0x408070
			// ("Theme::Stop(%d) - Fading" goes to the debug log.) The
			// stream is tested for null once more.
			if (Stream != nullptr) {
				Stream->FadeOut(); // 0x4080C0
			}
			IsFading = true;
			fading = true;
		}
	}
	if (!fading && Stream != nullptr) {
		Stream->Halt();
	}
	CurrentTheme = -1;
	LastTheme = -1;   // +0x04
	QueuedTheme = -1; // +0x08
}

// gamemd 0x720F70 ThemeClass::Suspend()
void ThemeClass::Suspend()
{
	if (!ScoresPresent || !Audio::HasDevice() || MusicOff || CurrentTheme == -1) {
		return;
	}
	if (Stream != nullptr) { // +0x2C
		Stream->Halt(); // 0x407F40
	}
	CurrentTheme = -1;
	QueuedTheme = LastTheme; // +0x08 from +0x04
	LastTheme = -1;
}

#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "pending/seams_media.h"
#include "platform/com.h"
#include "runtime/fixes.h"

#include <cstring>
#include <new>

// gamemd 0x720FD0 ThemeClass::IsPlaying() (?)
bool ThemeClass::IsPlaying()
{
	if (Stream == nullptr) { // +0x2C
		// The executable answers EAX with its low byte cleared.
		return false;
	}
	if (IsFading && Stream->IsFading() == 0) { // +0x11; 0x4080D0
		Stream->Halt(); // 0x407F40
	}
	return Stream->IsPlaying() != 0; // 0x408070
}

// gamemd 0x720E80 ThemeClass::FadeOut() (?)
void ThemeClass::FadeOut()
{
	if (Stream != nullptr) {
		Stream->FadeOut(); // 0x4080C0
	}
	IsFading = true; // +0x11
}

// gamemd 0x721290 ThemeClass::SetVolume(int) (?)
void ThemeClass::SetVolume(int volume)
{
	if (volume > 0xFE) {
		volume = 0xFF;
	}
	Volume = volume; // +0x0C
}

// gamemd 0x7209D0 ThemeClass::AI()
void ThemeClass::AI()
{
	if (!Audio::HasDevice() || MusicOff || !ScoresPresent || Volume <= 0) { // 0x407000; 0xA8ED64; 0xA8EC74; +0x0C
		return;
	}
	if (Stream != nullptr) {
		if (IsFading && Stream->IsFading() == 0) {
			Stream->Halt();
		}
		if (Stream->IsPlaying() != 0) {
			return;
		}
	}
	if (QueuedTheme != -1 && QueuedTheme != -3 && Unsorted::ScenarioInit == 0) { // +0x08; 0xA8E7AC
		if (QueuedTheme == -2) {
			QueuedTheme = GetRandomIndex(LastTheme); // 0x720A80
			// ("Theme::AI(Next song = %d)" goes to the debug log.)
		}
		Play(QueuedTheme);
		QueuedTheme = -2;
	}
}

// gamemd 0x720BB0 ThemeClass::Play(int)
int ThemeClass::Play(int index)
{
	if (!ScoresPresent || !Audio::HasDevice() || MusicOff) {
		return CurrentTheme;
	}
	if (Stream != nullptr) {
		if (IsFading && Stream->IsFading() == 0) {
			Stream->Halt();
		}
		if (Stream->IsPlaying() != 0 && LastTheme == index) { // +0x04
			return CurrentTheme;
		}
	}
	// Stop(false), inlined ("Theme::Stop(%d)" goes to the debug log).
	Stop(false);
	IsFading = false;
	if (index == -1 || index == -3) {
		return CurrentTheme;
	}
	if (index >= 0 && Volume > 0) {
		LastTheme = index;
		int const cd = Seam::Media_NoCD ? 0 : Seam::Media_CurrentCDNumber(0); // 0x89E3A0; 0x4790A0
		if (Stream != nullptr && cd >= 0) {
			if (static_cast<unsigned>(index) < static_cast<unsigned>(Themes_Count)) {
				// _makepath(FilenameBuffer, null, null, Sound, ".WAV") (0x7C9FF0, 0xB0F1F8).
				std::snprintf(FilenameBuffer, sizeof(FilenameBuffer), "%s.WAV", Themes_Items[index]->Sound);
				Stream->PlayWAV(FilenameBuffer, true); // 0x407B60
			} else {
				Stream->PlayWAV(EmptyText, true); // 0x889F64
			}
			CurrentTheme = index;
		} else {
			CurrentTheme = -1;
			if (Stream != nullptr && cd < 0 && QueuedTheme == -1) {
				// Queue(index) inlined, on the global player (0xA83D18,
				// 0xA83D14, 0xA83D21, 0xA83D3C), whatever `this` is.
				Instance.Queue(index);
			}
		}
		// ("Theme::PlaySong(%d) - %s", "Playing" or "Repeating", goes to the
		// debug log.)
		bool inList = true;
		if constexpr (Fixes::Enabled) {
			// FIX ThemeRepeatPastList: the executable reads the Repeat of
			// a theme past the list (out of bounds); this counts such an
			// index as not repeating.
			inList = static_cast<unsigned>(index) < static_cast<unsigned>(Themes_Count);
		}
		bool const repeat = IsScoreRepeat // +0x10
			|| (inList && Themes_Items[index]->Repeat); // theme +0x289
		if (!repeat) {
			return CurrentTheme;
		}
	}
	QueuedTheme = index;
	return CurrentTheme;
}

// gamemd 0x720770 ThemeClass::Clear() (?)
void ThemeClass::Clear()
{
	while (Themes_Count > 0) {
		delete Themes_Items[0]; // 0x7C8B3D
		// DynamicVectorClass::RemoveItem(0), inlined.
		--Themes_Count;
		for (int i = 0; i < Themes_Count; ++i) {
			Themes_Items[i] = Themes_Items[i + 1];
		}
	}
	if (Stream != nullptr) {
		Stream->FadeOut();     // 0x4080C0
		Stream->WaitForFade(); // 0x4080F0
		Stream->Halt();        // 0x407F40
		Stream->Destroy();     // 0x407A90
		Stream = nullptr;
	}
}

// gamemd 0x720480 ThemeControl::ReadINI(CCINIClass &) (?)
bool ThemeControl::ReadINI(CCINIClass & ini)
{
	ini.Reset(); // 0x526B00
	if (ini.GetSection(ID) == nullptr) { // 0x526810
		return false;
	}
	ini.ReadString(ID, "Sound", EmptyText, Sound, sizeof(Sound)); // 0x528A10; 0x844748
	// The leading '$' and '#' characters are dropped (the rest moved down
	// with an overlapping forward copy).
	char const * from = Sound;
	while (*from == '$' || *from == '#') {
		++from;
	}
	std::memmove(Sound, from, std::strlen(from) + 1);
	Scenario = ini.ReadInteger(ID, "Scenario", Scenario); // 0x5276D0
	Normal = ini.ReadBool(ID, "Normal", Normal); // 0x5295F0
	Repeat = ini.ReadBool(ID, "Repeat", Repeat);
	Side = ini.ReadSide(ID, "Side", Side); // 0x4756F0
	if (Normal) {
		ini.ReadStringtableEntry(ID, "Name", UIName, 0x40); // 0x529160
	}
	return true;
}

// gamemd 0x720440 ThemeControl::ThemeControl() (?)
void ThemeControl::Construct()
{
	Scenario = 0;  // +0x280
	Length = 0.0f; // +0x284
	Normal = true; // +0x288
	Repeat = false;
	Exists = false;
	Side = -1;     // +0x28C
	ID[0] = 0;
	Sound[0] = 0;  // +0x100
	UIName[0] = 0; // +0x200
}

// gamemd 0x720590 ThemeClass::Init(CCINIClass &) (?)
void ThemeClass::Init(CCINIClass & ini)
{
	int const count = ini.GetKeyCount("Themes"); // 0x526960; 0x844760
	for (int i = 0; i < count; ++i) {
		char id[0x20];
		if (ini.ReadString("Themes", ini.GetKeyName("Themes", i), EmptyText, id, sizeof(id)) == 0) { // 0x526CC0; 0x528A10
			continue;
		}
		ThemeControl * theme = nullptr;
		if (id[0] != 0) {
			for (int j = 0; j < Themes_Count; ++j) {
				if (Game_stricmp(Themes_Items[j]->ID, id) == 0) { // 0x7C8D20
					theme = Themes_Items[j];
					break;
				}
			}
		}
		if (theme == nullptr) {
			theme = new ThemeControl; // 0x7C8E17, 0x290 bytes
			theme->Scenario = 0;
			theme->Length = 0.0f;
			theme->UIName[0] = 0;
			theme->Normal = true;
			theme->Repeat = false;
			theme->Exists = false;
			theme->Side = -1;
			theme->Sound[0] = 0;
			std::strcpy(theme->ID, id);
			// DynamicVectorClass::AddItem, inlined: a full list grows by
			// its increment (SetCapacity through the vtable, 0x721300)
			// when the storage is its own or there is none.
			bool added = false;
			if (Themes_Count < Themes_Capacity) {
				added = true;
			} else if ((Themes_IsAllocated || Themes_Capacity == 0) && Themes_CapacityIncrement > 0) {
				int const capacity = Themes_Capacity + Themes_CapacityIncrement;
				auto ** block = static_cast<ThemeControl **>(::operator new(static_cast<std::size_t>(capacity) * sizeof(ThemeControl *), std::nothrow));
				if (block != nullptr) {
					for (int k = 0; k < Themes_Capacity && Themes_Items != nullptr; ++k) {
						block[k] = Themes_Items[k];
					}
					if (Themes_IsAllocated && Themes_Items != nullptr) {
						::operator delete(Themes_Items);
					}
					Themes_Items = block;
					Themes_Capacity = capacity;
					Themes_IsAllocated = true;
					added = true;
				}
			}
			if (added) {
				Themes_Items[Themes_Count++] = theme;
			} else {
				// The theme is read and leaked.
				theme->ReadINI(ini);
				if constexpr (Fixes::Enabled) {
					// FIX ThemeListFullLeak: the executable leaks a theme
					// the full list cannot take; this deletes it.
					delete theme;
				}
				continue;
			}
		}
		theme->ReadINI(ini); // 0x720480
	}
	if (Audio::GetDevice() != nullptr) { // 0x407010
		Stream = AudioStream::Create(Audio::GetDevice(), 20000); // 0x407860, 0x4E20
		if (Stream != nullptr) {
			Stream->SetName("Music Stream"); // 0x408080; 0x844750
			Stream->SetChannel94(reinterpret_cast<std::intptr_t>(Audio::MusicLevels));  // 0x407B40; 0x87E744
			Stream->SetChannel9C(reinterpret_cast<std::intptr_t>(Audio::MusicLevels2)); // 0x407B50; 0x87E754
		}
	}
}

// gamemd 0x721010 ThemeClass::Save(IStream *) (?)
long ThemeClass::Save(IStream * stream)
{
	long result = stream->Write(&LastTheme, 4, nullptr); // +0x04
	if (result >= 0) {
		result = stream->Write(&QueuedTheme, 4, nullptr); // +0x08
	}
	return result;
}

// gamemd 0x721040 ThemeClass::Load(IStream *) (?)
long ThemeClass::Load(IStream * stream)
{
	int last = 0;
	int queued = 0;
	long result = stream->Read(&last, 4, nullptr);
	if (result < 0) {
		return result;
	}
	result = stream->Read(&queued, 4, nullptr);
	if (result < 0) {
		return result;
	}
	if (GameOptionsClass::Instance.InGameMusic) { // 0xA8EBA5
		Instance.Play(last);
		// Queue(queued), inlined on Instance.
		Instance.Queue(queued);
	}
	return result;
}
