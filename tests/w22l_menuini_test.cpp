// The graphic menu's INI side and its loop (wave 22b, lower range): the
// three item readers and the dispatcher over INI text in memory, the
// menu's reader and its file loader (files written into this test's own
// directory), and the menu loop driven by a probe mouse and the real input
// queue. No picture, palette or movie file exists, so the background is
// always the PCX picture without its picture (an empty rectangle: the
// items' offset stays 0, 0) and the readers' origins are not seen; the
// VQA and Bink branches are not taken. The sound object (0x5D0470 ..
// 0x5D0580, the middle range's, real since wave 22b) is seen through its
// fields: with a sound device (CallBackProbe::ClockProbe lends a stand-in)
// it takes the key's text as its name (a quirk) and the volume from the
// value's second token. The mouse hold (Mouse_Release_Hold 0x622610, real
// since wave 23a) is seen through MouseHolds and the probe mouse's capture
// slots. Expected values by hand from the disassembly.
// VERIFIES 0x4F2C70
// VERIFIES 0x4F3140
// VERIFIES 0x4F3B80
// VERIFIES 0x4F38B0
// VERIFIES 0x4F1B80
// VERIFIES 0x4F1CA0
// VERIFIES 0x4F2300
#include "graphicmenu/graphicmenu.h"

#include "graphics/surface.h"
#include "ini/iniclass.h"
#include "runtime/bufferstraw.h"
#include "runtime/pending.h"
#include "shell/msanim.h"
#include "shell/msengine.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"
#include "w19l_callbackprobe.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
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

// A surface without pixels: fills and copies do nothing.
class QuietSurface : public Surface
{
public:
	QuietSurface() : Surface(640, 480) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool Fill(unsigned) override { return true; }
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
	bool CopyFromPart(RectangleStruct const *, Surface *, RectangleStruct const *, bool, bool) override { return true; }
};

// Whether `sound` was made from `key` with the volume `volume` (0..255).
bool SoundIs(MenuSound const * sound, char const * key, int volume)
{
	return sound != nullptr && sound->Name == key && sound->Volume == volume;
}

// Loads `text` into `ini`.
void LoadText(INIClass & ini, std::string const & text)
{
	BufferStraw source(const_cast<char *>(text.data()), static_cast<int>(text.size()));
	ini.Load(source, false);
}

bool RectIs(RectangleStruct const & rect, int x, int y, int width, int height)
{
	return rect.X == x && rect.Y == y && rect.Width == width && rect.Height == height;
}

std::string const ItemText =
	"[Pic]\n"
	"Type=Image\n"
	"ID=11\n"
	"Origin=5,6\n"
	"ActiveRect=10,20,30,40\n"
	"Image=W22LPIC.PCX\n"
	"HighlightSound=Hover,20\n"
	"SelectVQ=W22LGO.VQA\n"
	"SelectSound=Click,60\n"
	"[Bare]\n"
	"Type=Image\n"
	"ID=15\n"
	"[NoID]\n"
	"Type=Image\n"
	"Image=W22LPIC.PCX\n"
	"[Keys]\n"
	"Type=Shortcut\n"
	"ID=12\n"
	"Keys=esc,ctrl-a\n"
	"[KeysNoID]\n"
	"Type=Shortcut\n"
	"Keys=esc\n"
	"[Moving]\n"
	"Type=Anim\n"
	"ID=13\n"
	"Image=W22LANIM.SHP\n"
	"Palette=W22LANIM.PAL\n"
	"Origin=1,2\n"
	"ActiveRect=3,4,5,6\n"
	"Rate=9\n"
	"Loop=no\n"
	"[NoPalette]\n"
	"Type=Anim\n"
	"ID=16\n"
	"Image=W22LANIM.SHP\n"
	"[NoImage]\n"
	"Type=Anim\n"
	"ID=17\n"
	"Palette=W22LANIM.PAL\n"
	"[Other]\n"
	"Type=Picture\n"
	"ID=14\n"
	"[Lower]\n"
	"Type=image\n"
	"ID=18\n";

