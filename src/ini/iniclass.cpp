#include "ini/iniclass.h"

#include "file/filepipe.h"
#include "file/filestraw.h"
#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "runtime/cachestraw.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/pipe.h"
#include "runtime/readline.h"
#include "runtime/wstring.h"
#include "text/strtrim.h"

#include <utility>

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

namespace {

// The id of a section or key name: the game's CRC over its bytes (the
// callers construct a CRCEngine and feed the name once).
int NameId(char const * name)
{
	CRCEngine crc;
	return static_cast<int>(crc(name, static_cast<int>(std::strlen(name))));
}

// strdup: the copies are freed with free() by the destructors.
char * Duplicate(char const * text)
{
	std::size_t const size = std::strlen(text) + 1;
	char * copy = static_cast<char *>(std::malloc(size));
	if (copy != nullptr) {
		std::memcpy(copy, text, size);
	}
	return copy;
}

// Frees a chain of comment lines: the text with free(), the node with
// operator delete. The head pointer is left null.
void FreeComments(INIClass::INIComment *& head)
{
	while (head != nullptr) {
		std::free(head->Value);
		INIClass::INIComment * next = head->Next;
		::operator delete(head);
		head = next;
	}
}

// Returns true when `text` is null or empty (the readers treat both alike).
bool Empty(char const * text)
{
	return text == nullptr || *text == '\0';
}

// Whether a line read by Load is a section header: after the leading
// bytes of 0x20 and below, a '[' with a ']' somewhere after it.
bool IsSectionLine(char const * line)
{
	char const * p = line;
	while (*p != '\0' && static_cast<unsigned char>(*p) <= 0x20) {
		++p;
	}
	return *p == '[' && std::strchr(p, ']') != nullptr;
}

// Adds a comment node for `line` at the end of the chain `head`..`tail`
// (operator new, no constructor). Clears `withComments` when memory runs
// out, as the original does.
void AppendComment(char const * line, INIClass::INIComment *& head, INIClass::INIComment *& tail, bool & withComments)
{
	INIClass::INIComment * node = static_cast<INIClass::INIComment *>(::operator new(sizeof(INIClass::INIComment), std::nothrow));
	if (node == nullptr) {
		withComments = false;
		return;
	}
	node->Value = nullptr;
	node->Next = nullptr;
	if (tail != nullptr) {
		tail->Next = node;
	} else {
		head = node;
	}
	tail = node;
	node->Value = Duplicate(line);
}

} // namespace

// gamemd 0x52AF00 INIClass::INIEntry::INIEntry(char *, char *, INIComment *, char *, int, int, int)
INIClass::INIEntry::INIEntry(char * key, char * value, INIComment * comments, char * commentString,
	int commentCursor, int preIndentCursor, int postIndentCursor)
	: Key(key)
	, Value(value)
	, Comments(comments)
	, CommentString(commentString)
	, PreIndentCursor(preIndentCursor)
	, PostIndentCursor(postIndentCursor)
	, CommentCursor(commentCursor)
{
}

// gamemd 0x52AAF0 INIClass::INIEntry::~INIEntry()
// gamemd 0x52AD50 INIClass::INIEntry::~INIEntry() (deleting)
INIClass::INIEntry::~INIEntry()
{
	std::free(Key);
	Key = nullptr;
	std::free(Value);
	Value = nullptr;
	FreeComments(Comments);
	std::free(CommentString);
	CommentString = nullptr;
	// The GenericNode destructor, inlined: leave the list.
	Unlink();
}

// Inlined into INIClass::WriteString (0x528660) and the file reader.
INIClass::INISection::INISection(char * name)
	: Name(name)
	, Comments(nullptr)
{
}

// gamemd 0x52AB80 INIClass::INISection::~INISection()
// gamemd 0x52AE00 INIClass::INISection::~INISection() (deleting)
INIClass::INISection::~INISection()
{
	std::free(Name);
	Name = nullptr;
	// Deleting an entry unlinks it, so the first entry changes each time.
	while (IsLinked(Entries.FirstLink())) {
		delete Entries.First();
	}
	EntryIndex.Clear();
	FreeComments(Comments);
	// The index is cleared a second time by its own (inlined) destructor,
	// then the Entries list and the node base unlink themselves.
	EntryIndex.Clear();
	Unlink();
}

// gamemd 0x535AA0 INIClass::INIClass()
INIClass::INIClass()
	: CurrentSectionName(nullptr)
	, CurrentSection(nullptr)
	, LineComments(nullptr)
{
}

// gamemd 0x5256F0 INIClass::~INIClass()
// gamemd 0x4F2810 INIClass::~INIClass() (deleting)
// gamemd 0x40E4A0 CCINIClass::~CCINIClass() (deleting)
// (The two deleting copies are slot 0 of INIClass's vtable 0x7EA5F4 and
// of CCINIClass's 0x7E1AF4: this body, then operator delete when bit 0
// of the flag is set. CCINIClass adds nothing to destroy, so its
// implicit destructor is this one.)
INIClass::~INIClass()
{
	Clear(nullptr, nullptr);
	// The section index's destructor (inlined), then the Sections list's.
	SectionIndex.Clear();
}

// gamemd 0x526B00 INIClass::Reset()
void INIClass::Reset()
{
	CurrentSectionName = nullptr;
	CurrentSection = nullptr;
}

// gamemd 0x5257C0 INIClass::Clear(const char *, char *)
bool INIClass::Clear(char const * section, char const * entry)
{
	CurrentSectionName = nullptr;
	CurrentSection = nullptr;

	if (section == nullptr) {
		if constexpr (Library::Points) {
			// LIBRARY Delta4 $Inherits= (Phobos 0.4): its sections go.
			Library::Delta4::Ini_Sections_Freed(this, nullptr);
		}
		while (IsLinked(Sections.FirstLink())) {
			delete Sections.First();
		}
		SectionIndex.Clear();
		FreeComments(LineComments);
		return true;
	}

	int const sectionId = NameId(section);
	if (!SectionIndex.Is_Present(sectionId)) {
		return true;
	}
	INISection * found = SectionIndex[sectionId];
	if (found == nullptr) {
		return true;
	}

	if (entry == nullptr) {
		// The index is searched by the CRC of the stored name, not of the
		// argument (the same value unless two names collide).
		SectionIndex.Remove_Index(NameId(found->Name));
		if constexpr (Library::Points) {
			// LIBRARY Delta4 $Inherits= (Phobos 0.4): the section goes.
			Library::Delta4::Ini_Sections_Freed(this, found);
		}
		delete found;
		return true;
	}

	int const entryId = NameId(entry);
	if (!found->EntryIndex.Is_Present(entryId)) {
		return true;
	}
	INIEntry * item = found->EntryIndex[entryId];
	if (item == nullptr) {
		return true;
	}
	// Remove_Index inlined: a search that fails here (it cannot, the entry
	// was just found) would leave the entry indexed but deleted.
	found->EntryIndex.Remove_Index(NameId(item->Key));
	delete item;
	return true;
}

INIClass::INISection * INIClass::FindSection(char const * section)
{
	// The cache compares the pointer, not the text; a cached null section
	// (after a failed lookup of the same pointer) is returned as null.
	if (section == CurrentSectionName) {
		return CurrentSection;
	}
	int const id = NameId(section);
	if (SectionIndex.Count() != 0 && SectionIndex.Is_Present(id)) {
		INISection * found = SectionIndex[id];
		if (found != nullptr) {
			CurrentSection = found;
			CurrentSectionName = const_cast<char *>(section);
			return found;
		}
	}
	CurrentSectionName = nullptr;
	CurrentSection = nullptr;
	return nullptr;
}

