#include "text/stringtable.h"

#include "library/alpha7.h"
#include "library/gamma1.h"
#include "library/gamma4.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "text/stricmp.h"

#include <cstdlib>
#include <cstring>

int StringTable::Language = 10;         // 0x845728 (Unknown)
char const * StringTable::FileName = nullptr;
char StringTable::FilePath[0x104] = {};
int StringTable::MaxLabelLen = 0;
int StringTable::LabelCount = 0;
int StringTable::ValueCount = 0;
CSFLabel * StringTable::Labels = nullptr;
WideChar ** StringTable::Values = nullptr;
char ** StringTable::ExtraValues = nullptr;
bool StringTable::IsLoaded = false;
CSFString * StringTable::LastLoadedString = nullptr;
void ** StringTable::UnusedChain = nullptr;

WideChar const StringTable::FatalText[] =
	u"***FATAL*** String Manager failed to initilaized properly"; // the executable's spelling (0x84583C)
WideChar const StringTable::MissingFormat[] = u"MISSING:'%hs'";

namespace {

// The bsearch comparator: the key is the label text, the element a CSFLabel
// whose Name is its first member, so the element pointer is the name.
int CompareLabel(void const * key, void const * element)
{
	return Game_stricmp(static_cast<char const *>(key), static_cast<char const *>(element));
}

} // namespace

// gamemd 0x734E60 StringTable::LoadString(char const * label, char ** extraData, char const * file, int line)
// __fastcall in the original: label in ECX, extraData in EDX, file and line on
// the stack; the latter two only feed the compiled-out debug print (0x4068E0).
WideChar const * StringTable::LoadString(char const * label, char ** extraData,
	char const * /*file*/, int /*line*/)
{
	if (extraData != nullptr) {
		*extraData = nullptr;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 NOSTR: (0.1): the text after the prefix.
		if (WideChar const * const text = Library::Gamma1::No_String(label)) {
			return text;
		}
	}
	if (Labels == nullptr) {
		return FatalText;
	}

	// The runtime's bsearch (0x7C8E25, "behavior matters" for duplicate keys)
	// over LabelCount entries of 0x28 bytes with _stricmp; labels are unique
	// in a CSF, so std::bsearch finds the same entry.
	CSFLabel const * found = static_cast<CSFLabel const *>(
		std::bsearch(label, Labels, static_cast<std::size_t>(LabelCount), sizeof(CSFLabel), CompareLabel));
	if (found != nullptr) {
		if (extraData != nullptr) {
			*extraData = ExtraValues[found->FirstValueIndex];
		}
		return Values[found->FirstValueIndex];
	}

	// Missing: a fresh block formatted as swprintf(Text, L"MISSING:'%hs'",
	// label), chained for Unload; %hs widens each byte as the C locale does.
	// FIX StringTableMissingLabelBound: the executable's swprintf has no
	// length limit, so a label of 248 bytes or more writes past the block;
	// this cuts the label so the text fits.
	if constexpr (Library::Points) {
		// LIBRARY Alpha7 -OUTMISSINGSTRS (CE): the label noted.
		Library::Alpha7::Note_Missing(label);
		// LIBRARY Gamma1 ares.mix (0.1): its random map strings.
		if (WideChar const * const text = Library::Gamma1::Default_String(label)) {
			return text;
		}
		// LIBRARY Gamma4 -LOG-CSF (0.4): the label noted once.
		Library::Gamma4::Note_Missing(label);
	}
	CSFString * entry = new CSFString;
	std::size_t const capacity = sizeof(entry->Text) / sizeof(entry->Text[0]);
	WideChar const prefix[] = u"MISSING:'";
	std::size_t n = 0;
	for (std::size_t i = 0; prefix[i] != 0; ++i) {
		entry->Text[n++] = prefix[i];
	}
	for (unsigned char const * p = reinterpret_cast<unsigned char const *>(label);
	     *p != 0 && (!Fixes::Enabled || n < capacity - 2); ++p) {
		entry->Text[n++] = static_cast<WideChar>(*p);
	}
	entry->Text[n++] = u'\'';
	entry->Text[n] = 0;
	entry->PreviousEntry = LastLoadedString;
	LastLoadedString = entry;
	return entry->Text;
}