void TestReaders()
{
	INIClass ini;
	LoadText(ini, ItemText);
	MSEngine engine;
	Point2D const offset{100, 200};

	// The picture reader: the rectangle moved by the offset, the movie's
	// name, the highlight sound made with its key, the picture added.
	Wstring pic("Pic");
	GraphicMenuItem * const item = GraphicMenuImageItem::Read_INI(pic, ini, &engine, &offset);
	auto * const image = static_cast<GraphicMenuImageItem *>(item);
	Check("image: made", item != nullptr && item->ID == 11);
	Check("image: the rectangle moved", image != nullptr && RectIs(image->Rect, 110, 220, 30, 40));
	Check("image: the movie", image != nullptr && image->Movie == "W22LGO.VQA" && image->Engine == &engine);
	Check("image: the highlight sound", image != nullptr && SoundIs(image->HighlightSound, "HighlightSound", 51));
	Check("image: no select sound from its own reader", item != nullptr && item->SelectSound == nullptr);
	Check("image: one picture on the engine", image != nullptr && image->Image != nullptr
		&& image->Highlight == nullptr && image->Disabled == nullptr && engine.Anims.Count == 1);
	delete item;

	// Nothing but an ID: an item without pictures or sounds.
	Wstring bare("Bare");
	GraphicMenuItem * const plain = GraphicMenuImageItem::Read_INI(bare, ini, &engine, &offset);
	auto * const plainImage = static_cast<GraphicMenuImageItem *>(plain);
	Check("image: only an ID", plain != nullptr && plain->ID == 15 && plainImage->Image == nullptr
		&& plainImage->HighlightSound == nullptr && RectIs(plainImage->Rect, 100, 200, 0, 0));
	delete plain;
	Wstring noID("NoID");
	Check("image: no ID, no item", GraphicMenuImageItem::Read_INI(noID, ini, &engine, &offset) == nullptr);

	// The shortcut reader.
	Wstring keys("Keys");
	GraphicMenuItem * const shortcut = GraphicMenuShortcutItem::Read_INI(keys, ini);
	auto * const keyed = static_cast<GraphicMenuShortcutItem *>(shortcut);
	Check("shortcut: made", shortcut != nullptr && shortcut->ID == 12 && keyed->Keys.Count == 2
		&& keyed->Keys.Items[0] == 0x1B && keyed->Keys.Items[1] == 0x241);
	delete shortcut;
	Wstring keysNoID("KeysNoID");
	Check("shortcut: no ID, no item", GraphicMenuShortcutItem::Read_INI(keysNoID, ini) == nullptr);

	// The animation reader: no such files, so no palette and nothing on
	// the engine; the rectangle moved.
	int const before = engine.Anims.Count;
	Wstring moving("Moving");
	GraphicMenuItem * const anim = GraphicMenuAnimItem::Read_INI(moving, ini, &engine, &offset);
	auto * const animated = static_cast<GraphicMenuAnimItem *>(anim);
	Check("anim: made", anim != nullptr && anim->ID == 13 && RectIs(animated->Rect, 103, 204, 5, 6)
		&& animated->Palette == nullptr && engine.Anims.Count == before);
	delete anim;
	Wstring noPalette("NoPalette");
	Wstring noImage("NoImage");
	Check("anim: no palette, no item", GraphicMenuAnimItem::Read_INI(noPalette, ini, &engine, &offset) == nullptr);
	Check("anim: no image, no item", GraphicMenuAnimItem::Read_INI(noImage, ini, &engine, &offset) == nullptr);
	Wstring noAnimID("Keys"); // a section without Image: the ID is read first
	Check("anim: the ID comes first", GraphicMenuAnimItem::Read_INI(noAnimID, ini, &engine, &offset) == nullptr);

	// The dispatcher: the type picks the reader; the select sound is the
	// dispatcher's.
	GraphicMenuItem * const chosen = GraphicMenuItem::Read_INI(pic, ini, &engine, &offset);
	Check("dispatch: a picture", dynamic_cast<GraphicMenuImageItem *>(chosen) != nullptr && chosen->ID == 11);
	Check("dispatch: the select sound", chosen != nullptr && SoundIs(chosen->SelectSound, "SelectSound", 153)
		&& SoundIs(static_cast<GraphicMenuImageItem *>(chosen)->HighlightSound, "HighlightSound", 51));
	delete chosen;
	GraphicMenuItem * const short2 = GraphicMenuItem::Read_INI(keys, ini, &engine, &offset);
	Check("dispatch: a shortcut, no sound", dynamic_cast<GraphicMenuShortcutItem *>(short2) != nullptr
		&& short2->SelectSound == nullptr);
	delete short2;
	GraphicMenuItem * const anim2 = GraphicMenuItem::Read_INI(moving, ini, &engine, &offset);
	Check("dispatch: an animation", dynamic_cast<GraphicMenuAnimItem *>(anim2) != nullptr);
	delete anim2;
	Wstring other("Other");
	Wstring lower("Lower");
	Wstring missing("Missing");
	Check("dispatch: another type", GraphicMenuItem::Read_INI(other, ini, &engine, &offset) == nullptr);
	Check("dispatch: the type is compared exactly", GraphicMenuItem::Read_INI(lower, ini, &engine, &offset) == nullptr);
	Check("dispatch: no section", GraphicMenuItem::Read_INI(missing, ini, &engine, &offset) == nullptr);
	Check("dispatch: a reader's null", GraphicMenuItem::Read_INI(noID, ini, &engine, &offset) == nullptr);

	// The pictures the readers added stay the engine's.
	for (int i = 0; i < engine.Anims.Count; ++i) {
		delete engine.Anims.Items[i];
	}
	engine.Anims.Count = 0;
}