INIClass::INIEntry * INIClass::FindEntry(INISection * section, char const * key)
{
	int const id = NameId(key);
	if (section->EntryIndex.Count() == 0 || !section->EntryIndex.Is_Present(id)) {
		if constexpr (Library::Points) {
			// LIBRARY Delta4 $Inherits= (Phobos 0.4, -Inheritance): a
			// parent section's entry.
			return static_cast<INIEntry *>(Library::Delta4::Inherited_Entry(section, key));
		}
		return nullptr;
	}
	return section->EntryIndex[id];
}

// gamemd 0x526810 INIClass::GetSection(const char *)
INIClass::INISection * INIClass::GetSection(char const * section)
{
	if (section == nullptr) {
		return nullptr;
	}
	int const id = NameId(section);
	// Does not touch the CurrentSection cache.
	if (SectionIndex.Count() == 0 || !SectionIndex.Is_Present(id)) {
		return nullptr;
	}
	return SectionIndex[id];
}

// gamemd 0x526B10 INIClass::GetEntry(const char *, const char *) (?)
INIClass::INIEntry * INIClass::GetEntry(char const * section, char const * key)
{
	INISection * found;
	if (section == CurrentSectionName) {
		found = CurrentSection;
	} else {
		if (section == nullptr) {
			CurrentSectionName = nullptr;
			CurrentSection = nullptr;
			return nullptr;
		}
		found = FindSection(section);
	}
	if (found == nullptr || key == nullptr) {
		return nullptr;
	}
	return FindEntry(found, key);
}

// gamemd 0x526960 INIClass::GetKeyCount(const char *)
int INIClass::GetKeyCount(char const * section)
{
	if (section == nullptr) {
		return 0;
	}
	int const id = NameId(section);
	if (SectionIndex.Count() == 0 || !SectionIndex.Is_Present(id)) {
		return 0;
	}
	INISection * found = SectionIndex[id];
	if (found == nullptr) {
		return 0;
	}
	return found->EntryIndex.Count();
}

// gamemd 0x526A30 INIClass::GetKeyCount(Wstring &) (?)
int INIClass::GetKeyCount(Wstring & section)
{
	// The same body as the char version over the string's buffer (which is
	// never null: PeekBuffer gives "" for an empty Wstring).
	char const * name = section.PeekBuffer();
	if (name == nullptr) {
		return 0;
	}
	return GetKeyCount(name);
}

// gamemd 0x526CC0 INIClass::GetKeyName(const char *, int)
char const * INIClass::GetKeyName(char const * section, int index)
{
	if (section == nullptr) {
		return nullptr;
	}
	int const id = NameId(section);
	if (SectionIndex.Count() == 0 || !SectionIndex.Is_Present(id)) {
		return nullptr;
	}
	INISection * found = SectionIndex[id];
	if (found == nullptr || index >= found->EntryIndex.Count()) {
		return nullptr;
	}
	// A negative index walks to the end of the list and gives null.
	for (GenericNode * node = found->Entries.FirstLink(); IsLinked(node); node = node->Next()) {
		if (index == 0) {
			return static_cast<INIEntry *>(node)->Key;
		}
		--index;
	}
	return nullptr;
}

// gamemd 0x526D90 INIClass::GetKeyName(Wstring &, int) (?)
Wstring INIClass::GetKeyName(Wstring & section, int index)
{
	char const * name = section.PeekBuffer();
	char const * key = name != nullptr ? GetKeyName(name, index) : nullptr;
	// Wstring(nullptr) is the empty string.
	return Wstring(key);
}

// gamemd 0x528A10 INIClass::ReadString(const char *, const char *, const char *, char *, size_t)
int INIClass::ReadString(char const * section, char const * key, char const * defaultValue, char * buffer, std::size_t size)
{
	// The size is compared as a signed number: a huge size_t counts as too
	// small.
	if (buffer == nullptr || static_cast<int>(size) < 2 || section == nullptr || key == nullptr) {
		return 0;
	}

	char const * value = defaultValue;
	INISection * found = FindSection(section);
	if (found != nullptr) {
		INIEntry * entry = FindEntry(found, key);
		if (entry != nullptr && entry->Value != nullptr) {
			value = entry->Value;
		}
	}

	if (value == nullptr) {
		*buffer = '\0';
		return 0;
	}
	std::strncpy(buffer, value, size);
	buffer[size - 1] = '\0';
	strtrim(buffer);
	return static_cast<int>(std::strlen(buffer));
}

// gamemd 0x528660 INIClass::WriteString(const char *, const char *, const char *)
bool INIClass::WriteString(char const * section, char const * key, char const * value)
{
	if (section == nullptr || key == nullptr) {
		return false;
	}

	int const sectionId = NameId(section);
	INISection * found = SectionIndex.Is_Present(sectionId) ? SectionIndex[sectionId] : nullptr;
	if (found == nullptr) {
		char * name = Duplicate(section);
		found = new (std::nothrow) INISection(name);
		if (found == nullptr) {
			return false;
		}
		Sections.AddTail(found);
		// When the index cannot grow the section stays in the list but is
		// never found again, as in the original.
		SectionIndex.Add_Index(NameId(found->Name), found);
	}

	// An existing entry is deleted, but its comments and columns move to
	// the new one.
	INIComment * comments = nullptr;
	char * commentString = nullptr;
	int commentCursor = 0;
	int preIndent = 0;
	int postIndent = 0;
	int const keyId = NameId(key);
	INIEntry * old = found->EntryIndex.Is_Present(keyId) ? found->EntryIndex[keyId] : nullptr;
	if (old != nullptr) {
		commentString = old->CommentString;
		commentCursor = old->CommentCursor;
		comments = old->Comments;
		preIndent = old->PreIndentCursor;
		postIndent = old->PostIndentCursor;
		old->Comments = nullptr;
		old->CommentString = nullptr;
		found->EntryIndex.Remove_Index(NameId(old->Key));
		delete old;
	}

	if (Empty(value)) {
		// Deleting the key is all an empty value does.
		return true;
	}

	// The original copies the value before the key.
	char * valueCopy = Duplicate(value);
	char * keyCopy = Duplicate(key);
	INIEntry * entry = new (std::nothrow) INIEntry(keyCopy, valueCopy, comments, commentString,
		commentCursor, preIndent, postIndent);
	if (entry == nullptr) {
		std::free(commentString);
		FreeComments(comments);
		return false;
	}
	found->Entries.AddTail(entry);
	found->EntryIndex.Add_Index(NameId(entry->Key), entry);
	return true;
}

// gamemd 0x5289E0 INIClass::WriteString(Wstring &, Wstring &, Wstring &) (?)
bool INIClass::WriteString(Wstring & section, Wstring & key, Wstring & value)
{
	return WriteString(section.PeekBuffer(), key.PeekBuffer(), value.PeekBuffer());
}

// gamemd 0x5276D0 INIClass::ReadInteger(const char *, const char *, int)
int INIClass::ReadInteger(char const * section, char const * key, int defaultValue)
{
	if (section == nullptr || key == nullptr) {
		return defaultValue;
	}
	INISection * found = FindSection(section);
	if (found == nullptr) {
		return defaultValue;
	}
	INIEntry * entry = FindEntry(found, key);
	if (entry == nullptr || entry->Value == nullptr) {
		return defaultValue;
	}
	char const * value = entry->Value;
	if (*value == '$') {
		// A failed scan leaves the default.
		std::sscanf(value, "$%x", reinterpret_cast<unsigned *>(&defaultValue));
		return defaultValue;
	}
	// The last character is tested; an empty value would read the byte
	// before the string (a value is never stored empty, see WriteString).
	if (std::tolower(static_cast<unsigned char>(value[std::strlen(value) - 1])) == 'h') {
		std::sscanf(value, "%xh", reinterpret_cast<unsigned *>(&defaultValue));
		return defaultValue;
	}
	return std::atoi(value);
}