// gamemd 0x734D30 StringTable::Unload()
void StringTable::Unload()
{
	// The second chain: blocks whose first word is the next block. Nothing
	// writes it in the pseudocode (see the header), so this never runs.
	while (UnusedChain != nullptr) {
		void ** block = UnusedChain;
		UnusedChain = static_cast<void **>(*block);
		::operator delete(block);
	}
	UnusedChain = nullptr;

	if (Values != nullptr) {
		for (int i = 0; i < ValueCount; ++i) {
			if (Values[i] != nullptr) {
				delete[] Values[i];
			}
		}
		delete[] Values;
		Values = nullptr;
	}
	if (ExtraValues != nullptr) {
		for (int i = 0; i < ValueCount; ++i) {
			if (ExtraValues[i] != nullptr) {
				delete[] ExtraValues[i];
			}
		}
		delete[] ExtraValues;
		ExtraValues = nullptr;
	}
	if (Labels != nullptr) {
		delete[] Labels;
		Labels = nullptr;
	}
	while (LastLoadedString != nullptr) {
		CSFString * previous = LastLoadedString->PreviousEntry;
		delete LastLoadedString;
		LastLoadedString = previous;
	}
	LastLoadedString = nullptr;
	IsLoaded = false;
	// Quirk: LabelCount, ValueCount and MaxLabelLen keep their values.
}

int StringTable::Jabber = 0;      // 0xB1CF84
int StringTable::ShowStrings = 0; // 0xB1CF60

// gamemd 0x734F50 StringTable::Set_Jabber(int) (?)
void StringTable::Set_Jabber(int value)
{
	if (Jabber == value) {
		return;
	}
	Unload();           // 0x734D30
	Jabber = value;
	LoadFile(FileName); // 0x7346A0; 0xB1CF68
}

// gamemd 0x734F80 StringTable::Set_Show_Strings(int) (?)
void StringTable::Set_Show_Strings(int value)
{
	if (ShowStrings == value) {
		return;
	}
	Unload();           // 0x734D30
	ShowStrings = value;
	LoadFile(FileName); // 0x7346A0; 0xB1CF68
}

// gamemd 0x734FB0 StringTable::Get_Jabber() (?)
int StringTable::Get_Jabber()
{
	return Jabber; // 0xB1CF84
}

// gamemd 0x734FC0 StringTable::Get_Show_Strings() (?)
int StringTable::Get_Show_Strings()
{
	return ShowStrings; // 0xB1CF60
}

// gamemd 0x734E30 StringTable::IsNarrowText(WideChar const *) (?)
bool StringTable::IsNarrowText(WideChar const * text)
{
	// A __fastcall static with `text` in ECX, read unchecked.
	for (; *text != 0; ++text) {
		if (*text > 0xFF) {
			return false;
		}
	}
	return true;
}

// gamemd 0x734F20 StringTable::IsEnglish() (?)
bool StringTable::IsEnglish()
{
	// Quirk kept: the row is Languages[Language], the table indexed by the
	// loaded language number unchecked (a version 2 table names any
	// number); past row 10 the executable reads the words after the table.
	if constexpr (Fixes::Enabled) {
		// FIX StringTableLanguageRow: a language number outside the table's
		// eleven rows reads as the Unknown row (no letter: true) instead
		// of the words after the table.
		if (Language < 0 || Language > 10) {
			return true;
		}
	}
	char const * const letter = Languages[Language].Letter; // 0x845684 + 16 * 0x845728
	if (letter == nullptr) {
		return true;
	}
	return Game_stricmp(letter, "e") == 0; // 0x7C8D20, 0x8457BC
}

// gamemd 0x734FD0 StringTable::GetIsLoaded()
// (?) named by behavior, see the header
bool StringTable::GetIsLoaded()
{
	return IsLoaded;
}

