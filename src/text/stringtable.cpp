#include "text/stringtable.h"

#include "text/stricmp.h"

#include <cstdlib>
#include <cstring>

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
	u"***FATAL*** String Manager failed to initilazed properly";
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
	// label), chained for Unload. The original's swprintf has no length
	// limit, so a label of 248 bytes or more writes past the block; here the
	// label is cut so the text always fits (the result differs only in that
	// memory-unsafe case). %hs widens each byte as the C locale does.
	CSFString * entry = new CSFString;
	std::size_t const capacity = sizeof(entry->Text) / sizeof(entry->Text[0]);
	WideChar const prefix[] = u"MISSING:'";
	std::size_t n = 0;
	for (std::size_t i = 0; prefix[i] != 0; ++i) {
		entry->Text[n++] = prefix[i];
	}
	for (unsigned char const * p = reinterpret_cast<unsigned char const *>(label);
	     *p != 0 && n < capacity - 2; ++p) {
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

// gamemd 0x734FD0 StringTable::GetIsLoaded()
// (?) named by behavior, see the header
bool StringTable::GetIsLoaded()
{
	return IsLoaded;
}