// gamemd 0x5278F0 INIClass::ReadInteger(Wstring &, Wstring &, int) (?)
int INIClass::ReadInteger(Wstring & section, Wstring & key, int defaultValue)
{
	return ReadInteger(section.PeekBuffer(), key.PeekBuffer(), defaultValue);
}

// gamemd 0x5275C0 INIClass::WriteInteger(const char *, const char *, int, bool)
bool INIClass::WriteInteger(char const * section, char const * key, int value, int format)
{
	char buffer[512];
	char const * pattern = format == 1 ? "%Xh" : format == 2 ? "$%X" : "%d";
	std::snprintf(buffer, sizeof(buffer), pattern, value);
	return WriteString(section, key, buffer);
}

// gamemd 0x527640 INIClass::WriteInteger(Wstring &, Wstring &, int, int) (?)
bool INIClass::WriteInteger(Wstring & section, Wstring & key, int value, int format)
{
	return WriteInteger(section.PeekBuffer(), key.PeekBuffer(), value, format);
}

// gamemd 0x5295F0 INIClass::ReadBool(const char *, const char *, bool)
bool INIClass::ReadBool(char const * section, char const * key, bool defaultValue)
{
	if (section == nullptr || key == nullptr) {
		return defaultValue;
	}
	INISection * found = FindSection(section);
	if (found == nullptr) {
		return defaultValue;
	}
	INIEntry * entry = FindEntry(found, key);
	if (entry != nullptr && entry->Value != nullptr) {
		switch (std::toupper(static_cast<unsigned char>(entry->Value[0]))) {
		case '0':
		case 'F':
		case 'N':
			return false;
		case '1':
		case 'T':
		case 'Y':
			return true;
		}
	}
	return defaultValue;
}

// gamemd 0x529560 INIClass::WriteBool(const char *, const char *, bool)
bool INIClass::WriteBool(char const * section, char const * key, bool value)
{
	return WriteString(section, key, value ? "yes" : "no");
}

// gamemd 0x5295A0 INIClass::WriteBool(Wstring &, Wstring &, bool) (?)
bool INIClass::WriteBool(Wstring & section, Wstring & key, bool value)
{
	return WriteBool(section.PeekBuffer(), key.PeekBuffer(), value);
}

// gamemd 0x5283D0 INIClass::ReadDouble(const char *, const char *, double)
double INIClass::ReadDouble(char const * section, char const * key, double defaultValue)
{
	if (section == nullptr || key == nullptr) {
		return defaultValue;
	}
	INISection * found = FindSection(section);
	if (found == nullptr) {
		return defaultValue;
	}
	INIEntry * entry = FindEntry(found, key);
	if (entry == nullptr || entry->Value == nullptr) {
		return defaultValue;
	}
	// Scanned as a float, so the value has single precision; the scan's
	// float conversion is the C runtime's (library.tsv: sscanf). The scan
	// target is the stack slot of the section argument, so a text that is
	// not a number gives the section pointer's bits read as a float; that
	// garbage is 0 here.
	float single = 0.0f;
	{
		FPU::Nearest const nearest; // the C runtime's text to float
		std::sscanf(entry->Value, "%f", &single);
	}
	double result = static_cast<double>(single);
	if (std::strchr(entry->Value, '%') != nullptr) {
		result = result * 0.01;
	}
	return result;
}

// gamemd 0x5285B0 INIClass::WriteDouble(const char *, const char *, double)
bool INIClass::WriteDouble(char const * section, char const * key, double value)
{
	char buffer[512];
	{
		FPU::Nearest const nearest; // the C runtime's float to text
		std::snprintf(buffer, sizeof(buffer), "%f", value);
	}
	return WriteString(section, key, buffer);
}

// gamemd 0x529880 INIClass::ReadPoint2D(Point2D &, const char *, const char *, Point2D &)
Point2D & INIClass::ReadPoint2D(Point2D & result, char const * section, char const * key, Point2D & defaultValue)
{
	// The two scan targets are the stack slots of the key's CRC and of the
	// section argument (the section's CRC when it was looked up, the name
	// pointer when it came from the cache); a text with only one number
	// leaves that garbage in Y. Reproduced with the CRCs; the pointer case
	// takes the low 32 bits of the pointer.
	char const * value = "";
	int x = 0;
	int y = 0;
	if (section != nullptr && key != nullptr) {
		INISection * found;
		if (section == CurrentSectionName) {
			found = CurrentSection;
			y = static_cast<int>(reinterpret_cast<std::uintptr_t>(section));
		} else {
			y = NameId(section);
			found = FindSection(section);
		}
		if (found != nullptr) {
			x = NameId(key);
			INIEntry * entry = FindEntry(found, key);
			if (entry != nullptr && entry->Value != nullptr) {
				value = entry->Value;
			}
		}
	}
	if (value != nullptr) {
		char buffer[64];
		std::strncpy(buffer, value, sizeof(buffer));
		buffer[sizeof(buffer) - 1] = '\0';
		strtrim(buffer);
		if (*buffer != '\0') {
			std::sscanf(buffer, "%d,%d", &x, &y);
			result.X = x;
			result.Y = y;
			return result;
		}
	}
	result = defaultValue;
	return result;
}

// gamemd 0x529A30 INIClass::ReadPoint2D(Point2D &, Wstring &, Wstring &, Point2D &) (?)
Point2D & INIClass::ReadPoint2D(Point2D & result, Wstring & section, Wstring & key, Point2D & defaultValue)
{
	// Same as the char version except for the garbage of a half-parsed
	// text: the second slot is the default's address there.
	char const * sectionName = section.PeekBuffer();
	char const * keyName = key.PeekBuffer();
	char const * value = "";
	int x = 0;
	int y = static_cast<int>(reinterpret_cast<std::uintptr_t>(&defaultValue));
	if (sectionName != nullptr && keyName != nullptr) {
		INISection * found;
		if (sectionName == CurrentSectionName) {
			found = CurrentSection;
		} else {
			found = FindSection(sectionName);
		}
		if (found != nullptr) {
			x = NameId(keyName);
			INIEntry * entry = FindEntry(found, keyName);
			if (entry != nullptr && entry->Value != nullptr) {
				value = entry->Value;
			}
		}
	}
	if (value != nullptr) {
		char buffer[64];
		std::strncpy(buffer, value, sizeof(buffer));
		buffer[sizeof(buffer) - 1] = '\0';
		strtrim(buffer);
		if (*buffer != '\0') {
			std::sscanf(buffer, "%d,%d", &x, &y);
			result.X = x;
			result.Y = y;
			return result;
		}
	}
	result = defaultValue;
	return result;
}

// gamemd 0x5297E0 INIClass::Write2Integers(const char *, const char *, int *)
bool INIClass::Write2Integers(char const * section, char const * key, int const * values)
{
	char buffer[56];
	std::snprintf(buffer, sizeof(buffer), "%d,%d", values[0], values[1]);
	return WriteString(section, key, buffer);
}

// gamemd 0x529820 INIClass::Write2Integers(Wstring &, Wstring &, int *) (?)
bool INIClass::Write2Integers(Wstring & section, Wstring & key, int const * values)
{
	return Write2Integers(section.PeekBuffer(), key.PeekBuffer(), values);
}

