// Two of GDlgSupp.cpp's helpers (wave 27, batch b13): the ping picture
// and the colour tooltip. Both are __fastcall with the number in ECX.
// Expected values by hand from the disassembly:
// - 0x4E33F0: 0, 1 and 2 ask PCX (0xAC4848, GetSurface 0x6BA140) for the
//   names at 0x844B18, 0x844B1C and 0x844B20 ("pingg.pcx", "pingy.pcx",
//   "pingr.pcx", the packet's pointer names) with no palette (0, or ECX
//   itself for 0) and answer its picture; any other number answers 0
//   (eax cleared first) without asking.
// - 0x4E5A10: -2, 0, 1, 2, 3 and 4 load (0x734E60, ECX the label, EDX 0)
//   "STT:PlayerColorRandom", "...Gold", "...Red", "...Blue", "...Green"
//   and "...Observer" (with GDlgSupp.cpp's lines 0x422 to 0x42C, which no
//   caller sees); any other number answers 0.
// The picture cache is filled as tests/w14d_gdlgsupp_test.cpp fills it;
// the string table is loaded without labels, so a text is
// "MISSING:'label'".
// VERIFIES 0x4E33F0
// VERIFIES 0x4E5A10
#include "graphics/surface.h"
#include "runtime/dictionary.h"
#include "text/stringtable.h"
#include "ui/gdlgsupp.h"
#include "ui/pcx.h"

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
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::string Narrow(WideChar const * text)
{
	if (text == nullptr) {
		return "<null>";
	}
	std::string out;
	for (WideChar const * at = text; *at != 0; ++at) {
		out += static_cast<char>(*at);
	}
	return out;
}

using PictureDict = Dictionary<Wstring, PCX::Entry>;
std::vector<PictureDict::Node *> PictureNodes;
PictureDict::Node * PictureBuckets[4];

unsigned HashName(Wstring const & name)
{
	return static_cast<unsigned>(std::strlen(name.PeekBuffer()));
}

BSurface * AddPicture(char const * name)
{
	auto * const node = new PictureDict::Node;
	node->Key = name;
	node->Value.Surface = new BSurface(2, 2);
	unsigned const bucket = HashName(node->Key) & 3u;
	node->Next = PictureBuckets[bucket];
	PictureBuckets[bucket] = node;
	++PCX::Instance.Pictures.Count;
	PictureNodes.push_back(node);
	return node->Value.Surface;
}

void TestPing()
{
	PictureDict & dict = PCX::Instance.Pictures;
	dict.Table = PictureBuckets;
	dict.TableSize = 4;
	dict.TableBits = 2;
	dict.HashFunction = &HashName;
	std::map<std::string, BSurface *> pictures;
	for (char const * name : {"pingg.pcx", "pingy.pcx", "pingr.pcx", "pingx.pcx", "ping.pcx"}) {
		pictures[name] = AddPicture(name);
	}
	Check("ping 0: green", GDlgSupp::PingPicture(0) == pictures["pingg.pcx"]
		&& PCX::LastFound.Surface == pictures["pingg.pcx"]);
	Check("ping 1: yellow", GDlgSupp::PingPicture(1) == pictures["pingy.pcx"]
		&& PCX::LastFound.Surface == pictures["pingy.pcx"]);
	Check("ping 2: red", GDlgSupp::PingPicture(2) == pictures["pingr.pcx"]
		&& PCX::LastFound.Surface == pictures["pingr.pcx"]);
	// Other numbers: 0, and the cache not asked (its last entry stays).
	for (int const other : {3, -1, -2, 4, 0x100, -0x7FFFFFFF - 1}) {
		Check("ping: another number, no picture", GDlgSupp::PingPicture(other) == nullptr
			&& PCX::LastFound.Surface == pictures["pingr.pcx"]);
	}
	// A picture missing from the cache: GetSurface's null.
	dict.Count = 0;
	for (PictureDict::Node *& bucket : PictureBuckets) {
		bucket = nullptr;
	}
	Check("ping: no picture cached", GDlgSupp::PingPicture(1) == nullptr && PCX::LastFound.Surface == nullptr);
	for (PictureDict::Node * node : PictureNodes) {
		delete node->Value.Surface;
		delete node;
	}
	PictureNodes.clear();
	// No table and no size: what PCX's destructor (at exit) can run on.
	dict.Table = nullptr;
	dict.Count = 0;
	dict.TableSize = 0;
}

void TestColorTip()
{
	struct Case
	{
		int Color;
		char const * Label;
	};
	Case const cases[] = {
		{-2, "STT:PlayerColorRandom"},
		{0, "STT:PlayerColorGold"},
		{1, "STT:PlayerColorRed"},
		{2, "STT:PlayerColorBlue"},
		{3, "STT:PlayerColorGreen"},
		{4, "STT:PlayerColorObserver"},
	};
	for (Case const & each : cases) {
		Check("color tip: the label's text",
			Narrow(GDlgSupp::ColorTip(each.Color)) == std::string("MISSING:'") + each.Label + "'");
	}
	for (int const other : {-1, -3, 5, 6, 7, 0x10000}) {
		Check("color tip: another number, null", GDlgSupp::ColorTip(other) == nullptr);
	}
}

} // namespace

int main()
{
	StringTable::IsLoaded = true;
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;
	TestPing();
	TestColorTip();
	StringTable::Unload();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