CSFLanguage const StringTable::Languages[11] = { // 0x845678
	{0, "US", "us", "e"},
	{1, "UK", "uk", "e"},
	{2, "German", "ge", "g"},
	{3, "French", "fr", "f"},
	{4, "Spanish", "sp", "s"},
	{5, "Italian", "it", "i"},
	{6, "Japanese", "ja", "j"},
	{7, "Jabberwockie", "jb", "e"},
	{8, "Korean", "ko", "k"},
	{9, "Chinese", "ch", "c"},
	{10, "Unknown", nullptr, nullptr},
};

// gamemd 0x734640 StringTable::GetLanguage(CSFLanguages)
CSFLanguage const * StringTable::GetLanguage(int language)
{
	for (CSFLanguage const * row = Languages; row->ID != 10; ++row) {
		if (row->ID == language) {
			return row;
		}
	}
	return nullptr;
}

// gamemd 0x734670 StringTable::GetLanguageName(CSFLanguages)
char const * StringTable::GetLanguageName(int language)
{
	// The original's null check on the row it stopped at can never fire.
	CSFLanguage const * row = GetLanguage(language);
	if (row == nullptr) {
		return "unknown";
	}
	return row->Name;
}

#include "file/ccfileclass.h"
#include "mapseed/mapseedclass.h"
#include "runtime/qsort.h"
#include "session/sessionclass.h"

#include <new>
#include <vector>

namespace {

// The two statics ReadFile reads into, fixed and unchecked as in the
// executable: the values (0xB17F24, 0x2000 characters) and, 0x14 bytes
// after them, the label names and extra values (0xB1BF38, 0x1000 bytes).
// A longer value runs on into the names; a longer name past them. They
// keep what an earlier string left past the end of a shorter one.
struct ReadBuffers
{
	WideChar Texts[0x2000];  // 0xB17F24
	unsigned char Gap[0x14]; // 0xB1BF24 (other statics in the executable)
	char Names[0x1000];      // 0xB1BF38
};

ReadBuffers & Fixed_Buffers()
{
	static ReadBuffers buffers{};
	return buffers;
}

// The buffers of FIX StringTableBuffersGrow (as below), which grow to the longest
// string read (and keep, like the executable's, what an earlier string
// left past the end of a shorter one).
std::vector<char> & NameBuffer()
{
	static std::vector<char> buffer(0x1000);
	return buffer;
}

std::vector<WideChar> & TextBuffer()
{
	static std::vector<WideChar> buffer(0x2000);
	return buffer;
}

// Where a string of `length` units the file gives goes. The executable
// reads into its fixed buffer whatever the length (a negative one writes
// the terminator before the buffer). Under the fixes a negative length
// counts as 0 and the buffer grows to take the string and its terminator.
template<class T>
T * Room(std::vector<T> & grown, T * fixed, int & length)
{
	if constexpr (Fixes::Enabled) {
		if (length < 0) {
			length = 0;
		}
		if (static_cast<std::size_t>(length) + 1 > grown.size()) {
			grown.resize(static_cast<std::size_t>(length) + 1);
		}
		return grown.data();
	}
	(void)grown;
	return fixed;
}

// strcpy into a label's 0x20-byte name, unbounded: a longer name runs on
// into NumValues and FirstValueIndex (written after it) and, from 40
// characters, the next label (see FIX StringTableLabelNameBound in
// ReadFile: cut at 31 characters there).
void CopyName(char (&name)[0x20], char const * text)
{
	if constexpr (Fixes::Enabled) {
		int i = 0;
		for (; i < 0x1F && text[i] != 0; ++i) {
			name[i] = text[i];
		}
		name[i] = 0;
		return;
	}
	std::strcpy(name, text);
}

// The value tidied in place: the characters inverted up to the first that
// was 0 in the file, then spaces dropped at the start of a line, after
// another space and before a line feed, a tab or the end.
void Decode(WideChar * text)
{
	for (WideChar * c = text; *c != 0; ++c) {
		*c = static_cast<WideChar>(~*c);
	}
	WideChar * out = text;
	WideChar previous = 0;
	bool lineStart = true;
	for (WideChar const * in = text; *in != 0; ++in) {
		WideChar const c = *in;
		if (c == u' ') {
			if (previous != u' ' && !lineStart) {
				*out++ = c;
				previous = c;
				lineStart = false;
			}
		} else if (c == u'\n' || c == u'\t') {
			if (previous == u' ') {
				--out;
			}
			*out++ = c;
			lineStart = true;
			previous = c;
		} else {
			*out++ = c;
			previous = c;
			lineStart = false;
		}
	}
	if (previous == u' ') {
		--out;
	}
	*out = 0;
}

// The qsort comparator (the runtime's _stricmp, 0x7C8D20, on the labels'
// names, the first member).
int CompareLabels(void const * left, void const * right)
{
	return Game_stricmp(static_cast<char const *>(left), static_cast<char const *>(right));
}

} // namespace