// gamemd 0x529CA0 INIClass::ReadPoint3D(CoordStruct &, const char *, const char *, CoordStruct &)
CoordStruct & INIClass::ReadPoint3D(CoordStruct & result, char const * section, char const * key, CoordStruct & defaultValue)
{
	// As ReadPoint2D; the third scan target is the slot of the default
	// argument, so a short text leaves the default's address in Z.
	char const * value = "";
	int x = 0;
	int y = 0;
	int z = static_cast<int>(reinterpret_cast<std::uintptr_t>(&defaultValue));
	if (section != nullptr && key != nullptr) {
		INISection * found;
		if (section == CurrentSectionName) {
			found = CurrentSection;
			y = static_cast<int>(reinterpret_cast<std::uintptr_t>(section));
		} else {
			y = NameId(section);
			found = FindSection(section);
		}
		if (found != nullptr) {
			x = NameId(key);
			INIEntry * entry = FindEntry(found, key);
			if (entry != nullptr && entry->Value != nullptr) {
				value = entry->Value;
			}
		}
	}
	if (value != nullptr) {
		char buffer[64];
		std::strncpy(buffer, value, sizeof(buffer));
		buffer[sizeof(buffer) - 1] = '\0';
		strtrim(buffer);
		if (*buffer != '\0') {
			std::sscanf(buffer, "%d,%d,%d", &x, &y, &z);
			result.X = x;
			result.Y = y;
			result.Z = z;
			return result;
		}
	}
	result = defaultValue;
	return result;
}

// gamemd 0x527CC0 INIClass::Read4Integers(int *, const char *, const char *, int *) (?)
int * INIClass::Read4Integers(int * result, char const * section, char const * key, int const * defaultValue)
{
	// A null name gives the defaults; a missing entry parses the built-in
	// "0,0,0,0" instead, so it gives zeros.
	char const * value = "0,0,0,0";
	if (section == nullptr || key == nullptr) {
		for (int i = 0; i < 4; ++i) {
			result[i] = defaultValue[i];
		}
		return result;
	}
	INISection * found = section == CurrentSectionName ? CurrentSection : FindSection(section);
	if (found != nullptr) {
		INIEntry * entry = FindEntry(found, key);
		if (entry != nullptr && entry->Value != nullptr) {
			value = entry->Value;
		}
	}
	if (value != nullptr) {
		char buffer[64];
		std::strncpy(buffer, value, sizeof(buffer));
		buffer[sizeof(buffer) - 1] = '\0';
		strtrim(buffer);
		if (*buffer != '\0') {
			// The scan targets start out as the defaults (as the executable
			// starts them).
			int values[4] = {defaultValue[0], defaultValue[1], defaultValue[2], defaultValue[3]};
			std::sscanf(buffer, "%d,%d,%d,%d", &values[0], &values[1], &values[2], &values[3]);
			for (int i = 0; i < 4; ++i) {
				result[i] = values[i];
			}
			return result;
		}
	}
	for (int i = 0; i < 4; ++i) {
		result[i] = defaultValue[i];
	}
	return result;
}

// gamemd 0x527F20 INIClass::Read4Integers(int *, Wstring &, Wstring &, int *) (?)
int * INIClass::Read4Integers(int * result, Wstring & section, Wstring & key, int const * defaultValue)
{
	return Read4Integers(result, section.PeekBuffer(), key.PeekBuffer(), defaultValue);
}

// gamemd 0x527C10 INIClass::Write4Integers(const char *, const char *, int *) (?)
bool INIClass::Write4Integers(char const * section, char const * key, int const * values)
{
	char buffer[64];
	std::snprintf(buffer, sizeof(buffer), "%d,%d,%d,%d", values[0], values[1], values[2], values[3]);
	return WriteString(section, key, buffer);
}

// gamemd 0x52A760 INIClass::ReadTime(const char *, const char *, int)
int INIClass::ReadTime(char const * section, char const * key, int defaultValue)
{
	if (section == nullptr || key == nullptr) {
		return defaultValue;
	}
	INISection * found = FindSection(section);
	if (found == nullptr) {
		return defaultValue;
	}
	INIEntry * entry = FindEntry(found, key);
	if (entry == nullptr || entry->Value == nullptr) {
		return defaultValue;
	}
	int hours = 0;
	int minutes = 0;
	int seconds = 0;
	std::sscanf(entry->Value, "%02d:%02d:%02d", &hours, &minutes, &seconds);
	// Seconds times 60: the game clock ticks sixty times a second.
	return (seconds + (minutes + hours * 60) * 60) * 60;
}

// gamemd 0x52A940 INIClass::WriteTime(const char *, const char *, int)
bool INIClass::WriteTime(char const * section, char const * key, int value)
{
	char buffer[32];
	int const minutes = (value / 60) / 60;
	std::snprintf(buffer, sizeof(buffer), "%02d:%02d:%02d", minutes / 60, minutes % 60, (value / 60) % 60);
	return WriteString(section, key, buffer);
}

// gamemd 0x528F00 INIClass::ReadUnicodeString(const char *, const char *, const wchar_t *, wchar_t *, size_t)
int INIClass::ReadUnicodeString(char const * section, char const * key, WideChar const * defaultValue, WideChar * buffer, std::size_t size)
{
	// The executable parses into a 20,480-byte stack buffer with strncpy
	// and no terminator: a value that long is not terminated there, and
	// the trim and the parse read on past the buffer.
	static std::size_t const TextSize = 0x5000;
	char * text = nullptr;
	if (section != nullptr && key != nullptr) {
		INISection * found = FindSection(section);
		if (found != nullptr) {
			INIEntry * entry = FindEntry(found, key);
			if (entry != nullptr && entry->Value != nullptr) {
				text = new char[TextSize];
				std::strncpy(text, entry->Value, TextSize);
				if constexpr (Fixes::Enabled) {
					// FIX UnicodeStringTextTerminator: the executable leaves
					// a value of 20,480 characters or more unterminated in
					// its buffer (the trim and the parse read on past it);
					// this terminates it at the buffer's last byte.
					text[TextSize - 1] = '\0';
				}
				strtrim(text);
				if (*text == '\0') {
					delete[] text;
					text = nullptr;
				}
			}
		}
	}

	if (text != nullptr) {
		WideChar * out = buffer;
		std::size_t left = size;
		for (char * token = std::strtok(text, ","); token != nullptr && left != 0; --left) {
			int unit = 0;
			std::sscanf(token, "%x", reinterpret_cast<unsigned *>(&unit));
			*out++ = static_cast<WideChar>(unit);
			token = std::strtok(nullptr, ",");
		}
		// The terminator goes at out even when all `size` units were
		// filled: one unit past the buffer.
		if constexpr (Fixes::Enabled) {
			// FIX UnicodeStringTerminatorBound: the executable terminates
			// at out even when all `size` units were filled, one unit past
			// the buffer; this makes the last unit the terminator instead.
			if (out == buffer + size) {
				--out;
			}
		}
		*out = 0;
		delete[] text;
	} else {
		// wcsncpy: copies up to `size` units and pads with zeros; a default
		// of `size` or more units leaves the buffer unterminated, as in the
		// original (the length below then runs on).
		std::size_t i = 0;
		for (; i < size && defaultValue[i] != 0; ++i) {
			buffer[i] = defaultValue[i];
		}
		for (; i < size; ++i) {
			buffer[i] = 0;
		}
	}

	int length = 0;
	while (buffer[length] != 0) {
		++length;
	}
	return length;
}