void WriteText(char const * name, std::string const & text)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file == nullptr) {
		std::printf("FAIL cannot write %s\n", name);
		++failures;
		return;
	}
	std::fwrite(text.data(), 1, text.size(), file);
	std::fclose(file);
}

void TestMenuReader()
{
	std::string const text = "[Menu]\n"
		"Background=W22LBG\n"
		"Theme=W22LTHEME\n"
		"ItemMax=4\n"
		"0=Pic\n"
		"2=Keys\n"
		"3=Moving\n"
		"4=Other\n"
		"5=Bare\n"
		"[Plain]\n"
		"ItemMax=-1\n"
		"0=Keys\n"
		"[Default]\n"
		"1=Keys\n"
		"100=Bare\n"
		"101=Pic\n"
		+ ItemText;
	INIClass ini;
	LoadText(ini, text);

	Wstring absent("Absent");
	Check("menu: no section, no menu", GraphicMenu::Read_INI(ini, absent) == nullptr);

	Wstring section("Menu");
	GraphicMenu * const menu = GraphicMenu::Read_INI(ini, section);
	Check("menu: made", menu != nullptr);
	if (menu == nullptr) {
		return;
	}
	Check("menu: the background's name and the theme", menu->BackgroundName == "W22LBG.PCX"
		&& menu->ThemeName == "W22LTHEME");
	// No VQA or BIK file: the PCX picture, first on the engine.
	Check("menu: the PCX background", dynamic_cast<MSPCXAnim *>(menu->Background) != nullptr
		&& menu->Engine.Anims.Count >= 1 && menu->Engine.Anims.Items[0] == menu->Background);
	// Keys 0 to 4: Pic, Keys, Moving (Other is no item; 5 is past ItemMax).
	Check("menu: three items in key order", menu->Items.Count == 3 && menu->Items.Items[0]->ID == 11
		&& menu->Items.Items[1]->ID == 12 && menu->Items.Items[2]->ID == 13);
	// The empty background rectangle: the items' offset is 0, 0.
	Check("menu: the offset", RectIs(static_cast<GraphicMenuImageItem *>(menu->Items.Items[0])->Rect, 10, 20, 30, 40)
		&& RectIs(static_cast<GraphicMenuAnimItem *>(menu->Items.Items[2])->Rect, 3, 4, 5, 6));
	Check("menu: the item's sounds", SoundIs(menu->Items.Items[0]->SelectSound, "SelectSound", 153)
		&& SoundIs(static_cast<GraphicMenuImageItem *>(menu->Items.Items[0])->HighlightSound, "HighlightSound", 51));
	// The picture item's picture follows the background on the engine.
	Check("menu: the item's picture on the engine", menu->Engine.Anims.Count == 2);
	delete menu;

	// No background (its name is still ".PCX"), the default theme, no
	// items when ItemMax is below 0.
	Wstring plainSection("Plain");
	GraphicMenu * const plain = GraphicMenu::Read_INI(ini, plainSection);
	Check("plain: made", plain != nullptr);
	if (plain != nullptr) {
		Check("plain: the background's name", plain->BackgroundName == ".PCX" && plain->Background == nullptr);
		Check("plain: the default theme", plain->ThemeName == "Intro");
		Check("plain: no items", plain->Items.Count == 0 && plain->Engine.Anims.Count == 0);
		delete plain;
	}

	// ItemMax 100 by default: key 100 is read, 101 is not.
	Wstring defaultSection("Default");
	GraphicMenu * const fallback = GraphicMenu::Read_INI(ini, defaultSection);
	Check("default: keys 1 and 100", fallback != nullptr && fallback->Items.Count == 2
		&& fallback->Items.Items[0]->ID == 12 && fallback->Items.Items[1]->ID == 15);
	delete fallback;
}

