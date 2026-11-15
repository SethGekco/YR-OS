// The keyboard commands of command/commands.h (wave 18b, middle range):
// their INI names, the texts the options dialog shows and their actions.
// Expected values by hand from the disassembly. No string table is loaded,
// so each label gives its own "missing" text, asked of the table again
// here; the source line does not change the text.
//
// The object walks: three selectable objects on the Top layer (the walk
// order of tests/w17l_displayslots_test.cpp), the first selected one
// recorded; Select and Deselect are recorders (CurrentObjects is kept by
// hand), so CenterMap has nothing to centre on. The four cursor modes are
// off (their setters are DisplayClass's).
// VERIFIES 0x538300
// VERIFIES 0x5365A0
// VERIFIES 0x5365B0
// VERIFIES 0x5365D0
// VERIFIES 0x5365F0
// VERIFIES 0x536610
// VERIFIES 0x5382E0
// VERIFIES 0x536A10
// VERIFIES 0x536A20
// VERIFIES 0x536A40
// VERIFIES 0x536A60
// VERIFIES 0x536A80
#include "w10a_world.h"

#include "anim/animclass.h"
#include "command/commands.h"
#include "display/displayclass.h"
#include "object/objectclass.h"
#include "text/stringtable.h"

#include <cstring>
#include <string>
#include <vector>

using namespace W10a;

namespace {

std::vector<std::string> Log;

// A selectable techno-flagged object that records being selected and
// deselected.
class Pickable : public AnimClass
{
public:
	explicit Pickable(char const * name) : Name(name)
	{
		AbstractFlags = static_cast<unsigned char>(AbstractFlag::Techno);
	}
	bool IsSelectable() const override { return true; }
	bool CanBeSelectedNow() const override { return true; }
	bool Select() override
	{
		Log.push_back(std::string("select ") + Name);
		return true;
	}
	void Deselect() override
	{
		Log.push_back(std::string("deselect ") + Name);
		DynamicVectorClass<ObjectClass *> & selected = ObjectClass::CurrentObjects;
		for (int i = 0; i < selected.Count; ++i) {
			if (selected.Items[i] == this) {
				selected.RemoveItem(i);
				break;
			}
		}
	}
	char const * Name;
};

bool Same(WideChar const * text, char const * label)
{
	WideChar const * const expected = StringTable::LoadString(label, nullptr, "", 0);
	if (text == nullptr || expected == nullptr) {
		return false;
	}
	for (int i = 0;; ++i) {
		if (text[i] != expected[i]) {
			return false;
		}
		if (text[i] == 0) {
			return true;
		}
	}
}

template<class Command>
void CheckTexts(char const * what, char const * name, char const * label, char const * category,
	char const * description)
{
	Command command;
	CommandClass const & base = command;
	std::string const prefix = what;
	Check((prefix + ": name").c_str(), base.GetName() != nullptr && std::strcmp(base.GetName(), name) == 0);
	Check((prefix + ": UI name").c_str(), Same(base.GetUIName(), label));
	Check((prefix + ": category").c_str(), Same(base.GetUICategory(), category));
	Check((prefix + ": description").c_str(), Same(base.GetUIDescription(), description));
	Check((prefix + ": CommandClass's slots").c_str(), !base.PreventCombinationOverride(0) && base.ExtraTriggerCondition(0)
		&& !base.ExtraTriggerCondition(0x800) && !base.CheckLoop55E020(0));
}

std::string Joined()
{
	std::string out;
	for (std::string const & line : Log) {
		out += line + ";";
	}
	Log.clear();
	return out;
}

void TestWalks()
{
	static Pickable t0("t0");
	static Pickable t1("t1");
	static Pickable t2("t2");
	for (LayerClass & layer : LayerArray) {
		layer.Clear();
	}
	LayerArray[4].AddItem(&t0);
	LayerArray[4].AddItem(&t1);
	LayerArray[4].AddItem(&t2);
	DynamicVectorClass<ObjectClass *> & selected = ObjectClass::CurrentObjects;
	selected.Clear();
	NextObjectCommandClass next;
	PrevObjectCommandClass previous;

	// Nothing selected: the walk's first.
	Log.clear();
	previous.Execute(0);
	std::string const firstPrev = Joined();
	next.Execute(0);
	std::string const firstNext = Joined();

	// t1 selected: deselected, then the neighbour selected.
	selected.AddItem(&t1);
	previous.Execute(0);
	std::string const afterPrev = Joined();
	selected.Clear();
	selected.AddItem(&t1);
	next.Execute(0);
	std::string const afterNext = Joined();
	selected.Clear();

	// Each walk's answers, asked directly, are what the commands select.
	ObjectClass * const prevFirst = DisplayClass::Instance.NextObject(nullptr);
	ObjectClass * const nextFirst = MapClass::Instance.NextObject(nullptr);
	ObjectClass * const prevAfter = DisplayClass::Instance.NextObject(&t1);
	ObjectClass * const nextAfter = MapClass::Instance.NextObject(&t1);
	auto name = [](ObjectClass * object) {
		return std::string(object == nullptr ? "none" : static_cast<Pickable *>(object)->Name);
	};
	Check("previous, none selected: the display walk's first", firstPrev == "select " + name(prevFirst) + ";");
	Check("next, none selected: the map walk's first", firstNext == "select " + name(nextFirst) + ";");
	Check("previous, t1 selected", afterPrev == "deselect t1;select " + name(prevAfter) + ";");
	Check("next, t1 selected", afterNext == "deselect t1;select " + name(nextAfter) + ";");
	Check("the walks differ around t1", prevAfter != nextAfter);

	// Nothing to walk: nothing deselected or selected.
	for (LayerClass & layer : LayerArray) {
		layer.Clear();
	}
	selected.AddItem(&t1);
	previous.Execute(0);
	next.Execute(0);
	Check("no objects: the selection kept", Log.empty() && selected.Count == 1);
	selected.Clear();
}

} // namespace

int main()
{
	static World theWorld;
	CheckTexts<NextObjectCommandClass>("next object", "NextObject", "TXT_NEXT_OBJECT", "TXT_SELECTION",
		"TXT_NEXT_OBJECT_DESC");
	CheckTexts<PrevObjectCommandClass>("previous object", "PreviousObject", "TXT_PREV_OBJECT", "TXT_SELECTION",
		"TXT_PREV_OBJECT_DESC");
	{
		CommandClass * const command = new PrevObjectCommandClass;
		delete command; // the deleting destructor through the base
		CommandClass * const other = new NextObjectCommandClass;
		delete other;
	}
	TestWalks();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