// gamemd 0x528E00 INIClass::WriteUnicodeString(const char *, const char *, const wchar_t *)
bool INIClass::WriteUnicodeString(char const * section, char const * key, WideChar const * text)
{
	if (text == nullptr) {
		return false;
	}
	std::size_t length = 0;
	while (text[length] != 0) {
		++length;
	}
	// Each unit becomes its hexadecimal digits and a comma. The original
	// allocates length * 8 + 1 bytes, which a unit of 0x8000 or more (eight
	// digits, see below) plus its comma overruns; nine per unit here.
	char * buffer = new (std::nothrow) char[length * 9 + 1];
	if (buffer == nullptr) {
		return false;
	}
	buffer[0] = '\0';
	char * end = buffer;
	for (WideChar const * p = text; *p != 0; ++p) {
		// _itoa(value, end, 16) on the unit read as a signed short: units
		// from 0x8000 up come out sign-extended ("ffff8000").
		unsigned const unit = static_cast<unsigned>(static_cast<int>(static_cast<std::int16_t>(*p)));
		end += std::sprintf(end, "%x", unit);
		*end++ = ',';
		*end = '\0';
	}
	bool const written = WriteString(section, key, buffer);
	delete[] buffer;
	return written;
}

// gamemd 0x528ED0 INIClass::WriteUnicodeString(Wstring &, Wstring &, WideWstring &) (?)
bool INIClass::WriteUnicodeString(Wstring & section, Wstring & key, WideWstring & text)
{
	return WriteUnicodeString(section.PeekBuffer(), key.PeekBuffer(), text.PeekBuffer());
}

// gamemd 0x5271C0 INIClass::WriteTextBlock(const char *, const char *) (?)
bool INIClass::WriteTextBlock(char const * section, char const * text)
{
	// The entry is the `sub esp, 0xA4` at 0x5271C0 (an earlier seed began
	// at 0x5271E0, the `push ebx` after this early return): a null section
	// writes nothing and answers false.
	if (section == nullptr) {
		return false;
	}
	Clear(section, nullptr);
	if (text == nullptr) {
		return true;
	}
	int index = 1;
	while (*text != '\0') {
		char line[76];
		std::strncpy(line, text, 75);
		line[75] = '\0';
		char key[32];
		std::snprintf(key, sizeof(key), "%d", index);

		int length = static_cast<int>(std::strlen(line));
		if (length < 1) {
			break;
		}
		if (length > 74) {
			// A full line is cut back to the last blank so words stay
			// whole; a line with no blank at all ends the block.
			while (line[length] == '\0' || static_cast<unsigned char>(line[length]) > ' ') {
				--length;
				if (length == 0) {
					return true;
				}
			}
			line[length] = '\0';
		}
		strtrim(line);
		WriteString(section, key, line);
		++index;
		text += length;
	}
	return true;
}

// gamemd 0x526470 INIClass::Save(Pipe &) (?)
int INIClass::Save(Pipe & pipe)
{
	static char const CRLF[] = "\r\n";
	char spaces[513];
	std::memset(spaces, ' ', 512);
	spaces[512] = '\0';

	CurrentSectionName = nullptr;
	CurrentSection = nullptr;

	int total = 0;
	for (GenericNode * sectionNode = Sections.FirstLink(); IsLinked(sectionNode); sectionNode = sectionNode->Next()) {
		INISection * section = static_cast<INISection *>(sectionNode);
		// A blank line between sections, unless comments lead this one.
		if (total > 0 && section->Comments == nullptr) {
			total += pipe.Put(CRLF, 2);
		}
		for (INIComment * comment = section->Comments; comment != nullptr; comment = comment->Next) {
			if (comment->Value != nullptr) {
				total += pipe.Put(comment->Value, static_cast<int>(std::strlen(comment->Value)));
				total += pipe.Put(CRLF, 2);
			}
		}
		total += pipe.Put("[", 1);
		total += pipe.Put(section->Name, static_cast<int>(std::strlen(section->Name)));
		total += pipe.Put("]", 1);
		total += pipe.Put(CRLF, 2);

		for (GenericNode * entryNode = section->Entries.FirstLink(); IsLinked(entryNode); entryNode = entryNode->Next()) {
			INIEntry * entry = static_cast<INIEntry *>(entryNode);
			for (INIComment * comment = entry->Comments; comment != nullptr; comment = comment->Next) {
				if (comment->Value != nullptr) {
					total += pipe.Put(comment->Value, static_cast<int>(std::strlen(comment->Value)));
					total += pipe.Put(CRLF, 2);
				}
			}
			int const keyLength = static_cast<int>(std::strlen(entry->Key));
			int const valueLength = static_cast<int>(std::strlen(entry->Value));
			int padding = 0; // spaces written so far on this line

			// Spaces before '=' bring it to PreIndentCursor; at most 256.
			int pad = entry->PreIndentCursor - keyLength;
			if (pad > 0x100) {
				pad = 0x100;
			}
			total += pipe.Put(entry->Key, keyLength);
			if (pad > 0) {
				total += pipe.Put(spaces, pad);
				padding = pad;
			}
			total += pipe.Put("=", 1);

			// Spaces after '=' bring the value to PostIndentCursor.
			pad = entry->PostIndentCursor - padding - keyLength - 1;
			if (pad > 0x100) {
				pad = 0x100;
			}
			if (pad > 0) {
				total += pipe.Put(spaces, pad);
				padding += pad;
			}
			total += pipe.Put(entry->Value, valueLength);

			if (entry->CommentString != nullptr) {
				pad = entry->CommentCursor - padding - valueLength - keyLength - 1;
				if (pad > 0x100) {
					pad = 0x100;
				}
				if (pad > 0) {
					total += pipe.Put(spaces, pad);
				}
				total += pipe.Put(";", 1);
				total += pipe.Put(entry->CommentString, static_cast<int>(std::strlen(entry->CommentString)));
			}
			total += pipe.Put(CRLF, 2);
		}
	}

	for (INIComment * comment = LineComments; comment != nullptr; comment = comment->Next) {
		if (comment->Value != nullptr) {
			total += pipe.Put(comment->Value, static_cast<int>(std::strlen(comment->Value)));
			total += pipe.Put(CRLF, 2);
		}
	}
	return pipe.End() + total;
}

// gamemd 0x52A9E0 INIClass::ScanLineCursors(const char *, int &, int &, int &) (?)
char * INIClass::ScanLineCursors(char const * line, int & equalsCursor, int & valueCursor, int & commentCursor)
{
	equalsCursor = -1;
	valueCursor = -1;
	commentCursor = -1;
	char * comment = nullptr;
	int column = 0;
	for (char const * p = line; *p != '\0'; ++p) {
		unsigned char const c = static_cast<unsigned char>(*p);
		// The value starts at the first non-blank after '='.
		if (equalsCursor >= 0 && valueCursor < 0 && c > ' ') {
			valueCursor = column;
		}
		if (c == ';') {
			commentCursor = column;
			comment = const_cast<char *>(p + 1);
			break;
		}
		if (c == '\t') {
			column = (column & ~7) + 8;
		} else {
			if (c == '=' && equalsCursor < 0) {
				equalsCursor = column;
			}
			++column;
		}
	}
	// Cursors never set become 0, not -1 (x & ((x < 0) - 1)).
	if (equalsCursor < 0) {
		equalsCursor = 0;
	}
	if (valueCursor < 0) {
		valueCursor = 0;
	}
	if (commentCursor < 0) {
		commentCursor = 0;
	}
	return comment;
}

// gamemd 0x52AA90 INIClass::StripComments(char *) (?)
void INIClass::StripComments(char * line)
{
	if (line != nullptr) {
		char * comment = std::strchr(line, ';');
		if (comment != nullptr) {
			*comment = '\0';
			strtrim(line);
		}
	}
}

