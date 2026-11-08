// VERIFIES 0x410800 (AbstractTypeClass::AbstractTypeClass(char const *)),
// VERIFIES 0x410A60 (LoadFromINI) and VERIFIES 0x410B90 (SaveToINI).
// Expected values read off the pseudocode: the ID truncated to 24
// characters, Name a copy of the ID, UIName an empty string, the type
// appended to AbstractTypeClass::Array; a null ID becomes eight hex digits.
#include "abstracttype/abstracttypeclass.h"

#include "ini/iniclass.h"

#include <cctype>
#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// AbstractTypeClass is abstract (WhatAmI); a concrete kind for the test.
class PlainType : public AbstractTypeClass
{
public:
	explicit PlainType(char const * id) : AbstractTypeClass(id) {}
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

bool AllHexDigits(char const * text)
{
	for (; *text != '\0'; ++text) {
		if (!std::isxdigit(static_cast<unsigned char>(*text))) {
			return false;
		}
	}
	return true;
}

} // namespace

int main()
{
	int const before = AbstractTypeClass::Array.Count;

	PlainType type("GACNST");
	Check("ID copied", std::strcmp(type.ID, "GACNST") == 0);
	Check("Name starts as the ID", std::strcmp(type.Name, "GACNST") == 0);
	Check("UI name label empty", type.UINameLabel[0] == '\0');
	Check("UI name is an empty string", type.UIName != nullptr && type.UIName[0] == 0);
	Check("AbstractClass part", type.UniqueID == -1 && type.RefCount == 0);
	Check("appended to the array", AbstractTypeClass::Array.Count == before + 1
	    && AbstractTypeClass::Array.Items[before] == &type);

	// Twenty-four characters are kept; the terminator lands in the byte
	// YRpp calls zero_3C.
	PlainType longName("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123");
	Check("ID truncated to 24", std::strlen(longName.ID) == 24
	    && std::strncmp(longName.ID, "ABCDEFGHIJKLMNOPQRSTUVWX", 24) == 0);
	Check("Name takes the truncated ID", std::strcmp(longName.Name, longName.ID) == 0);
	Check("second type appended", AbstractTypeClass::Array.Count == before + 2
	    && AbstractTypeClass::Array.Items[before + 1] == &longName);

	// A null ID names the type after its own address.
	PlainType unnamed(nullptr);
	Check("null ID: eight hex digits", std::strlen(unnamed.ID) == 8 && AllHexDigits(unnamed.ID));
	Check("null ID: Name follows", std::strcmp(unnamed.Name, unnamed.ID) == 0);

	PlainType empty("");
	Check("empty ID", empty.ID[0] == '\0' && empty.Name[0] == '\0');
	Check("four types appended", AbstractTypeClass::Array.Count == before + 4);

	// The loading-path default constructor registers nothing.
	class Loaded : public AbstractTypeClass
	{
	public:
		AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	};
	Loaded loaded;
	Check("default constructor: zeroed, not registered", loaded.ID[0] == '\0' && loaded.UIName == nullptr
	    && AbstractTypeClass::Array.Count == before + 4);

	// The array keeps pointers to the locals above; drop them before they go.
	AbstractTypeClass::Array.Clear();

	// LoadFromINI and SaveToINI
	{
		PlainType type("TYPE");
		INIClass ini;
		Check("no section: false, nothing changed", !type.LoadFromINI(&ini) && std::strcmp(type.Name, "TYPE") == 0);
		ini.WriteString("TYPE", "Name", "A Name");
		Check("name read", type.LoadFromINI(&ini) && std::strcmp(type.Name, "A Name") == 0 && type.UINameLabel[0] == '\0'
			&& type.UIName != nullptr && type.UIName[0] == 0);
		ini.Clear("TYPE", "Name");
		Check("missing name keeps the current one", type.LoadFromINI(&ini) && std::strcmp(type.Name, "A Name") == 0);
		char const * const longName = "0123456789012345678901234567890123456789012345678901234567890123456789";
		ini.WriteString("TYPE", "Name", longName);
		Check("name cut to 48 characters", type.LoadFromINI(&ini) && std::strlen(type.Name) == 48
			&& std::strncmp(type.Name, longName, 48) == 0);

		PlainType saved("SAVED");
		std::strcpy(saved.Name, "Shown");
		INIClass out;
		out.WriteString("SAVED", "Stale", "1");
		Check("save: section cleared, name written, no label", saved.SaveToINI(&out) && out.GetKeyCount("SAVED") == 1);
		char value[64];
		out.ReadString("SAVED", "Name", "", value, sizeof(value));
		Check("save: the name", std::strcmp(value, "Shown") == 0);
		std::strcpy(saved.UINameLabel, "NAME:Label");
		saved.SaveToINI(&out);
		out.ReadString("SAVED", "UIName", "", value, sizeof(value));
		Check("save: the label when there is one", std::strcmp(value, "NAME:Label") == 0 && out.GetKeyCount("SAVED") == 2);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