void TestLoad()
{
	// The files go in this test's own directory.
	mkdir("w22l_menuini.d", 0755);
	if (chdir("w22l_menuini.d") != 0) {
		Check("load: the directory", false);
		return;
	}
	WriteText("W22LMENU.INI", "[Menu]\nTheme=FromFile\n1=Keys\n" + ItemText);
	WriteText("W22LNONE.INI", "; nothing but a comment\n");

	Wstring section("Menu");
	Check("load: no file", GraphicMenu::Load(Wstring("W22LGONE.INI"), section) == nullptr);
	Check("load: a file without sections", GraphicMenu::Load(Wstring("W22LNONE.INI"), section) == nullptr);
	Wstring absent("Absent");
	Check("load: no such section", GraphicMenu::Load(Wstring("W22LMENU.INI"), absent) == nullptr);
	GraphicMenu * const menu = GraphicMenu::Load(Wstring("W22LMENU.INI"), section);
	Check("load: the menu", menu != nullptr && menu->ThemeName == "FromFile" && menu->Items.Count == 1
		&& menu->Items.Items[0]->ID == 12);
	delete menu;

	std::remove("W22LMENU.INI");
	std::remove("W22LNONE.INI");
	if (chdir("..") == 0) {
		rmdir("w22l_menuini.d");
	}
}

// The loop's items: a rectangle, keys, and what happens to them.
class RunItem : public GraphicMenuItem
{
public:
	RunItem(int id, char const * name, RectangleStruct rect, unsigned key)
		: GraphicMenuItem(id), Name(name), Rect(rect), Key(key)
	{
	}
	bool Handles_Key(unsigned key) override
	{
		events.push_back(std::string(Name) + " key? " + std::to_string(key));
		return key == Key;
	}
	bool Contains(Point2D const & point) override
	{
		events.push_back(std::string(Name) + " at? " + std::to_string(point.X) + "," + std::to_string(point.Y));
		return point.X >= Rect.X && point.X < Rect.X + Rect.Width && point.Y >= Rect.Y && point.Y < Rect.Y + Rect.Height;
	}
	void Activate(MSEngine * engine) override
	{
		events.push_back(std::string(Name) + " activated" + (engine != nullptr ? "" : " without engine"));
	}
	void Selected_Changed(bool selected) override
	{
		events.push_back(std::string(Name) + " selected " + (selected ? "1" : "0"));
	}
	char const * Name;
	RectangleStruct Rect;
	unsigned Key;
};

class RunMouse : public WWMouseClass
{
public:
	void HideCursor() override { events.push_back("hide"); }
	void ShowCursor() override { events.push_back("show"); }
	int GetX() const override
	{
		events.push_back("x");
		return At.X;
	}
	int GetY() const override
	{
		events.push_back("y");
		return At.Y;
	}
	void func_3C(Surface *, bool) override {}
	void func_40(Surface *, bool) override {}
	bool IsCaptured() const override
	{
		events.push_back("captured?");
		return Held;
	}
	void CaptureMouse() override
	{
		events.push_back("capture");
		Held = true;
	}
	Point2D At{0, 0};
	bool Held = false;
};

// Keys put in the queue at the first pass of the idle work (Engine.Run's
// frame) after `pending` is set. Keys queued before the loop would be
// dropped: its InputManagerClass::DoSomething empties the queue.
std::vector<unsigned short> later;
bool pending = false;

