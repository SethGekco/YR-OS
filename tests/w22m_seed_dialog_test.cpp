// Wave 22b (middle range): MapSeedClass::Init_Dialog, the random map
// dialog's controls filled from the settings (mapseed/mapseeddialog), with
// the dialog's controls and messages handed to recorders of our own and a
// string table without labels (each text "MISSING:'label'"). Expected
// values by hand from the pseudocode and disassembly.
// VERIFIES 0x596E50
#include "library/library.h"
#include "mapseed/mapseedclass.h"

#include "platform/window.h"
#include "text/stringtable.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

struct Message
{
	int Control;
	unsigned Id;
	std::uintptr_t W;
	std::intptr_t L;
	std::string Text; // the wide text an lParam points to, narrowed
};

std::vector<int> Asked;
std::vector<Message> Sent;
std::map<int, int> Items; // a list's items: two to start with
std::map<int, int> Added;

void * Item(void *, int id)
{
	Asked.push_back(id);
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

std::string Narrow(std::intptr_t text)
{
	std::string out;
	for (WideChar const * c = reinterpret_cast<WideChar const *>(text); *c != 0; ++c) {
		out += static_cast<char>(*c);
	}
	return out;
}

std::intptr_t Send(void * window, unsigned id, std::uintptr_t w, std::intptr_t l)
{
	int const control = static_cast<int>(reinterpret_cast<std::uintptr_t>(window) - 0x10000);
	Message m{control, id, w, l, {}};
	if (id == 0x4C2 || id == 0x4BE) {
		m.Text = Narrow(l);
	}
	if (id == 0x4B4) {
		m.Text = reinterpret_cast<char const *>(l);
	}
	Sent.push_back(m);
	if (Items.find(control) == Items.end()) {
		Items[control] = 2;
	}
	switch (id) {
	case 0x146:
		return Items[control];
	case 0x144:
		--Items[control];
		return Items[control];
	case 0x4C2:
		return 10 + Added[control]++;
	case 0x4BE:
		return 7;
	default:
		return 0;
	}
}

// The messages to one control, in order.
std::vector<Message> To(int control)
{
	std::vector<Message> out;
	for (Message const & m : Sent) {
		if (m.Control == control) {
			out.push_back(m);
		}
	}
	return out;
}

std::string Missing(char const * label)
{
	return std::string("MISSING:'") + label + "'";
}

// A list emptied (two items), filled with `labels` (item data from
// `first`) and set to `selected`.
bool Filled(int control, std::vector<char const *> const & labels, int first, char const * selected)
{
	std::vector<Message> const m = To(control);
	std::size_t const want = 5 + labels.size() * 2 + 2;
	if (m.size() != want) {
		std::printf("control 0x%X: %zu messages\n", control, m.size());
		return false;
	}
	bool ok = m[0].Id == 0x146 && m[1].Id == 0x144 && m[2].Id == 0x146 && m[3].Id == 0x144 && m[4].Id == 0x146;
	for (std::size_t i = 0; i < labels.size(); ++i) {
		Message const & add = m[5 + i * 2];
		Message const & data = m[6 + i * 2];
		ok = ok && add.Id == 0x4C2 && add.W == 0 && add.Text == Missing(labels[i]);
		ok = ok && data.Id == 0x151 && data.W == 10 + i && data.L == first + static_cast<int>(i);
	}
	Message const & find = m[want - 2];
	Message const & select = m[want - 1];
	ok = ok && find.Id == 0x4BE && find.W == 0 && find.Text == Missing(selected);
	ok = ok && select.Id == 0x14E && select.W == 7 && select.L == 0;
	return ok;
}

} // namespace

int main()
{
	StringTable::IsLoaded = true;
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;
	Platform::DialogItemHandler = Item;
	Platform::SendMessageHandler = Send;

	MapSeedClass seed;
	seed.Theater = 1;
	seed.MapType = 4;
	seed.Resources = 2;
	seed.Time = 3;
	seed.Width = 9;       // clamped to 3
	seed.NumPlayers = 12; // clamped to 8
	seed.Seed = 1234;
	int dialog = 0;
	seed.Init_Dialog(&dialog);

	Check("the controls in order", Asked == std::vector<int>{0x3EA, 0x406, 0x405, 0x407, 0x408, 0x3FB, 0x3EB});
	Check("time", Filled(0x3EA, {"TXT_TIME_MORNING", "TXT_TIME_AFTERNOON", "TXT_TIME_DUSK", "TXT_TIME_NIGHT"}, 0,
		"TXT_TIME_NIGHT"));
	Check("map size, by the clamped width", Filled(0x406, {"TXT_MAPSIZE_SMALL", "TXT_MAPSIZE_MEDIUM",
		"TXT_MAPSIZE_LARGE", "TXT_MAPSIZE_VERY_LARGE"}, 0, "TXT_MAPSIZE_VERY_LARGE"));
	Check("map type, from 1", Filled(0x405, {"TXT_MAP_CONTINENT", "TXT_MAP_TEAM_CONTINENTS", "TXT_MAP_INLAND",
		"TXT_MAP_MOUNTAINOUS"}, 1, "TXT_MAP_MOUNTAINOUS"));
	Check("theater: two", Filled(0x407, {"Name:Temperate", "Name:Snow"}, 0, "Name:Snow"));
	Check("resources", Filled(0x408, {"TXT_RESOURCE_LOW", "TXT_RESOURCE_MODERATE", "TXT_RESOURCE_HIGH",
		"TXT_RESOURCE_EXTREME"}, 0, "TXT_RESOURCE_HIGH"));
	std::vector<Message> const text = To(0x3FB);
	Check("the seed's text", text.size() == 1 && text[0].Id == 0x4B4 && text[0].W == 0 && text[0].Text == "1234");
	std::vector<Message> const slider = To(0x3EB);
	Check("the players' slider", slider.size() == 2 && slider[0].Id == 0x406 && slider[0].W == 1
		&& slider[0].L == 0x80002 && slider[1].Id == 0x405 && slider[1].W == 1 && slider[1].L == 8);
	Check("the settings clamped", seed.Width == 3 && seed.NumPlayers == 8 && seed.Seed == 1234);

	// Map type 0 (the archipelago) is selected by its text though not
	// offered.
	Sent.clear();
	Items.clear();
	Added.clear();
	Asked.clear();
	seed.MapType = 0;
	seed.Init_Dialog(&dialog);
	std::vector<Message> const types = To(0x405);
	Check("map type 0", !types.empty() && types[types.size() - 2].Text == Missing("TXT_MAP_ARCHIPELAGO"));

	// Library Alpha 1 (RockPatch 1.01): urban and desert offered too.
	Library::Select(Library::Id::Alpha1);
	Sent.clear();
	Items.clear();
	Added.clear();
	Asked.clear();
	seed.MapType = 1;
	seed.Theater = 3;
	seed.Init_Dialog(&dialog);
	Check("alpha1 theater: four", Filled(0x407, {"Name:Temperate", "Name:Snow", "Name:Urban", "Name:Desert"}, 0,
		"Name:Desert"));
	Library::Clear();

	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	StringTable::Unload();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
