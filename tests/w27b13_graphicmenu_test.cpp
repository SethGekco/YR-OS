// The graphic menu's enabling (wave 27, batch b13). Expected values by hand
// from the disassembly:
// - 0x4F3AB0 GraphicMenuItem::Set_Enabled: the argument's byte compared
//   with Enabled (+0x09); equal: nothing; else stored, then slot 5 (+0x14)
//   called with the argument.
// - 0x4F2280 GraphicMenu::Enable_Item: a cursor over Items (+0x58) from
//   index 0 (vtable 0x7EA644, IsValid through 0x7EA648); each item whose
//   ID (+0x04) equals the id gets Set_Enabled (0x4F3AB0) with the flag;
//   Next (slot 2) and IsValid (slot 1) close each round. Items of other
//   ids are not touched; the order is the vector's.
// VERIFIES 0x4F3AB0
// VERIFIES 0x4F2280
#include "graphicmenu/graphicmenu.h"

#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

using Log = std::vector<std::string>;
Log events;

// An item whose slot 5 records (and slot 4, which nothing here calls).
class ProbeItem : public GraphicMenuItem
{
public:
	ProbeItem(int id, char const * name) : GraphicMenuItem(id), Name(name) {}
	void Selected_Changed(bool selected) override
	{
		events.push_back(std::string(Name) + " selected " + (selected ? "1" : "0"));
	}
	void Enabled_Changed(bool enabled) override
	{
		// The field is already the new value when the slot runs.
		events.push_back(std::string(Name) + " enabled " + (enabled ? "1" : "0") + (Enabled == enabled ? "" : " (stale)"));
	}
	char const * Name;
};

bool Same(Log const & expected)
{
	bool const ok = events == expected;
	if (!ok) {
		std::printf("  log:");
		for (std::string const & line : events) {
			std::printf(" [%s]", line.c_str());
		}
		std::printf("\n");
	}
	events.clear();
	return ok;
}

void TestSetEnabled()
{
	ProbeItem item(4, "i");
	Check("item: enabled at first", item.Enabled);
	item.GraphicMenuItem::Set_Enabled(true);
	Check("set enabled: the same value, nothing", Same({}) && item.Enabled);
	item.GraphicMenuItem::Set_Enabled(false);
	Check("set enabled: a change stored, slot 5 told", Same({"i enabled 0"}) && !item.Enabled);
	item.GraphicMenuItem::Set_Enabled(false);
	Check("set enabled: again the same, nothing", Same({}) && !item.Enabled);
	item.GraphicMenuItem::Set_Enabled(true);
	Check("set enabled: back", Same({"i enabled 1"}) && item.Enabled);
	Check("set enabled: Selected untouched", !item.Selected && item.ID == 4);
}

void TestEnableItem()
{
	// The menu is not deleted: its destructor paints the screen surfaces.
	auto * const menu = new GraphicMenu;
	menu->GraphicMenu::Enable_Item(1, false);
	Check("enable item: an empty menu", Same({}));

	ProbeItem a(7, "a");
	ProbeItem b(8, "b");
	ProbeItem c(7, "c");
	ProbeItem d(-1, "d");
	ProbeItem e(7, "e");
	for (ProbeItem * item : {&a, &b, &c, &d, &e}) {
		menu->Items.AddItem(item);
	}
	c.Enabled = false; // already off: no call for it
	menu->GraphicMenu::Enable_Item(7, false);
	Check("enable item: the items of that id, in order, the changed ones told", Same({"a enabled 0", "e enabled 0"})
		&& !a.Enabled && b.Enabled && !c.Enabled && d.Enabled && !e.Enabled);
	menu->GraphicMenu::Enable_Item(7, true);
	Check("enable item: all three back", Same({"a enabled 1", "c enabled 1", "e enabled 1"}) && a.Enabled && c.Enabled
		&& e.Enabled);
	menu->GraphicMenu::Enable_Item(-1, false);
	Check("enable item: a negative id", Same({"d enabled 0"}) && !d.Enabled && b.Enabled);
	menu->GraphicMenu::Enable_Item(9, false);
	Check("enable item: no such id", Same({}));
	menu->Items.Clear();
}

} // namespace

int main()
{
	TestSetEnabled();
	TestEnableItem();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