void TestRun()
{
	RunMouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	InputManagerClass input;
	InputManagerClass * const savedInput = InputManagerClass::Instance;
	InputManagerClass::Instance = &input;
	int const savedHolds = MouseHolds;
	CallBackProbe::Probe idle{[]() {
		if (pending) {
			for (unsigned short key : later) {
				InputManagerClass::Instance->Put(key);
			}
			pending = false;
		}
	}};

	auto const makeMenu = []() {
		GraphicMenu * const menu = new GraphicMenu();
		menu->Items.AddItem(new RunItem(21, "a", RectangleStruct{10, 10, 20, 20}, 0x241));
		menu->Items.AddItem(new RunItem(22, "b", RectangleStruct{50, 10, 20, 20}, 0x1B));
		return menu;
	};

	// A key queued before the loop is dropped. The first frame hovers
	// over nothing; at the second the key comes: the first item that
	// handles it is selected and chosen, then activated.
	GraphicMenu * menu = makeMenu();
	input.Put(0x241);
	mouse.At = Point2D{0, 0};
	later = {0x1B};
	pending = true;
	MouseHolds = 1;
	events.clear();
	Check("run: the key's item", menu->Run() == 22);
	Check("run: the key's order", events == Log{"hide", "show", "y", "x", "a at? 0,0", "b at? 0,0", "hide", "show",
		"y", "x", "a key? 27", "b key? 27", "b selected 1", "b activated", "captured?", "capture"});
	Check("run: the last hold released", MouseHolds == 0 && mouse.Held);
	events.clear();
	delete menu;

	// The item under the mouse is selected; a click (key 1 and its two
	// words) chooses the item under the mouse, already selected.
	menu = makeMenu();
	mouse.At = Point2D{15, 12};
	later = {1, 15, 12};
	pending = true;
	MouseHolds = 0;
	events.clear();
	Check("run: the clicked item", menu->Run() == 21);
	Check("run: hover, then click", events == Log{"hide", "show", "y", "x", "a at? 15,12", "a selected 1", "hide",
		"show", "y", "x", "a at? 15,12", "a activated", "captured?"});
	Check("run: no hold to release", MouseHolds == 0);
	events.clear();
	delete menu;

	// A key nobody handles chooses nothing; Enter takes the item under
	// the mouse as the left button does.
	menu = makeMenu();
	mouse.At = Point2D{55, 15};
	later = {0x58, 0x0D};
	pending = true;
	MouseHolds = 3;
	events.clear();
	Check("run: enter", menu->Run() == 22);
	Check("run: an unknown key, then enter", events == Log{"hide", "show", "y", "x", "a at? 55,15", "b at? 55,15",
		"b selected 1", "hide", "show", "y", "x", "a key? 88", "b key? 88", "hide", "show", "y", "x", "a at? 55,15",
		"b at? 55,15", "b activated"});
	Check("run: holds left", MouseHolds == 2);
	events.clear();
	delete menu;

	// Hovering over b, then ctrl-a: the selection moves to a, which is
	// chosen.
	menu = makeMenu();
	mouse.At = Point2D{52, 12};
	later = {0x241};
	pending = true;
	MouseHolds = 1;
	mouse.Held = false;
	events.clear();
	Check("run: a shortcut after hovering elsewhere", menu->Run() == 21);
	Check("run: the selection follows the key", events == Log{"hide", "show", "y", "x", "a at? 52,12", "b at? 52,12",
		"b selected 1", "hide", "show", "y", "x", "a key? 577", "b selected 0", "a selected 1", "a activated",
		"captured?", "capture"});
	Check("run: captured again", MouseHolds == 0 && mouse.Held);
	events.clear();
	delete menu;

	MouseHolds = savedHolds;
	InputManagerClass::Instance = savedInput;
	WWMouseClass::Instance = savedMouse;
}

} // namespace

int main()
{
	QuietSurface hidden;
	QuietSurface background;
	QuietSurface screen;
	Surface * const savedAlternate = DSurface::Alternate;
	Surface * const savedHidden = DSurface::Hidden;
	Surface * const savedPrimary = DSurface::Primary;
	bool const savedFocus = DSurface::IsFocused;
	DSurface::Alternate = &background;
	DSurface::Hidden = &hidden;
	DSurface::Primary = &screen;
	DSurface::IsFocused = true;

	{
		CallBackProbe::ClockProbe device([] {});
		TestReaders();
		TestMenuReader();
		TestLoad();
	}
	TestRun();

	DSurface::Alternate = savedAlternate;
	DSurface::Hidden = savedHidden;
	DSurface::Primary = savedPrimary;
	DSurface::IsFocused = savedFocus;

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