// gamemd 0x525A60 INIClass::Load(Straw &, bool)
bool INIClass::Load(Straw & file, bool withComments)
{
	CurrentSectionName = nullptr;
	CurrentSection = nullptr;

	// Loading into an object that already has sections merges through
	// WriteString and keeps no comments.
	bool const merging = SectionIndex.Count() > 0;
	if (merging) {
		withComments = false;
	}

	CacheStraw cache(0x1000);
	cache.Get_From(&file);

	// The 512-byte line buffer: Read_Line keeps 511 characters of a longer
	// line and discards the rest.
	// LIBRARY Gamma1 list lengths (0.1): lines of up to 4,095 characters.
	char line[Library::Points ? 0x1000 : 512];
	int lineSize = 512;
	if constexpr (Library::Points) {
		lineSize = Library::Gamma1::Line_Size(lineSize);
	}
	bool eof = false;
	INIComment * pending = nullptr;      // comment lines not yet attached
	INIComment * lastComment = nullptr;  // the chain's tail

	// The lines before the first section header.
	for (;;) {
		Read_Line(cache, line, lineSize, eof);
		if (eof) {
			// No section at all. With comments they become the line
			// comments and the load counts as done; without, it fails (a
			// chain left over from a failed allocation is freed first).
			if (withComments) {
				LineComments = pending;
				return true;
			}
			FreeComments(pending);
			return false;
		}
		if (IsSectionLine(line)) {
			break;
		}
		if (withComments) {
			AppendComment(line, pending, lastComment, withComments);
		}
	}

	if (merging) {
		// Every section header names the target of the entries after it;
		// the lines are not checked for the end of the text before they
		// are used, so a last line without a newline counts here.
		char sectionName[512];
		for (;;) {
			sectionName[0] = '\0';
			strtrim(line);
			if (line[0] == '[') {
				char * close = std::strchr(line, ']');
				if (close != nullptr) {
					*close = '\0';
				}
				std::strcpy(sectionName, line + 1);
			}
			bool header = false;
			for (;;) {
				int const length = Read_Line(cache, line, lineSize, eof);
				if (IsSectionLine(line)) {
					header = true;
					break;
				}
				char * semicolon = std::strchr(line, ';');
				if (semicolon != nullptr) {
					*semicolon = '\0';
					strtrim(line);
				}
				if (length != 0 && line[0] != ';' && line[0] != '=') {
					char * equals = std::strchr(line, '=');
					if (equals != nullptr) {
						*equals = '\0';
						++equals;
						strtrim(line);
						if (std::strlen(line) != 0) {
							strtrim(equals);
							if (std::strlen(equals) != 0 && !WriteString(sectionName, line, equals)) {
								return false;
							}
						}
					}
				}
				if (eof) {
					break;
				}
			}
			if (eof || !header) {
				break;
			}
		}
		// The line comments the object had are forgotten (not freed) and
		// replaced with the chain collected here, which is empty.
		LineComments = pending;
		if constexpr (Library::Points) {
			// LIBRARY Delta4 [$Include], $Inherits= (Phobos 0.4).
			Library::Delta4::Ini_Loaded(this);
		}
		return true;
	}

	// A fresh load: the old line comments go, then section after section.
	FreeComments(LineComments);
	for (;;) {
		// `line` holds a section header.
		strtrim(line);
		if (line[0] == '[') {
			char * close = std::strchr(line, ']');
			if (close != nullptr) {
				*close = '\0';
			}
		} else {
			line[0] = '\0';
			line[1] = '\0';
		}
		INISection * section = new (std::nothrow) INISection(nullptr);
		if (section == nullptr) {
			FreeComments(pending);
			Clear(nullptr, nullptr);
			return false;
		}
		section->Name = Duplicate(line + 1);
		section->Comments = pending;
		pending = nullptr;
		lastComment = nullptr;

		// The entries, up to the next header or the end.
		while (!eof) {
			int const length = Read_Line(cache, line, lineSize, eof);
			if (eof) {
				// A last line without a newline is dropped.
				break;
			}
			if (IsSectionLine(line)) {
				break;
			}
			if (withComments) {
				AppendComment(line, pending, lastComment, withComments);
			}
			int preIndent = 0;
			int postIndent = 0;
			int commentCursor = 0;
			char * commentString = nullptr;
			if (withComments) {
				commentString = ScanLineCursors(line, preIndent, postIndent, commentCursor);
				if (commentString != nullptr) {
					commentString = Duplicate(commentString);
				}
			}
			char * semicolon = std::strchr(line, ';');
			if (semicolon != nullptr) {
				*semicolon = '\0';
				strtrim(line);
			}
			if (length == 0 || line[0] == ';' || line[0] == '=') {
				std::free(commentString);
				continue;
			}
			char * equals = std::strchr(line, '=');
			if (equals == nullptr) {
				std::free(commentString);
				continue;
			}
			*equals = '\0';
			++equals;
			strtrim(line);
			if (std::strlen(line) == 0) {
				std::free(commentString);
				continue;
			}
			strtrim(equals);
			if (std::strlen(equals) == 0) {
				std::free(commentString);
				continue;
			}
			// The line is an entry, not a comment: the comment node just
			// made for it loses its text but stays in the chain (Save skips
			// nodes without text).
			if (withComments && lastComment != nullptr && lastComment->Value != nullptr) {
				std::free(lastComment->Value);
				lastComment->Value = nullptr;
			}
			// The original allocates the entry before copying the strings
			// (the value first, then the key); out of memory undoes the
			// whole load.
			char * valueCopy = Duplicate(equals);
			char * keyCopy = Duplicate(line);
			INIEntry * entry = new (std::nothrow) INIEntry(keyCopy, valueCopy, pending, commentString,
				commentCursor, preIndent, postIndent);
			if (entry == nullptr) {
				std::free(valueCopy);
				std::free(keyCopy);
				std::free(commentString);
				FreeComments(pending);
				delete section;
				Clear(nullptr, nullptr);
				return false;
			}
			pending = nullptr;
			lastComment = nullptr;
			// When the index cannot grow the entry stays in the list but is
			// never found, as in WriteString.
			section->EntryIndex.Add_Index(NameId(entry->Key), entry);
			section->Entries.AddTail(entry);
		}

		if (!withComments && !IsLinked(section->Entries.FirstLink())) {
			// A section without entries is dropped unless comments are kept.
			FreeComments(pending);
			delete section;
		} else {
			SectionIndex.Add_Index(NameId(section->Name), section);
			Sections.AddTail(section);
		}
		if (eof) {
			break;
		}
	}
	// The comments after the last entry.
	LineComments = pending;
	if constexpr (Library::Points) {
		// LIBRARY Delta4 [$Include], $Inherits= (Phobos 0.4).
		Library::Delta4::Ini_Loaded(this);
	}
	return true;
}

// gamemd 0x525A10 INIClass::Load(FileClass &, bool)
bool INIClass::Load(FileClass & file, bool withComments)
{
	CurrentSectionName = nullptr;
	CurrentSection = nullptr;
	FileStraw straw(&file);
	return Load(straw, withComments);
}

// gamemd 0x526420 INIClass::Save(FileClass &)
int INIClass::Save(FileClass & file)
{
	CurrentSectionName = nullptr;
	CurrentSection = nullptr;
	FilePipe pipe(&file);
	return Save(pipe);
}

