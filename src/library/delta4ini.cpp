// Library Delta 4 (Phobos 0.4): INI include files and section inheritance
// (docs/LIBRARIES.md "Delta 4", Phobos' "Include files" and "Section
// inheritance"); delta4.h.
//
// -Include on the command line: [$Include] in any INI file lists files (in
// the game directory or a loaded MIX) read into it after it, in the order
// listed, each one's own [$Include] followed before the next (depth
// first); a value read later replaces the earlier one. Gamma 1's
// [#include] is then not read (as the page says of Ares'). A file met
// before in the same chain is not read again (a cycle ends there).
// -Inheritance: a section's $Inherits= names parent sections, comma
// separated, whose entries it has when it lacks one: the first parent's,
// then that parent's own parents' (depth first), then the next parent's;
// only the section's own $Inherits= is asked (not one it inherits). Both
// work in the series (Delta 4 selected) with their switch only. Not
// modelled: the page's warning that an included file's first line may be
// lost (a defect of its implementation, not a rule).

#include "library/delta4.h"

#include "file/ccfileclass.h"
#include "ini/iniclass.h"
#include "platform/stricmp.h"
#include "runtime/crc.h"

#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta4 {

namespace {

bool includeOn = false;  // -Include
bool inheritOn = false;  // -Inheritance

// The sections with $Inherits=, each with the INI it belongs to (whose
// sections its parents are looked up in). A section leaves when it is
// freed (Ini_Sections_Freed).
std::unordered_map<INIClass::INISection const *, INIClass *> & Owners()
{
	static std::unordered_map<INIClass::INISection const *, INIClass *> owners;
	return owners;
}

// The file names of the include chain being read (upper case), and how
// deep it is.
std::vector<std::string> includeSeen;
int includeDepth = 0;

int Name_Id(char const * name)
{
	CRCEngine crc;
	return static_cast<int>(crc(name, static_cast<int>(std::strlen(name))));
}

// The entry `key` a section has itself, or null.
INIClass::INIEntry * Own_Entry(INIClass::INISection * section, char const * key)
{
	int const id = Name_Id(key);
	if (section->EntryIndex.Count() == 0 || !section->EntryIndex.Is_Present(id)) {
		return nullptr;
	}
	return section->EntryIndex[id];
}

INIClass::INISection * Section_Named(INIClass * ini, char const * name)
{
	int const id = Name_Id(name);
	if (ini->SectionIndex.Count() == 0 || !ini->SectionIndex.Is_Present(id)) {
		return nullptr;
	}
	return ini->SectionIndex[id];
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

std::string Trimmed(std::string const & text)
{
	std::size_t first = 0;
	std::size_t last = text.size();
	while (first < last && (text[first] == ' ' || text[first] == '\t')) {
		++first;
	}
	while (last > first && (text[last - 1] == ' ' || text[last - 1] == '\t')) {
		--last;
	}
	return text.substr(first, last - first);
}

// The parents' entry `key`, depth first; `depth` bounds a cycle.
INIClass::INIEntry * From_Parents(INIClass::INISection * section, char const * key, int depth)
{
	if (depth > 32) {
		return nullptr;
	}
	auto const owner = Owners().find(section);
	if (owner == Owners().end()) {
		return nullptr;
	}
	INIClass::INIEntry const * const inherits = Own_Entry(section, "$Inherits");
	if (inherits == nullptr || inherits->Value == nullptr) {
		return nullptr;
	}
	std::string const list(inherits->Value);
	std::size_t start = 0;
	while (start <= list.size()) {
		std::size_t comma = list.find(',', start);
		if (comma == std::string::npos) {
			comma = list.size();
		}
		std::string const name = Trimmed(list.substr(start, comma - start));
		start = comma + 1;
		if (name.empty()) {
			continue;
		}
		INIClass::INISection * const parent = Section_Named(owner->second, name.c_str());
		if (parent == nullptr || parent == section) {
			continue;
		}
		if (INIClass::INIEntry * const found = Own_Entry(parent, key)) {
			if (found->Value != nullptr) {
				return found;
			}
		}
		if (INIClass::INIEntry * const found = From_Parents(parent, key, depth + 1)) {
			return found;
		}
	}
	return nullptr;
}

// The files [$Include] lists, read in; the section is emptied first so
// that each file's own list (merged into it) stands alone.
void Read_Include_List(INIClass * ini)
{
	char const * const section = "$Include";
	int const count = ini->GetKeyCount(section);
	if (count <= 0) {
		return;
	}
	std::vector<std::string> names;
	for (int index = 0; index < count; ++index) {
		char const * const key = ini->GetKeyName(section, index);
		if (key == nullptr) {
			continue;
		}
		char value[0x104] = {};
		if (ini->ReadString(section, key, "", value, sizeof value) > 0) {
			names.emplace_back(value);
		}
	}
	ini->Clear(section, nullptr);
	for (std::string const & name : names) {
		std::string const upper = Upper(name.c_str());
		bool again = false;
		for (std::string const & done : includeSeen) {
			again = again || done == upper;
		}
		if (again || includeDepth >= 32) {
			continue;
		}
		includeSeen.push_back(upper);
		CCFileClass file(name.c_str());
		if (!file.Exists(false)) {
			continue;
		}
		// Its own list is followed as it is loaded (Ini_Loaded again).
		++includeDepth;
		ini->Load(file, false);
		--includeDepth;
	}
}

} // namespace

void Read_Switches(int argc, char const * const * argv)
{
	for (int index = 1; index < argc; ++index) {
		char const * const arg = argv[index];
		if (arg == nullptr) {
			continue;
		}
		if (Platform_Stricmp(arg, "-Include") == 0) {
			includeOn = true;
		} else if (Platform_Stricmp(arg, "-Inheritance") == 0) {
			inheritOn = true;
		}
	}
}

void Set_Ini_Switches(bool include, bool inherit)
{
	includeOn = include;
	inheritOn = inherit;
}

bool Includes_On()
{
	return includeOn && In_Series();
}

void Ini_Loaded(INIClass * ini)
{
	if (ini == nullptr || !In_Series()) {
		return;
	}
	if (includeOn) {
		bool const outermost = includeDepth == 0;
		if (outermost) {
			includeSeen.clear();
		}
		Read_Include_List(ini);
		if (outermost) {
			includeSeen.clear();
		}
	}
	if (inheritOn) {
		for (GenericNode * node = ini->Sections.FirstLink(); IsLinked(node); node = node->Next()) {
			INIClass::INISection * const section = static_cast<INIClass::INISection *>(node);
			if (Own_Entry(section, "$Inherits") != nullptr) {
				Owners()[section] = ini;
			}
		}
	}
}

void * Inherited_Entry(void * section, char const * key)
{
	if (!inheritOn || section == nullptr || key == nullptr || Owners().empty() || !In_Series()) {
		return nullptr;
	}
	return From_Parents(static_cast<INIClass::INISection *>(section), key, 0);
}

void Ini_Sections_Freed(INIClass const * ini, void const * section)
{
	auto & owners = Owners();
	if (owners.empty()) {
		return;
	}
	if (section != nullptr) {
		owners.erase(static_cast<INIClass::INISection const *>(section));
		return;
	}
	for (auto it = owners.begin(); it != owners.end();) {
		if (it->second == ini) {
			it = owners.erase(it);
		} else {
			++it;
		}
	}
}

} // namespace Delta4
} // namespace Library
