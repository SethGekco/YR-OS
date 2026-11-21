// VERIFIES 0x597A10
// VERIFIES 0x5587F0
//
// Wave 20b, middle range: MapSeedClass::Load (?) and
// LoadOptionsClass::LoadDialog. Expected values by hand from the
// disassembly: a name goes to the vtable's slot 1, no name to the load
// dialog (Mode 1, no description, then the dialog run 0x558DD0, here a
// handler).
#include "mapseed/mapseedclass.h"

#include "runtime/pending.h"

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

struct DialogSeen
{
	int Calls = 0;
	LoadOptionsClass * Self = nullptr;
	unsigned Mode = 0;
	WideChar const * Description = nullptr;
	unsigned Answer = 0;
} dialog;

void TestLoadWithName()
{
	Pending::Handler run(0x558DD0, [](LoadOptionsClass * self) -> bool {
		++dialog.Calls;
		dialog.Self = self;
		return true;
	});
	dialog = {};
	Probe seed;
	char const name[] = "W20M.SED";
	seed.Answer = true;
	Check("name: slot 1's answer (true)", seed.Load(name));
	Check("name: slot 1 called with the name", seed.Calls == 1 && seed.Name == name);
	seed.Answer = false;
	Check("name: slot 1's answer (false)", !seed.Load(name) && seed.Calls == 2);
	Check("name: no dialog", dialog.Calls == 0);
	Check("name: the mode left", seed.Mode == 0 && seed.Description == seed.DescriptionBuffer);
}

void TestLoadWithoutName()
{
	Pending::Handler run(0x558DD0, [](LoadOptionsClass * self) -> bool {
		++dialog.Calls;
		dialog.Self = self;
		dialog.Mode = self->Mode;
		dialog.Description = self->Description;
		return dialog.Answer != 0;
	});
	dialog = {};
	Probe seed;
	seed.Mode = 3;
	dialog.Answer = 1;
	Check("no name: the dialog's answer (true)", seed.Load(nullptr));
	Check("no name: slot 1 not called", seed.Calls == 0);
	Check("no name: the dialog run on this one", dialog.Calls == 1 && dialog.Self == &seed);
	Check("no name: Mode 1 and no description when it runs", dialog.Mode == 1 && dialog.Description == nullptr);
	Check("no name: the fields left so", seed.Mode == 1 && seed.Description == nullptr);
	dialog.Answer = 0;
	Check("no name: the dialog's answer (false)", !seed.Load(nullptr) && dialog.Calls == 2);
}

void TestLoadDialog()
{
	Pending::Handler run(0x558DD0, [](LoadOptionsClass * self) -> bool {
		++dialog.Calls;
		dialog.Self = self;
		dialog.Mode = self->Mode;
		dialog.Description = self->Description;
		return dialog.Answer != 0;
	});
	dialog = {};
	LoadOptionsClass options;
	options.Mode = 2;
	static WideChar const text[] = u"x";
	options.Description = text;
	dialog.Answer = 1;
	Check("dialog: the run's answer", options.LoadDialog());
	Check("dialog: Mode 1, no description", dialog.Calls == 1 && dialog.Self == &options && dialog.Mode == 1
		&& dialog.Description == nullptr);
	Check("dialog: the other fields left", std::strcmp(options.Extension, "SAV") == 0
		&& options.SpaceRequirement == 0x800);
}

} // namespace

int main()
{
	TestLoadWithName();
	TestLoadWithoutName();
	TestLoadDialog();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