// gamemd 0x734990 StringTable::ReadFile(char const *)
// __fastcall: the name in ECX. The value tags are compared as the
// little-endian words the file holds.
bool StringTable::ReadFile(char const * fileName)
{
	CCFileClass file(fileName); // 0x4739F0
	if (!file.Exists(false) || file.Open(FileAccessMode::Read) == 0) { // 0x473C50, 0x473D10
		return false;
	}
	unsigned char header[0x18];
	if (file.ReadBytes(header, 0x18) != 0x18) { // 0x473B10
		return false;
	}
	int tag = 0;
	if (file.ReadBytes(&tag, 4) != 4) {
		return true;
	}
	// FIX StringTableBuffersGrow: the executable reads every name and value
	// into its fixed buffers whatever their length (a value of more than
	// 0x2000 characters runs on into the names, a name of more than 0x1000
	// bytes past them into other statics); this grows the buffers (Room).
	// FIX StringTableNegativeLength: the executable writes the terminator
	// of a string of negative length before its buffer; this reads such a
	// string as empty (Room).
	// FIX StringTableLabelNameBound: the executable strcpy's a label's name
	// into its 0x20 bytes unbounded (a longer one runs on into the counts
	// and the next label); this cuts it at 31 characters (CopyName).
	std::vector<char> & grownNames = NameBuffer();
	std::vector<WideChar> & grownTexts = TextBuffer();
	ReadBuffers & fixed = Fixed_Buffers();
	int label = 0;
	int firstValue = 0;
	// The counts are not reset between reads (stack words in the
	// original; zero before the first here).
	int count = 0;
	int length = 0;
	do {
		if (tag != 0x4C424C20) { // " LBL"
			return false;
		}
		file.ReadBytes(&count, 4);
		file.ReadBytes(&length, 4);
		char * names = Room(grownNames, fixed.Names, length); // 0xB1BF38
		if (length != 0) {
			file.ReadBytes(names, length);
		}
		names[length] = 0;
		CopyName(Labels[label].Name, names);
		if (length > MaxLabelLen) {
			MaxLabelLen = length;
		}
		Labels[label].FirstValueIndex = firstValue;
		Labels[label].NumValues = count;
		for (int i = 0; i < count; ++i) {
			file.ReadBytes(&tag, 4);
			if (tag != 0x53545220 && tag != 0x53545257) { // " RTS", "WRTS"
				return false;
			}
			file.ReadBytes(&length, 4);
			WideChar * const texts = Room(grownTexts, fixed.Texts, length); // 0xB17F24
			if (length != 0) {
				file.ReadBytes(texts, length * 2);
			}
			texts[length] = 0;
			Decode(texts);
			// wcslen (0x7CA405), operator new (0x7C8E17), wcscpy (0x7CA489).
			std::size_t size = 0;
			while (texts[size] != 0) {
				++size;
			}
			WideChar * const value = new WideChar[size + 1];
			for (std::size_t c = 0; c <= size; ++c) {
				value[c] = texts[c];
			}
			Values[firstValue + i] = value;
			if (tag == 0x53545257) {
				file.ReadBytes(&length, 4);
				char * const extraText = Room(grownNames, fixed.Names, length);
				if (length != 0) {
					file.ReadBytes(extraText, length);
				}
				extraText[length] = 0;
				if (length != 0) {
					// strcpy: up to the first 0 of what was read.
					char * const extra = new char[length + 1];
					std::strcpy(extra, extraText);
					ExtraValues[firstValue + i] = extra;
				}
			}
		}
		++label;
		firstValue += count;
	} while (file.ReadBytes(&tag, 4) == 4);
	return true;
	// The file is closed by its destructor (0x43AE50, 0x431B80) on every
	// way out.
}