// gamemd 0x528C00 INIClass::ReadString(Wstring &, Wstring &, Wstring &, Wstring &) (?)
int INIClass::ReadString(Wstring & section, Wstring & key, Wstring & defaultValue, Wstring & result)
{
	char const * value = defaultValue.PeekBuffer();
	char const * keyName = key.PeekBuffer();
	char const * sectionName = section.PeekBuffer();
	char buffer[1024];
	int length = 0;
	// The buffers are never null (PeekBuffer gives ""); a null one would
	// hand `result` the uninitialized buffer in the original. Empty here.
	buffer[0] = '\0';
	if (sectionName != nullptr && keyName != nullptr) {
		INISection * found = sectionName == CurrentSectionName ? CurrentSection : FindSection(sectionName);
		if (found != nullptr) {
			INIEntry * entry = FindEntry(found, keyName);
			if (entry != nullptr && entry->Value != nullptr) {
				value = entry->Value;
			}
		}
		if (value != nullptr) {
			// 1,023 characters copied, terminated at 1,022.
			std::strncpy(buffer, value, 0x3FF);
			buffer[0x3FE] = '\0';
			strtrim(buffer);
			length = static_cast<int>(std::strlen(buffer));
		}
	}
	// The original assigns the text to `result` in place (0x7B48D0, not
	// converted); a copy swapped in has the same effect.
	Wstring copy(buffer);
	std::swap(result.Buffer, copy.Buffer);
	return length;
}

// --- Wave 25b (middle range): the readers and writers found between the
// functions. ---------------------------------------------------------------

#include "platform/serverregistration.h"
#include "runtime/pkey.h"
#include "text/stringtable.h"

// gamemd 0x526950 INIClass::Section_Count() const (?)
int INIClass::Section_Count() const
{
	return SectionIndex.IndexCount; // +0x2C
}

// gamemd 0x52A4D0 INIClass::INISection::Find_Entry(char const *) (?)
INIClass::INIEntry * INIClass::INISection::Find_Entry(char const * key)
{
	if (key == nullptr) {
		return nullptr;
	}
	// Is_Present and the fetch in line: the table qsorted (0x7C8B48 with
	// the comparator 0x52B6A0) when not sorted, the archive tested, then
	// the binary search (0x52B6D0); the fetch answers the index's null
	// default (0xB78830) for an id not there.
	int const id = NameId(key);
	if (EntryIndex.Count() == 0 || !EntryIndex.Is_Present(id)) {
		return nullptr;
	}
	return EntryIndex[id];
}

// gamemd 0x5272B0 INIClass::ReadTextBlock(const char *, char *, size_t) (?)
int INIClass::ReadTextBlock(char const * section, char * buffer, std::size_t size)
{
	int left = static_cast<int>(size); // compared as a signed number
	if (left < 1) {
		return 0;
	}
	*buffer = '\0';
	if (left < 2) {
		return 0;
	}
	// GetKeyCount in line (the section by its CRC, not through the cache).
	int const count = GetKeyCount(section);
	int total = 0;
	if (count <= 0) {
		return 0;
	}
	int index = 0;
	do {
		if (index > 0) {
			*buffer++ = ' ';
			--left;
			++total;
		}
		// GetKeyName and ReadString (default "") in line, over what is
		// left of the buffer.
		char const * const key = GetKeyName(section, index);
		ReadString(section, key, "", buffer, static_cast<std::size_t>(left));
		int const length = static_cast<int>(std::strlen(buffer));
		left -= length;
		total += length;
		buffer += length;
	} while (left > 1 && ++index < count);
	return total;
}

// gamemd 0x527B90 INIClass::WriteClassID(const char *, const char *, CLSID const *) (?)
bool INIClass::WriteClassID(char const * section, char const * key, ClassID const * id)
{
	// StringFromCLSID (0x7E15EC) makes the text, WideCharToMultiByte
	// (0x7E124C, the ANSI code page) narrows it into 128 characters
	// (GetLastError, 0x7E1200, asked on failure and dropped), and the
	// executable frees the text with SysFreeString (OLEAUT32 ordinal 6,
	// 0x7E1364), not CoTaskMemFree. The text is computed here.
	WideChar wide[40];
	char text[0x80];
	text[0] = '\0';
	int const units = Platform::String_From_GUID(*id, wide, 40);
	for (int i = 0; i < units && i < static_cast<int>(sizeof(text)); ++i) {
		text[i] = static_cast<char>(wide[i]);
	}
	return WriteString(section, key, text); // 0x528660
}

// gamemd 0x527C60 INIClass::Write4Integers(Wstring &, Wstring &, int *) (?)
bool INIClass::Write4Integers(Wstring & section, Wstring & key, int const * values)
{
	// The two names through 0x7B5440 (PeekBuffer), then the char body in
	// line.
	return Write4Integers(section.PeekBuffer(), key.PeekBuffer(), values);
}

// gamemd 0x528170 INIClass::WriteHex(const char *, const char *, int) (?)
bool INIClass::WriteHex(char const * section, char const * key, int value)
{
	char buffer[512];
	std::snprintf(buffer, sizeof(buffer), "%X", value); // 0x825BD0
	return WriteString(section, key, buffer);
}

// gamemd 0x5281C0 INIClass::WriteHex(Wstring &, Wstring &, int) (?)
bool INIClass::WriteHex(Wstring & section, Wstring & key, int value)
{
	return WriteHex(section.PeekBuffer(), key.PeekBuffer(), value);
}

// gamemd 0x528220 INIClass::ReadHex(const char *, const char *, int) (?)
int INIClass::ReadHex(char const * section, char const * key, int defaultValue)
{
	if (section == nullptr || key == nullptr) {
		return defaultValue;
	}
	INISection * const found = FindSection(section); // through the cache
	if (found == nullptr) {
		return defaultValue;
	}
	INIEntry * const entry = FindEntry(found, key);
	if (entry == nullptr || entry->Value == nullptr) { // +0x10
		return defaultValue;
	}
	// sscanf (0x7CA530) with "%x" (0x825BD4) over the default.
	std::sscanf(entry->Value, "%x", reinterpret_cast<unsigned *>(&defaultValue));
	return defaultValue;
}

// gamemd 0x528600 INIClass::WriteDouble(Wstring &, Wstring &, double) (?)
bool INIClass::WriteDouble(Wstring & section, Wstring & key, double value)
{
	return WriteDouble(section.PeekBuffer(), key.PeekBuffer(), value);
}

// gamemd 0x529350 INIClass::ReadStringtableEntry(const char *, const char *, wchar_t *, const char *, size_t) (?)
int INIClass::ReadStringtableEntry(char const * section, char const * key, WideChar * buffer,
	char const * defaultLabel, std::size_t size)
{
	// The label; the executable leaves it uninitialized when a name is
	// null and looks that garbage up (or the default, when it happens to
	// start with a 0). Empty here, so the default is taken.
	char label[1024];
	label[0] = '\0';
	if (section != nullptr && key != nullptr) {
		INISection * const found = FindSection(section);
		if (found != nullptr) {
			INIEntry * const entry = FindEntry(found, key);
			if (entry != nullptr && entry->Value != nullptr) {
				std::strncpy(label, entry->Value, sizeof(label));
				label[sizeof(label) - 1] = '\0';
				strtrim(label); // 0x727CF0
			}
		}
	}
	// The debug print's file and line ride along: 1872 for the default,
	// 1874 for the label read.
	WideChar const * const text = label[0] == '\0'
		? StringTable::LoadString(defaultLabel, nullptr, "D:\\ra2mdpost\\Ini.CPP", 0x750)
		: StringTable::LoadString(label, nullptr, "D:\\ra2mdpost\\Ini.CPP", 0x752); // 0x734E60
	// wcsncpy (0x7CA422), the last unit forced to 0 (one before the buffer
	// with a size of zero: dropped), then wcslen (0x7CA405).
	std::size_t i = 0;
	for (; i < size && text[i] != 0; ++i) {
		buffer[i] = text[i];
	}
	for (; i < size; ++i) {
		buffer[i] = 0;
	}
	if (size != 0) {
		buffer[size - 1] = 0;
	}
	int length = 0;
	while (buffer[length] != 0) {
		++length;
	}
	return length;
}

