#include "library/alpha7.h"

#include "file/ccfileclass.h"
#include "file/rawfileclass.h"
#include "library/beta1.h"
#include "library/gamma1.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "mix/mixfileclass.h"
#include "platform/findfile.h"
#include "text/stricmp.h"
#include "text/stringtable.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

// Not game functions: library Alpha 7's files, the added string tables
// (RockPatch_Docs_New_string_tables.htm) and ROCKPATCH.MIX
// (RockPatch_Docs_Important_Changes.htm); alpha7.h.

namespace Library {
namespace Alpha7 {

namespace {

int Compare_Labels(void const * left, void const * right)
{
	return Game_stricmp(static_cast<char const *>(left), static_cast<char const *>(right));
}

int Compare_Names(void const * left, void const * right)
{
	return Game_stricmp(static_cast<char const *>(left), static_cast<char const *>(right));
}

// The label counts of a CSF's header, false when it has none.
bool Read_Header(char const * name, int * labels, int * values, int * language = nullptr)
{
	CCFileClass file(name);
	if (!file.Exists(false) || file.Open(FileAccessMode::Read) == 0) {
		return false;
	}
	int header[6];
	bool const proper = file.ReadBytes(header, 0x18) == 0x18 && header[0] == 0x43534620;
	file.Close();
	if (!proper || header[2] <= 0 || header[3] <= 0) {
		return false;
	}
	*labels = header[2];
	*values = header[3];
	if (language != nullptr) {
		*language = header[1] >= 2 ? header[5] : 0; // gamemd's: none below version 2
	}
	return true;
}

// `name` read by gamemd's StringTable::ReadFile (its parsing and tidying)
// into tables of its own, then merged into the loaded table: a label it
// has takes the file's value (and extra value), a label it lacks is added.
void Merge(char const * name)
{
	int labels = 0;
	int values = 0;
	int tongue = 0;
	if (!Read_Header(name, &labels, &values, &tongue)) {
		return;
	}
	// Gamma 7 (Ares 0.A): ra2md.csf's language or a neutral table.
	if (!Gamma7::Table_Loads(tongue, StringTable::Language)) {
		return;
	}
	CSFLabel * const fileLabels = new (std::nothrow) CSFLabel[labels]();
	WideChar ** const fileValues = new (std::nothrow) WideChar *[values]();
	char ** const fileExtras = new (std::nothrow) char *[values]();
	if (fileLabels == nullptr || fileValues == nullptr || fileExtras == nullptr) {
		delete[] fileLabels;
		delete[] fileValues;
		delete[] fileExtras;
		return;
	}
	// The loaded table aside while ReadFile fills the file's.
	CSFLabel * const mainLabels = StringTable::Labels;
	WideChar ** const mainValues = StringTable::Values;
	char ** const mainExtras = StringTable::ExtraValues;
	int const mainLabelCount = StringTable::LabelCount;
	int const mainValueCount = StringTable::ValueCount;
	int const language = StringTable::Language;
	StringTable::Labels = fileLabels;
	StringTable::Values = fileValues;
	StringTable::ExtraValues = fileExtras;
	StringTable::LabelCount = labels;
	StringTable::ValueCount = values;
	StringTable::ReadFile(name);
	StringTable::Labels = mainLabels;
	StringTable::Values = mainValues;
	StringTable::ExtraValues = mainExtras;
	StringTable::LabelCount = mainLabelCount;
	StringTable::ValueCount = mainValueCount;
	StringTable::Language = language;

	// The labels the loaded table lacks, counted first.
	int added = 0;
	for (int index = 0; index < labels; ++index) {
		CSFLabel const & label = fileLabels[index];
		if (label.Name[0] == '\0' || label.NumValues < 1 || label.FirstValueIndex < 0
				|| label.FirstValueIndex >= values) {
			continue;
		}
		CSFLabel const * const found = static_cast<CSFLabel const *>(std::bsearch(label.Name, mainLabels,
			static_cast<std::size_t>(mainLabelCount), sizeof(CSFLabel), Compare_Labels));
		if (found == nullptr) {
			++added;
		}
	}
	CSFLabel * labelsOut = mainLabels;
	WideChar ** valuesOut = mainValues;
	char ** extrasOut = mainExtras;
	if (added > 0) {
		labelsOut = new (std::nothrow) CSFLabel[mainLabelCount + added]();
		valuesOut = new (std::nothrow) WideChar *[mainValueCount + added]();
		extrasOut = new (std::nothrow) char *[mainValueCount + added]();
		if (labelsOut == nullptr || valuesOut == nullptr || extrasOut == nullptr) {
			delete[] labelsOut;
			delete[] valuesOut;
			delete[] extrasOut;
			labelsOut = mainLabels;
			valuesOut = mainValues;
			extrasOut = mainExtras;
			added = 0;
		} else {
			std::memcpy(labelsOut, mainLabels, sizeof(CSFLabel) * mainLabelCount);
			std::memcpy(valuesOut, mainValues, sizeof(WideChar *) * mainValueCount);
			std::memcpy(extrasOut, mainExtras, sizeof(char *) * mainValueCount);
		}
	}
	int labelCount = mainLabelCount;
	int valueCount = mainValueCount;
	for (int index = 0; index < labels; ++index) {
		CSFLabel const & label = fileLabels[index];
		if (label.Name[0] == '\0' || label.NumValues < 1 || label.FirstValueIndex < 0
				|| label.FirstValueIndex >= values) {
			continue;
		}
		int const from = label.FirstValueIndex;
		// Searched in the loaded table as it was (the file's labels are
		// unique).
		CSFLabel const * const found = static_cast<CSFLabel const *>(std::bsearch(label.Name, mainLabels,
			static_cast<std::size_t>(mainLabelCount), sizeof(CSFLabel), Compare_Labels));
		if (found != nullptr) {
			int const to = found->FirstValueIndex;
			delete[] valuesOut[to];
			delete[] extrasOut[to];
			valuesOut[to] = fileValues[from];
			extrasOut[to] = fileExtras[from];
		} else if (added > 0) {
			CSFLabel & made = labelsOut[labelCount++];
			std::memcpy(made.Name, label.Name, sizeof(made.Name));
			made.NumValues = 1;
			made.FirstValueIndex = valueCount;
			valuesOut[valueCount] = fileValues[from];
			extrasOut[valueCount] = fileExtras[from];
			++valueCount;
		} else {
			continue;
		}
		fileValues[from] = nullptr;
		fileExtras[from] = nullptr;
	}
	if (labelsOut != mainLabels) {
		delete[] mainLabels;
		delete[] mainValues;
		delete[] mainExtras;
		StringTable::Labels = labelsOut;
		StringTable::Values = valuesOut;
		StringTable::ExtraValues = extrasOut;
		StringTable::LabelCount = labelCount;
		StringTable::ValueCount = valueCount;
		std::qsort(StringTable::Labels, static_cast<std::size_t>(labelCount), sizeof(CSFLabel), Compare_Labels);
	}
	// What the file had and the table did not take.
	for (int index = 0; index < values; ++index) {
		delete[] fileValues[index];
		delete[] fileExtras[index];
	}
	delete[] fileLabels;
	delete[] fileValues;
	delete[] fileExtras;
}

} // namespace

void Load_Extra_Tables()
{
	// Gamma 1 (Ares 0.1) loads stringtable00.csf to stringtable99.csf the
	// same way ("These string tables will add to or replace strings that
	// were included in previously loaded string tables"); strtbl*.csf stays
	// RockPatch's.
	bool const gamma = Gamma1::In_Series();
	if ((!Renamed() && !gamma) || !StringTable::IsLoaded || StringTable::Labels == nullptr) {
		return;
	}
	// "stringtable00.csf will overwrite/add to ra2md.csf ...
	// stringtable99.csf will overwrite/add to stringtable98.csf".
	char name[0x20];
	for (int number = 0; number <= 99; ++number) {
		std::sprintf(name, "stringtable%02d.csf", number);
		Merge(name);
	}
	if (!Renamed()) {
		return;
	}
	// "Also you can add unlimited number of strtbl*.csf files": the game
	// directory's, after those, by name (their order modelled).
	int count = 0;
	int room = 0;
	char (*names)[260] = nullptr;
	Platform::FindData data;
	void * const handle = Platform::Find_First("strtbl*.csf", &data);
	if (handle == Platform::Find_Invalid()) {
		return;
	}
	do {
		if ((data.Attributes & Platform::FILE_ATTRIBUTE_DIRECTORY) != 0) {
			continue;
		}
		if (count == room) {
			int const grown = room == 0 ? 8 : room * 2;
			char (*made)[260] = new (std::nothrow) char[grown][260];
			if (made == nullptr) {
				break;
			}
			if (names != nullptr) {
				std::memcpy(made, names, sizeof(names[0]) * count);
				delete[] names;
			}
			names = made;
			room = grown;
		}
		std::memcpy(names[count], data.FileName, sizeof(names[count]));
		names[count][259] = '\0';
		++count;
	} while (Platform::Find_Next(handle, &data) != 0);
	Platform::Find_Close(handle);
	if (names == nullptr) {
		return;
	}
	std::qsort(names, static_cast<std::size_t>(count), sizeof(names[0]), Compare_Names);
	for (int index = 0; index < count; ++index) {
		Merge(names[index]);
	}
	delete[] names;
}

void Load_Rockpatch_Mix()
{
	if (!Renamed()) {
		return;
	}
	// "All Rock Patch data are stored now in ROCKPATCH.MIX": opened as the
	// expansion archives are, when it exists (CE will not run without it;
	// here it is not required).
	// With Beta 1, NPatch's own archive in its place.
	char const * const name = Beta1::In_Series() ? Beta1::MixName : "ROCKPATCH.MIX";
	bool exists = false;
	{
		RawFileClass file(name);
		exists = file.Exists(false);
	}
	if (!exists) {
		return;
	}
	MixFileClass * const mix = new (std::nothrow) MixFileClass(name, &MixFileClass::ArchiveKey);
	if (mix != nullptr) {
		MixFileClass::Array.AddItem(mix);
	}
}

} // namespace Alpha7
} // namespace Library