// gamemd 0x7346A0 StringTable::LoadFile(char const *)
// __fastcall: the name in ECX.
bool StringTable::LoadFile(char const * fileName)
{
	if (IsLoaded) {
		return true;
	}
	if (fileName == nullptr || *fileName == 0) {
		return false;
	}
	IsLoaded = true;
	MaxLabelLen = 0;
	FileName = fileName;
	// strcpy, strrchr '.', strcat ".csf" (0x8457EC) into the static at
	// 0xB13EB0, unchecked.
	if constexpr (Fixes::Enabled) {
		// FIX StringTablePathBound: the executable strcpy's and strcat's
		// the name into the path unbounded; this cuts it to fit FilePath.
		std::size_t const room = sizeof(FilePath) - 5;
		std::size_t n = 0;
		for (; n < room && fileName[n] != 0; ++n) {
			FilePath[n] = fileName[n];
		}
		FilePath[n] = 0;
	} else {
		std::strcpy(FilePath, fileName);
	}
	char * const dot = std::strrchr(FilePath, '.'); // 0x7CAF30
	if (dot != nullptr) {
		*dot = 0;
	}
	std::strcat(FilePath, ".csf");

	bool proper = false;
	{
		CCFileClass file(FilePath); // 0x4739F0
		if (!file.Exists(false) || file.Open(FileAccessMode::Read) == 0) {
			return false;
		}
		struct Header
		{
			int Tag;      // +0x00 " FSC"
			int Version;  // +0x04
			int Labels;   // +0x08
			int Values;   // +0x0C
			int Unused;   // +0x10
			int Language; // +0x14
		} header;
		if (file.ReadBytes(&header, 0x18) == 0x18 && header.Tag == 0x43534620) {
			LabelCount = header.Labels;
			ValueCount = header.Values;
			proper = true;
			Language = header.Version < 2 ? 0 : header.Language;
		}
	}
	if (!proper || ValueCount == 0 || LabelCount == 0) {
		return false;
	}
	// operator new (0x7C8E17) of the counts, each block zeroed; a failed
	// one ends the load. (A negative count asks the original for a huge
	// block, which fails.)
	if (LabelCount < 0 || ValueCount < 0) {
		return false;
	}
	Labels = new (std::nothrow) CSFLabel[LabelCount]();
	if (Labels == nullptr) {
		return false;
	}
	Values = new (std::nothrow) WideChar *[ValueCount]();
	if (Values == nullptr) {
		return false;
	}
	ExtraValues = new (std::nothrow) char *[ValueCount]();
	if (ExtraValues == nullptr) {
		return false;
	}
	ReadFile(FilePath); // the answer is not looked at
	CRT_qsort(Labels, static_cast<std::size_t>(LabelCount), sizeof(CSFLabel), CompareLabels); // 0x7C8B48
	if constexpr (Library::Points) {
		// LIBRARY Alpha7 stringtable00-99.csf, strtbl*.csf (CE): merged in.
		Library::Alpha7::Load_Extra_Tables();
	}
	// "MaxLabelLen = %d" and "Language: %s" (the language's row looked up
	// for it): the compiled-out debug print 0x4068E0.
	SessionClass::Instance.LoadWaitTexts();   // 0x6977C0
	MapSeedClass::Instance.LoadDescription(); // 0x595710
	return true;
}