// gamemd 0x529BF0 INIClass::WritePoint3D(const char *, const char *, CoordStruct *) (?)
bool INIClass::WritePoint3D(char const * section, char const * key, CoordStruct const * value)
{
	char buffer[56];
	std::snprintf(buffer, sizeof(buffer), "%d,%d,%d", value->X, value->Y, value->Z); // 0x8189B0
	return WriteString(section, key, buffer);
}

// gamemd 0x529C40 INIClass::WritePoint3D(Wstring &, Wstring &, CoordStruct *) (?)
bool INIClass::WritePoint3D(Wstring & section, Wstring & key, CoordStruct const * value)
{
	return WritePoint3D(section.PeekBuffer(), key.PeekBuffer(), value);
}

// gamemd 0x529E70 INIClass::ReadPoint3D(CoordStruct &, Wstring &, Wstring &, CoordStruct &) (?)
CoordStruct & INIClass::ReadPoint3D(CoordStruct & result, Wstring & section, Wstring & key, CoordStruct & defaultValue)
{
	// As the char form, but the scan's slots hold other words before it:
	// X the value's address, Y the default's address and Z an
	// uninitialized stack word (0 here), so a short text leaves those.
	char const * const keyName = key.PeekBuffer();
	char const * const sectionName = section.PeekBuffer();
	char const * value = ""; // 0x889F64
	if (sectionName != nullptr && keyName != nullptr) {
		INISection * const found = FindSection(sectionName);
		if (found != nullptr) {
			INIEntry * const entry = FindEntry(found, keyName);
			if (entry != nullptr && entry->Value != nullptr) {
				value = entry->Value;
			}
		}
		if (value != nullptr) {
			char buffer[64];
			std::strncpy(buffer, value, sizeof(buffer));
			buffer[sizeof(buffer) - 1] = '\0';
			strtrim(buffer);
			if (*buffer != '\0') {
				int x = static_cast<int>(reinterpret_cast<std::uintptr_t>(value));
				int y = static_cast<int>(reinterpret_cast<std::uintptr_t>(&defaultValue));
				int z = 0;
				std::sscanf(buffer, "%d,%d,%d", &x, &y, &z);
				result.X = x;
				result.Y = y;
				result.Z = z;
				return result;
			}
		}
	}
	result = defaultValue;
	return result;
}

namespace {

// A word's bits as the float slot sscanf would have left them.
float Float_Bits(std::uintptr_t word)
{
	unsigned const bits = static_cast<unsigned>(word);
	float value;
	std::memcpy(&value, &bits, sizeof(value));
	return value;
}

} // namespace

// gamemd 0x52A040 INIClass::WriteFloatPoint3D(const char *, const char *, float *) (?)
bool INIClass::WriteFloatPoint3D(char const * section, char const * key, float const * value)
{
	char buffer[56];
	{
		FPU::Nearest const nearest; // the C runtime's float to text
		std::snprintf(buffer, sizeof(buffer), "%f,%f,%f", static_cast<double>(value[0]),
			static_cast<double>(value[1]), static_cast<double>(value[2])); // 0x825BFC
	}
	return WriteString(section, key, buffer);
}

// gamemd 0x52A0A0 INIClass::WriteFloatPoint3D(Wstring &, Wstring &, float *) (?)
bool INIClass::WriteFloatPoint3D(Wstring & section, Wstring & key, float const * value)
{
	return WriteFloatPoint3D(section.PeekBuffer(), key.PeekBuffer(), value);
}

// gamemd 0x52A110 INIClass::ReadFloatPoint3D(float *, const char *, const char *, float *) (?)
float * INIClass::ReadFloatPoint3D(float * result, char const * section, char const * key, float const * defaultValue)
{
	// The scan's slots are the argument words: X the key's CRC, Y the
	// section's pointer (cached) or CRC, Z the default's address; a short
	// text leaves their bits as floats.
	if (section != nullptr && key != nullptr) {
		std::uintptr_t ySlot = reinterpret_cast<std::uintptr_t>(section);
		INISection * found;
		if (section == CurrentSectionName) {
			found = CurrentSection;
		} else {
			ySlot = static_cast<unsigned>(NameId(section));
			found = FindSection(section);
		}
		char const * value = ""; // 0x889F64
		if (found != nullptr) {
			INIEntry * const entry = FindEntry(found, key);
			if (entry != nullptr && entry->Value != nullptr) {
				value = entry->Value;
			}
		}
		char buffer[64];
		std::strncpy(buffer, value, sizeof(buffer));
		buffer[sizeof(buffer) - 1] = '\0';
		strtrim(buffer);
		if (*buffer != '\0') {
			float x = Float_Bits(static_cast<unsigned>(NameId(key)));
			float y = Float_Bits(ySlot);
			float z = Float_Bits(reinterpret_cast<std::uintptr_t>(defaultValue));
			{
				FPU::Nearest const nearest; // the C runtime's text to float
				std::sscanf(buffer, "%f,%f,%f", &x, &y, &z);
			}
			result[0] = x;
			result[1] = y;
			result[2] = z;
			return result;
		}
	}
	result[0] = defaultValue[0];
	result[1] = defaultValue[1];
	result[2] = defaultValue[2];
	return result;
}

// gamemd 0x52A2F0 INIClass::ReadFloatPoint3D(float *, Wstring &, Wstring &, float *) (?)
float * INIClass::ReadFloatPoint3D(float * result, Wstring & section, Wstring & key, float const * defaultValue)
{
	// As ReadPoint3D's Wstring form: X the value's address, Y the default's
	// address, Z an uninitialized stack word (0 here).
	char const * const keyName = key.PeekBuffer();
	char const * const sectionName = section.PeekBuffer();
	char const * value = ""; // 0x889F64
	if (sectionName != nullptr && keyName != nullptr) {
		INISection * const found = FindSection(sectionName);
		if (found != nullptr) {
			INIEntry * const entry = FindEntry(found, keyName);
			if (entry != nullptr && entry->Value != nullptr) {
				value = entry->Value;
			}
		}
		if (value != nullptr) {
			char buffer[64];
			std::strncpy(buffer, value, sizeof(buffer));
			buffer[sizeof(buffer) - 1] = '\0';
			strtrim(buffer);
			if (*buffer != '\0') {
				float x = Float_Bits(reinterpret_cast<std::uintptr_t>(value));
				float y = Float_Bits(reinterpret_cast<std::uintptr_t>(defaultValue));
				float z = 0.0f;
				{
					FPU::Nearest const nearest; // the C runtime's text to float
					std::sscanf(buffer, "%f,%f,%f", &x, &y, &z);
				}
				result[0] = x;
				result[1] = y;
				result[2] = z;
				return result;
			}
		}
	}
	result[0] = defaultValue[0];
	result[1] = defaultValue[1];
	result[2] = defaultValue[2];
	return result;
}

// gamemd 0x52A610 INIClass::PutPKey(PKey const &) (?)
bool INIClass::PutPKey(PKey const & key)
{
	unsigned char buffer[0x200];
	int length = key.EncodeModulus(buffer);     // 0x631FC0
	WriteUUBlock("PublicKey", buffer, length);  // 0x526E80; 0x825C14
	length = key.EncodeExponent(buffer);        // 0x631FE0
	WriteUUBlock("PrivateKey", buffer, length); // 0x825C08
	return true;
}

// gamemd 0x52AAC0 INIClass::Is_Section_Line(char const *) (?)
bool INIClass::Is_Section_Line(char const * line)
{
	// `line` in ECX (a __fastcall).
	if (line == nullptr) {
		return false;
	}
	while (*line != '\0' && static_cast<unsigned char>(*line) <= ' ') {
		++line;
	}
	return *line == '[' && std::strchr(line, ']') != nullptr; // 0x7CAF30
}
