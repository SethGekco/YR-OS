#include "library/gamma1.h"

#include "animtype/animtypeclass.h"
#include "audio/audioidxdata.h"
#include "audio/audiostream.h"
#include "file/ccfileclass.h"
#include "file/fileclass.h"
#include "file/rawfileclass.h"
#include "graphics/shpstruct.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta4.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "platform/findfile.h"
#include "platform/stricmp.h"

#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// Library Gamma 1 (Ares 0.1), "Convenience" features (Ares 0.1 release
// manual): [#include], the NOSTR: prefix, list lengths, loose audio files,
// a compressed mouse.sha, InfantryElectrocuted and snowmd.ini's Medians.
// The added string tables (stringtable00.csf to stringtable99.csf) load
// through Alpha 7's loader (alpha7files.cpp), which a Gamma series opens
// too; "expandmd##.mix files are now loaded earlier" is Open_Expansions.

namespace Library {
namespace Gamma1 {

namespace {

// [AudioVisual] InfantryElectrocuted: the name read (empty for none) and
// the animation type it came to, looked up when first needed.
struct ElectroKeys
{
	char Name[0x20] = {};
	bool Resolved = false;
	int Index = -1;
};
ElectroKeys Electro;

// The NOSTR: strings handed out, by label (kept: callers hold the text).
std::unordered_map<std::string, std::basic_string<char16_t>> & No_Strings()
{
	static std::unordered_map<std::string, std::basic_string<char16_t>> texts;
	return texts;
}

// Gamma 2 (0.2): the samples played from the MIX files, upper case.
std::unordered_set<std::string> MixSamples;

// The format of a WAV file into an index entry, as StartSample describes
// a loose file: 2, 6 for 16 bits, | 1 for two channels; the bag offset 0
// and the file's data size. False when it is not a WAV file.
bool Describe_Wav(FileClass * file, AudioIDXEntry & entry)
{
	AudioSampleData format;
	format.Clear();
	int size = 0;
	if (!Audio::ReadWAVFile(file, &format, &size) || size <= 0) {
		return false;
	}
	entry.Flags = format.BytesPerSample == 2 ? 6u : 2u;
	if (format.NumChannels == 2) {
		entry.Flags |= 1u;
	}
	entry.SampleRate = format.SampleRate;
	entry.Size = size;
	// Gamma 7 (Ares 0.A): an IMA ADPCM file as such.
	Gamma7::Wav_Format(format, entry);
	return true;
}

// The added entries among the index's, sorted again by name (the index's
// binary search).
void Merge_Samples(AudioIDXData * index, std::vector<AudioIDXEntry> const & added)
{
	if (added.empty()) {
		return;
	}
	int const count = index->SampleCount + static_cast<int>(added.size());
	AudioIDXEntry * const made = static_cast<AudioIDXEntry *>(::operator new(sizeof(AudioIDXEntry) * static_cast<std::size_t>(count)));
	if (index->SampleCount > 0 && index->Samples != nullptr) {
		std::memcpy(made, index->Samples, sizeof(AudioIDXEntry) * static_cast<std::size_t>(index->SampleCount));
	}
	std::memcpy(made + index->SampleCount, added.data(), sizeof(AudioIDXEntry) * added.size());
	std::qsort(made, static_cast<std::size_t>(count), sizeof(AudioIDXEntry), [](void const * left, void const * right) {
		return Platform_Stricmp(static_cast<AudioIDXEntry const *>(left)->Name, static_cast<AudioIDXEntry const *>(right)->Name);
	});
	if (index->Samples != nullptr) {
		::operator delete(static_cast<void *>(index->Samples));
	}
	index->Samples = made;
	index->SampleCount = count;
}

std::string Upper(char const * text)
{
	std::string result(text);
	for (char & c : result) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return result;
}

// One level of [#include]: the section's files in order, the section
// cleared first so that each file's own list stands alone once merged;
// each merged file's list is followed before the next of this one.
void Include_Level(CCINIClass & ini, std::vector<std::string> & seen)
{
	char const * const section = "#include";
	int const count = ini.GetKeyCount(section);
	if (count <= 0) {
		return;
	}
	std::vector<std::string> names;
	for (int index = 0; index < count; ++index) {
		char const * const key = ini.GetKeyName(section, index);
		if (key == nullptr) {
			continue;
		}
		char value[0x104] = {};
		if (ini.ReadString(section, key, "", value, sizeof value) > 0) {
			names.emplace_back(value);
		}
	}
	ini.Clear(section, nullptr);
	for (std::string const & name : names) {
		std::string const upper = Upper(name.c_str());
		bool again = false;
		for (std::string const & done : seen) {
			again = again || done == upper;
		}
		if (again) {
			// A file met before (a cycle among the lists) is not read again.
			continue;
		}
		seen.push_back(upper);
		CCFileClass file(name.c_str());
		if (!file.Exists(false)) {
			continue;
		}
		ini.ReadCCFile(&file, false, false);
		Include_Level(ini, seen);
	}
}

} // namespace

void Read_Includes(CCINIClass * ini)
{
	// Not with Delta 4's [$Include] on (-Include), as its page says.
	if (!In_Series() || ini == nullptr || Delta4::Includes_On()) {
		return;
	}
	std::vector<std::string> seen;
	Include_Level(*ini, seen);
}

char16_t const * No_String(char const * label)
{
	if (!In_Series() || label == nullptr || std::strncmp(label, "NOSTR:", 6) != 0) {
		return nullptr;
	}
	auto [found, made] = No_Strings().try_emplace(label);
	if (made) {
		// Each byte widened as the C locale does (as MISSING:'%hs').
		for (unsigned char const * p = reinterpret_cast<unsigned char const *>(label) + 6; *p != 0; ++p) {
			found->second.push_back(static_cast<char16_t>(*p));
		}
	}
	return found->second.c_str();
}

int Line_Size(int size)
{
	return In_Series() ? 0x1000 : size;
}

int List_Size(int size)
{
	return In_Series() ? 0x800 : size;
}

void Add_Loose_Samples(AudioIDXData * index)
{
	if (!In_Series() || index == nullptr) {
		return;
	}
	// Gamma 7 (Ares 0.A): audio01 to audio99 first.
	Gamma7::Add_Extra_Bags(index);
	// The game directory's WAV files: those the bag has are played from
	// their own file (StartSample's path, the game directory), the others
	// added as entries of their own.
	std::vector<AudioIDXEntry> added;
	bool any = false;
	Platform::FindData data;
	void * const handle = Platform::Find_First("*.wav", &data);
	if (handle == Platform::Find_Invalid()) {
		return;
	}
	do {
		if ((data.Attributes & Platform::FILE_ATTRIBUTE_DIRECTORY) != 0) {
			continue;
		}
		std::size_t const length = std::strlen(data.FileName);
		if (length < 5 || Platform_Stricmp(data.FileName + length - 4, ".wav") != 0) {
			continue;
		}
		std::size_t const stem = length - 4;
		if (stem == 0 || stem >= sizeof(AudioIDXEntry::Name)) {
			// A name an entry cannot hold (15 characters).
			continue;
		}
		any = true;
		AudioIDXEntry entry{};
		std::memcpy(entry.Name, data.FileName, stem);
		if (index->FindSampleIndex(entry.Name) >= 0) {
			continue;
		}
		bool known = false;
		for (AudioIDXEntry const & other : added) {
			known = known || Platform_Stricmp(other.Name, entry.Name) == 0;
		}
		if (known) {
			continue;
		}
		RawFileClass file(data.FileName);
		if (!file.Open(FileAccessMode::Read)) {
			continue;
		}
		if (Describe_Wav(&file, entry)) {
			added.push_back(entry);
		}
	} while (Platform::Find_Next(handle, &data) != 0);
	Platform::Find_Close(handle);
	if (!any) {
		return;
	}
	index->Path[0] = '\0'; // the game directory
	index->PathFound = 1;
	Merge_Samples(index, added);
}

void Add_Mix_Samples(AudioIDXData * index, INIClass * sounds)
{
	if (Gamma_Series() < 2 || index == nullptr || sounds == nullptr || sounds->GetSection("SoundList") == nullptr) {
		return;
	}
	std::vector<AudioIDXEntry> added;
	int const count = sounds->GetKeyCount("SoundList");
	for (int i = 0; i < count; ++i) {
		char sound[0x20];
		if (sounds->ReadString("SoundList", sounds->GetKeyName("SoundList", i), "", sound, sizeof(sound)) == 0) {
			continue;
		}
		char list[0x800];
		sounds->ReadString(sound, "Sounds", "", list, sizeof(list));
		char * cursor = list;
		while (*cursor != '\0') {
			// The words as ReadINI splits them (space, tab, new line).
			while (*cursor == ' ' || *cursor == '\t' || *cursor == '\n') {
				++cursor;
			}
			char * const word = cursor;
			while (*cursor != '\0' && *cursor != ' ' && *cursor != '\t' && *cursor != '\n') {
				++cursor;
			}
			if (*cursor != '\0') {
				*cursor++ = '\0';
			}
			char const * name = word;
			while (*name == '$' || *name == '#') {
				++name;
			}
			std::size_t const length = std::strlen(name);
			if (length == 0 || length >= sizeof(AudioIDXEntry::Name) || index->FindSampleIndex(name) >= 0) {
				continue;
			}
			bool known = false;
			for (AudioIDXEntry const & other : added) {
				known = known || Platform_Stricmp(other.Name, name) == 0;
			}
			if (known) {
				continue;
			}
			std::string const file_name = std::string(name) + ".wav";
			CCFileClass file(file_name.c_str());
			if (!file.Exists(false) || !file.Open(FileAccessMode::Read)) {
				continue;
			}
			AudioIDXEntry entry{};
			std::memcpy(entry.Name, name, length);
			if (Describe_Wav(&file, entry)) {
				added.push_back(entry);
				MixSamples.insert(Upper(name));
			}
		}
	}
	if (added.empty()) {
		return;
	}
	index->Path[0] = '\0';
	index->PathFound = 1;
	Merge_Samples(index, added);
}

bool Mix_Sample(char const * name)
{
	if (MixSamples.empty() || Gamma_Series() < 2 || name == nullptr) {
		return false;
	}
	char cut[sizeof(AudioIDXEntry::Name) + 1] = {};
	std::strncpy(cut, name, sizeof(AudioIDXEntry::Name));
	return MixSamples.count(Upper(cut)) != 0;
}

SHPStruct * Unpack_Mouse_Shape(SHPStruct * shape, bool & allocated)
{
	if (!In_Series() || shape == nullptr || shape->Type != 0 || shape->Frames <= 0) {
		return shape;
	}
	int const frames = shape->Frames;
	unsigned char const * const base = reinterpret_cast<unsigned char const *>(shape);
	SHPFrame const * const headers = reinterpret_cast<SHPFrame const *>(base + sizeof(SHPStruct));
	bool packed = false;
	std::size_t pixels = 0;
	for (int frame = 0; frame < frames; ++frame) {
		SHPFrame const & header = headers[frame];
		if (header.Offset != 0 && header.Width > 0 && header.Height > 0) {
			pixels += static_cast<std::size_t>(header.Width) * static_cast<std::size_t>(header.Height);
			packed = packed || (header.Flags & 2u) != 0;
		}
	}
	if (!packed) {
		return shape;
	}
	// The same shape with every frame's pixels stored plain, as the
	// cursor's blit reads them: run-length lines (a 16-bit byte count with
	// itself, then a zero and a count for a transparent run or a pixel)
	// opened out to Width x Height.
	std::size_t const head = sizeof(SHPStruct) + sizeof(SHPFrame) * static_cast<std::size_t>(frames);
	unsigned char * const made = static_cast<unsigned char *>(::operator new(head + pixels));
	std::memcpy(made, base, head);
	SHPFrame * const out = reinterpret_cast<SHPFrame *>(made + sizeof(SHPStruct));
	std::size_t at = head;
	for (int frame = 0; frame < frames; ++frame) {
		SHPFrame & header = out[frame];
		if (header.Offset == 0 || header.Width <= 0 || header.Height <= 0) {
			continue;
		}
		int const width = header.Width;
		int const height = header.Height;
		unsigned char * const to = made + at;
		unsigned char const * from = base + header.Offset;
		if ((header.Flags & 2u) != 0) {
			std::memset(to, 0, static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
			for (int row = 0; row < height; ++row) {
				unsigned short length;
				std::memcpy(&length, from, sizeof(length));
				unsigned char const * p = from + 2;
				unsigned char const * const end = from + length;
				unsigned char * const line = to + static_cast<std::size_t>(row) * static_cast<std::size_t>(width);
				int x = 0;
				while (p < end && x < width) {
					unsigned char const value = *p++;
					if (value != 0) {
						line[x++] = value;
					} else if (p < end) {
						x += *p++;
					}
				}
				from += length;
			}
			header.Flags &= ~2u;
		} else {
			std::memcpy(to, from, static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
		}
		header.Offset = static_cast<int>(at);
		at += static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
	}
	if (allocated) {
		::operator delete(static_cast<void *>(shape));
	}
	allocated = true;
	return reinterpret_cast<SHPStruct *>(made);
}

void Read_Electrocuted(CCINIClass * ini)
{
	if (ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Electro = ElectroKeys{};
	}
	Electro.Resolved = false;
	if (!In_Series()) {
		return;
	}
	char value[sizeof Electro.Name] = {};
	ini->ReadString("AudioVisual", "InfantryElectrocuted", Electro.Name, value, sizeof value);
	std::memcpy(Electro.Name, value, sizeof value);
}

AnimTypeClass * Infantry_Electrocuted()
{
	if (!In_Series()) {
		return nullptr;
	}
	if (!Electro.Resolved) {
		Electro.Resolved = true;
		Electro.Index = Electro.Name[0] != '\0' ? AnimTypeClass::FindIndex(Electro.Name) : -1;
		if (Electro.Index < 0) {
			Electro.Index = AnimTypeClass::FindIndex("ELECTRO");
		}
	}
	if (Electro.Index < 0 || Electro.Index >= AnimTypeClass::Array.Count) {
		return nullptr;
	}
	return AnimTypeClass::Array.Items[Electro.Index];
}

int Theater_Medians(int theater, INIClass & ini, int value)
{
	// Theater 1 is SNOW (snowmd.ini).
	if (In_Series() && theater == 1 && !ini.Exists("General", "Medians")) {
		return 71;
	}
	return value;
}

SHPStruct * Cursor_Shape(SHPStruct * shape)
{
	// One copy for the session: the archive's block stays the same.
	static SHPStruct * source = nullptr;
	static SHPStruct * unpacked = nullptr;
	if (!In_Series() || shape == nullptr) {
		return shape;
	}
	if (shape == source && unpacked != nullptr) {
		return unpacked;
	}
	bool allocated = false;
	SHPStruct * const made = Unpack_Mouse_Shape(shape, allocated);
	if (!allocated) {
		return shape;
	}
	source = shape;
	unpacked = made;
	return made;
}

void Reset_Files()
{
	Electro = ElectroKeys{};
}

} // namespace Gamma1
} // namespace Library
