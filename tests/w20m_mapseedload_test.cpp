// VERIFIES 0x597A10
// VERIFIES 0x5587F0
//
// Wave 20b, middle range: MapSeedClass::Load (?) and
// LoadOptionsClass::LoadDialog. Expected values by hand from the
// disassembly: a name goes to the vtable's slot 1, no name to the load
// dialog (Mode 1, no description, then the dialog run 0x558DD0, real
// since wave 22a, seen asking for its template).
#include "mapseed/mapseedclass.h"

#include "platform/windowops.h"

#include <cstdint>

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

// Slot 1 overridden: records the name it was given.
class Probe : public MapSeedClass
{
public:
	bool LoadMission(char const * name) override
	{
		++Calls;
		Name = name;
		return Answer;
	}

	int Calls = 0;
	char const * Name = nullptr;
	bool Answer = false;
};

// The dialog run (LoadOptionsClass::Process, 0x558DD0, converted in wave
// 22a) is seen where it asks for its template: what it asked and the
// fields then. No template is found, so it makes no dialog and answers
// false (a whole run is tests/w22a_loadprocess_test.cpp).
struct DialogSeen
{
	int Calls = 0;
	unsigned Template = 0;
	unsigned Mode = 0;
	WideChar const * Description = nullptr;
} dialog;

LoadOptionsClass * Watched = nullptr;

void Install()
{
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		++dialog.Calls;
		dialog.Template = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(name) & 0xFFFF);
		if (Watched != nullptr) {
			dialog.Mode = Watched->Mode;
			dialog.Description = Watched->Description;
		}
		return nullptr;
	};
}

void TestLoadWithName()
{
	dialog = {};
	Probe seed;
	Watched = &seed;
	char const name[] = "W20M.SED";
	seed.Answer = true;
	Check("name: slot 1's answer (true)", seed.Load(name));
	Check("name: slot 1 called with the name", seed.Calls == 1 && seed.Name == name);
	seed.Answer = false;
	Check("name: slot 1's answer (false)", !seed.Load(name) && seed.Calls == 2);
	Check("name: no dialog", dialog.Calls == 0);
	Check("name: the mode left", seed.Mode == 0 && seed.Description == seed.DescriptionBuffer);
	Watched = nullptr;
}

void TestLoadWithoutName()
{
	dialog = {};
	Probe seed;
	Watched = &seed;
	seed.Mode = 3;
	Check("no name: the dialog's answer (no dialog: false)", !seed.Load(nullptr));
	Check("no name: slot 1 not called", seed.Calls == 0);
	Check("no name: the load dialog's template asked", dialog.Calls == 1 && dialog.Template == 0xB7);
	Check("no name: Mode 1 and no description when it runs", dialog.Mode == 1 && dialog.Description == nullptr);
	Check("no name: the fields left so", seed.Mode == 1 && seed.Description == nullptr && seed.Result == -1);
	Watched = nullptr;
}

void TestLoadDialog()
{
	dialog = {};
	LoadOptionsClass options;
	Watched = &options;
	options.Mode = 2;
	static WideChar const text[] = u"x";
	options.Description = text;
	Check("dialog: the run's answer (no dialog: false)", !options.LoadDialog());
	Check("dialog: Mode 1, no description", dialog.Calls == 1 && dialog.Template == 0xB7 && dialog.Mode == 1
		&& dialog.Description == nullptr);
	Check("dialog: the other fields left", std::strcmp(options.Extension, "SAV") == 0
		&& options.SpaceRequirement == 0x800);
	Watched = nullptr;
}

} // namespace

int main()
{
	Install();
	TestLoadWithName();
	TestLoadWithoutName();
	TestLoadDialog();
	Platform::FindResourceHandler = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
