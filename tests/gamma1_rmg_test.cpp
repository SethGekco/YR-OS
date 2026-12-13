// Library Gamma 1 (Ares 0.1), part q: the random map changes (the
// Archipelago and Desert offered, the 'Place Urban Areas' box and its
// hard-coded objects, ares.mix's strings).
#include "w10a_world.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "text/stringtable.h"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace W10a;

namespace {

void Put16(std::vector<unsigned char> & data, unsigned value)
{
	data.push_back(static_cast<unsigned char>(value & 0xFF));
	data.push_back(static_cast<unsigned char>((value >> 8) & 0xFF));
}

void Put32(std::vector<unsigned char> & data, unsigned value)
{
	Put16(data, value & 0xFFFF);
	Put16(data, value >> 16);
}

void Align(std::vector<unsigned char> & data)
{
	while (data.size() % 4 != 0) {
		data.push_back(0);
	}
}

void Text(std::vector<unsigned char> & data, char const * text)
{
	for (char const * c = text; *c != '\0'; ++c) {
		Put16(data, static_cast<unsigned char>(*c));
	}
	Put16(data, 0);
}

// A DLGTEMPLATEEX with a font and one button.
std::vector<unsigned char> Template()
{
	std::vector<unsigned char> data;
	Put16(data, 1);
	Put16(data, 0xFFFF);
	Put32(data, 0);          // help id
	Put32(data, 0);          // extended style
	Put32(data, 0x80000040); // WS_POPUP | DS_SETFONT
	Put16(data, 1);          // one item
	Put16(data, 0);
	Put16(data, 0);
	Put16(data, 533);
	Put16(data, 369);
	Put16(data, 0); // no menu
	Put16(data, 0); // the default class
	Text(data, "Random");
	Put16(data, 8);   // point size
	Put16(data, 400); // weight
	data.push_back(0);
	data.push_back(1);
	Text(data, "Arial");
	Align(data);
	Put32(data, 0);
	Put32(data, 0);
	Put32(data, 0x5000000B);
	Put16(data, 423);
	Put16(data, 346);
	Put16(data, 108);
	Put16(data, 23);
	Put32(data, 0x5C0);
	Put16(data, 0xFFFF);
	Put16(data, 0x80);
	Text(data, "GUI:Cancel");
	Put16(data, 0);
	return data;
}

unsigned Word(unsigned char const * at)
{
	return static_cast<unsigned>(at[0]) | static_cast<unsigned>(at[1]) << 8;
}

void TestTemplate()
{
	std::vector<unsigned char> const source = Template();
	Library::Clear();
	Check("gamemd: the template as it is", Library::Gamma1::Dialog_Template(0x105, source.data()) == nullptr);
	Library::Select(Library::Id::Gamma1);
	Check("another dialog as it is", Library::Gamma1::Dialog_Template(0x102, source.data()) == nullptr);
	auto const * const built = static_cast<unsigned char const *>(Library::Gamma1::Dialog_Template(0x105, source.data()));
	Check("the random map dialog made again", built != nullptr);
	if (built != nullptr) {
		CheckIs("one item more", static_cast<int>(Word(built + 0x10)), 2);
		Check("the header kept", std::memcmp(built, source.data(), 0x10) == 0);
		// The first item where it was, the box after it, DWORD-aligned.
		std::size_t const first = source.size() - (0x18 + 4 + 11 * 2 + 2);
		Check("the cancel button kept", std::memcmp(built + first, source.data() + first, source.size() - first) == 0);
		std::size_t const box = (source.size() + 3) & ~std::size_t{3};
		CheckIs("a check box", static_cast<int>(Word(built + box + 8)), 3);
		CheckIs("its place", static_cast<int>(Word(built + box + 0x0E)), 185);
		CheckIs("its id", static_cast<int>(Word(built + box + 0x14)), 0x6C6);
		Check("a button", Word(built + box + 0x18) == 0xFFFF && Word(built + box + 0x1A) == 0x80);
		std::string title;
		for (std::size_t at = box + 0x1C; Word(built + at) != 0; at += 2) {
			title += static_cast<char>(Word(built + at));
		}
		Check("titled GUI:UrbanAreas", title == "GUI:UrbanAreas");
		// A template that has the box already is left alone.
		std::vector<unsigned char> twice(built, built + box + 0x1C + 15 * 2 + 2);
		Check("not added twice", Library::Gamma1::Dialog_Template(0x105, twice.data()) == nullptr);
	}
	Library::Clear();
}

void TestChoices()
{
	Library::Clear();
	Check("gamemd: no archipelago", !Library::Gamma1::Archipelago_Offered());
	CheckIs("gamemd: two theaters", Library::Gamma1::Random_Map_Theaters(2), 2);
	Check("gamemd: urban not withheld", !Library::Gamma1::Theater_Withheld(2));
	Library::Gamma1::Set_Urban_Areas(true);
	Check("gamemd: no urban areas", !Library::Gamma1::Place_Urban_Areas());
	int count = -1;
	int infantry = -1;
	Check("gamemd: its own towns", Library::Gamma1::Town_Buildings(count) == nullptr
		&& Library::Gamma1::Town_People(count, infantry) == nullptr);
	Library::Select(Library::Id::Gamma1);
	Check("the archipelago", Library::Gamma1::Archipelago_Offered());
	CheckIs("desert offered", Library::Gamma1::Random_Map_Theaters(2), 4);
	Check("urban withheld", Library::Gamma1::Theater_Withheld(2) && !Library::Gamma1::Theater_Withheld(3));
	Check("the box checked: urban areas", Library::Gamma1::Place_Urban_Areas());
	Library::Gamma1::Set_Urban_Areas(false);
	Check("unchecked: none", !Library::Gamma1::Place_Urban_Areas());
	char const * const * const buildings = Library::Gamma1::Town_Buildings(count);
	Check("13 structures", buildings != nullptr && count == 13 && std::strcmp(buildings[0], "CABUNK01") == 0
		&& std::strcmp(buildings[12], "CATEXS07") == 0);
	char const * const * const people = Library::Gamma1::Town_People(count, infantry);
	Check("6 infantry, 8 vehicles", people != nullptr && count == 14 && infantry == 6
		&& std::strcmp(people[5], "CIVC") == 0 && std::strcmp(people[6], "TRUCKA") == 0
		&& std::strcmp(people[13], "AMBU") == 0);
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Check("the box is reset", !Library::Gamma1::Place_Urban_Areas());
	Library::Clear();
}

void TestStrings()
{
	// A loaded table without the three labels (with none loaded the
	// lookup answers its fatal text first).
	CSFLabel * const savedLabels = StringTable::Labels;
	WideChar ** const savedValues = StringTable::Values;
	char ** const savedExtra = StringTable::ExtraValues;
	int const savedLabelCount = StringTable::LabelCount;
	int const savedValueCount = StringTable::ValueCount;
	bool const savedLoaded = StringTable::IsLoaded;
	CSFLabel label{};
	std::strcpy(label.Name, "GUI:OK");
	label.NumValues = 1;
	label.FirstValueIndex = 0;
	WideChar ok[] = u"OK";
	WideChar * values[1] = {ok};
	char * extra[1] = {nullptr};
	StringTable::Labels = &label;
	StringTable::Values = values;
	StringTable::ExtraValues = extra;
	StringTable::LabelCount = 1;
	StringTable::ValueCount = 1;
	StringTable::IsLoaded = true;
	Library::Clear();
	WideChar const * const missing = StringTable::LoadString("GUI:UrbanAreas", nullptr, nullptr, 0);
	Check("gamemd: missing", missing == nullptr || std::u16string(missing) != u"Create Urban Areas");
	Library::Select(Library::Id::Gamma1);
	WideChar const * const box = StringTable::LoadString("GUI:UrbanAreas", nullptr, nullptr, 0);
	Check("the box's text", box != nullptr && std::u16string(box) == u"Create Urban Areas");
	WideChar const * const desert = StringTable::LoadString("name:desert", nullptr, nullptr, 0);
	Check("Desert, any letter case", desert != nullptr && std::u16string(desert) == u"Desert");
	Check("the tooltip", Library::Gamma1::Default_String("STT:RMGUrbanAreas") != nullptr);
	Check("other labels not", Library::Gamma1::Default_String("GUI:Cancel") == nullptr);
	WideChar const * const found = StringTable::LoadString("GUI:OK", nullptr, nullptr, 0);
	Check("the table's own first", found != nullptr && std::u16string(found) == u"OK");
	Library::Clear();
	StringTable::Labels = savedLabels;
	StringTable::Values = savedValues;
	StringTable::ExtraValues = savedExtra;
	StringTable::LabelCount = savedLabelCount;
	StringTable::ValueCount = savedValueCount;
	StringTable::IsLoaded = savedLoaded;
}

} // namespace

int main()
{
	TestTemplate();
	TestChoices();
	TestStrings();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
