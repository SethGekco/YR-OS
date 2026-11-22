// The graphic menu and its items (wave 22b, lower range): the base item's
// slots and setters, the animation, picture and shortcut items, the key
// names, the menu's constructor, destructor, background and enabling, and
// the two vector cursors. The sound object (0x5D0470 .. 0x5D0590) is the
// middle range's, real since wave 22b: its play does nothing, and with a
// sound device (CallBackProbe::ClockProbe lends a stand-in) it takes the
// key's text as its name (a quirk) and the volume from the name's second
// token. No file exists here, so
// the animation item makes no animation and the picture item's movie is
// never played; the picture items' PCX pictures are made without a
// picture. Expected values by hand from the disassembly.
// VERIFIES 0x4F3A50
// VERIFIES 0x4F3A70
// VERIFIES 0x4F3B20
// VERIFIES 0x4F3B00
// VERIFIES 0x4F3AF0
// VERIFIES 0x4F3B10
// VERIFIES 0x4F3AD0
// VERIFIES 0x4F3AE0
// VERIFIES 0x4F3A90
// VERIFIES 0x4F2F10
// VERIFIES 0x4F3070
// VERIFIES 0x4F30E0
// VERIFIES 0x4F3090
// VERIFIES 0x4F3460
// VERIFIES 0x4F3600
// VERIFIES 0x4F3840
// VERIFIES 0x4F3640
// VERIFIES 0x4F37A0
// VERIFIES 0x4F3690
// VERIFIES 0x4F3720
// VERIFIES 0x4F3C40
// VERIFIES 0x4F3E90
// VERIFIES 0x4F3F60
// VERIFIES 0x4F3EE0
// VERIFIES 0x4F3D40
// VERIFIES 0x4F2140
// VERIFIES 0x4F21A0
// VERIFIES 0x4F2830
// VERIFIES 0x4F2640
// VERIFIES 0x4F28C0
// VERIFIES 0x4F28B0
// VERIFIES 0x4F2B40
// VERIFIES 0x4F2B50
// VERIFIES 0x4F3FD0
// VERIFIES 0x4F3FC0
// VERIFIES 0x4F3FF0
// VERIFIES 0x4F4000
#include "w19l_callbackprobe.h"

#include "graphicmenu/graphicmenu.h"

#include "graphics/surface.h"
#include "runtime/pending.h"
#include "shell/msanim.h"
#include "shell/msengine.h"

#include <cstdio>
#include <cstring>
#include <new>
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

class MenuSurface : public Surface
{
public:
	MenuSurface(char const * name, int width, int height) : Surface(width, height), Name(name) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool Fill(unsigned color) override
	{
		events.push_back(std::string("fill ") + Name + " " + std::to_string(color));
		return true;
	}
	bool CopyFromWhole(Surface * source, bool unknown1, bool unknown2) override
	{
		events.push_back(std::string("whole ") + Name + " <- " + static_cast<MenuSurface *>(source)->Name + " "
			+ (unknown1 ? "1" : "0") + (unknown2 ? "1" : "0"));
		return true;
	}
	char const * Name;
};

// An item whose slots 0, 4 and 5 record.
class ProbeItem : public GraphicMenuItem
{
public:
	ProbeItem(int id, char const * name) : GraphicMenuItem(id), Name(name) {}
	~ProbeItem() override { events.push_back(std::string("delete ") + Name); }
	void Selected_Changed(bool selected) override
	{
		events.push_back(std::string(Name) + " selected " + (selected ? "1" : "0"));
	}
	void Enabled_Changed(bool enabled) override
	{
		events.push_back(std::string(Name) + " enabled " + (enabled ? "1" : "0"));
	}
	char const * Name;
};

// An animation that records its deletion.
class ProbeAnim : public MSAnim
{
public:
	explicit ProbeAnim(char const * name) : Name(name) {}
	~ProbeAnim() override { events.push_back(std::string("anim gone ") + Name); }
	char const * Name;
};

MenuSound * NewSound()
{
	return new (::operator new(MenuSoundSize)) MenuSound(Wstring("SelectSound"), Wstring("Click,40"));
}

void TestBaseItem()
{
	GraphicMenuItem item(7);
	Check("item: ID 7, not selected, enabled, no sound", item.ID == 7 && !item.Selected && item.Enabled
		&& item.SelectSound == nullptr);
	Check("item: no key", !item.Handles_Key(0x241));
	Check("item: no point", !item.Contains(Point2D{0, 0}));
	item.Activate(nullptr);         // no sound: nothing
	item.Selected_Changed(true);    // nothing
	item.Enabled_Changed(false);    // nothing
	Check("item: slots 4 and 5 leave the fields", !item.Selected && item.Enabled);

	ProbeItem probe(3, "p");
	events.clear();
	probe.Set_Selected(true);
	probe.Set_Selected(true);
	probe.Set_Enabled(false);
	probe.Set_Enabled(false);
	probe.Set_Enabled(true);
	probe.Set_Selected(false);
	Check("setters: slot 4 or 5 once per change", events == Log{"p selected 1", "p enabled 0", "p enabled 1",
		"p selected 0"});
	Check("setters: stored", !probe.Selected && probe.Enabled);

	// The sound: played by Activate (an empty function: the sound is left
	// as it was), destroyed and freed with the item (the deleting
	// destructor through the base).
	CallBackProbe::ClockProbe device([] {});
	GraphicMenuItem * const owner = new GraphicMenuItem(1);
	MenuSound * const sound = NewSound();
	Check("sound: the key's text, 40 percent", sound->Name == "SelectSound" && sound->Volume == 102);
	owner->SelectSound = sound;
	owner->Activate(nullptr);
	Check("activate: the sound unchanged", owner->SelectSound == sound && sound->Name == "SelectSound"
		&& sound->Volume == 102);
	delete owner;
}

void TestAnimItem(MSEngine & engine)
{
	// No such files: no palette, no animation.
	GraphicMenuItem * const item = new GraphicMenuAnimItem(4, &engine, Point2D{10, 20}, RectangleStruct{100, 50, 30, 20},
		Wstring("W22LNONE.SHP"), Wstring("W22LNONE.PAL"), 5, true);
	auto * const anim = static_cast<GraphicMenuAnimItem *>(item);
	Check("anim item: ID, rectangle", anim->ID == 4 && anim->Rect.X == 100 && anim->Rect.Y == 50
		&& anim->Rect.Width == 30 && anim->Rect.Height == 20);
	Check("anim item: no palette, nothing added", anim->Palette == nullptr && anim->Unknown20 == 0
		&& engine.Anims.Count == 0);
	Check("anim item: the top left corner is in", item->Contains(Point2D{100, 50}));
	Check("anim item: the last cell is in", item->Contains(Point2D{129, 69}));
	Check("anim item: the right edge is out", !item->Contains(Point2D{130, 60}));
	Check("anim item: the bottom edge is out", !item->Contains(Point2D{110, 70}));
	Check("anim item: left of it is out", !item->Contains(Point2D{99, 60}));
	Check("anim item: no key", !item->Handles_Key(0x1B));
	item->Enabled = false;
	Check("anim item: disabled, nothing is in", !item->Contains(Point2D{110, 60}));
	delete item; // no palette: only the base's
}

void TestImageItem(MSEngine & engine, MenuSurface & hidden)
{
	(void)hidden;
	GraphicMenuItem * const item = new GraphicMenuImageItem(9, &engine, Point2D{40, 60}, RectangleStruct{40, 60, 100, 25},
		Wstring("W22LA.PCX"), Wstring("W22LB.PCX"), Wstring("W22LC.PCX"), Wstring(""), Wstring("W22LM.VQA"));
	auto * const image = static_cast<GraphicMenuImageItem *>(item);
	Check("image item: ID, engine, rectangle", image->ID == 9 && image->Engine == &engine && image->Rect.X == 40
		&& image->Rect.Y == 60 && image->Rect.Width == 100 && image->Rect.Height == 25);
	Check("image item: no sound, the movie's name", image->HighlightSound == nullptr && image->Movie == "W22LM.VQA");
	Check("image item: three pictures, highlight first", engine.Anims.Count == 3
		&& engine.Anims.Items[0] == image->Highlight && engine.Anims.Items[1] == image->Image
		&& engine.Anims.Items[2] == image->Disabled);
	Check("image item: only the normal picture shown", image->Image->Visible && !image->Highlight->Visible
		&& !image->Disabled->Visible);
	Check("image item: in", item->Contains(Point2D{139, 84}) && item->Contains(Point2D{40, 60}));
	Check("image item: out", !item->Contains(Point2D{140, 70}) && !item->Contains(Point2D{50, 85}));

	events.clear();
	item->Set_Selected(true);
	Check("selected: the highlight shown", !image->Image->Visible && image->Highlight->Visible
		&& !image->Disabled->Visible);
	Check("selected: redrawn on the hidden surface", !events.empty() && events.front() == "fill hidden 0"
		&& !MSEngine::RedrawPending);
	item->Set_Enabled(false);
	Check("disabled: the disabled picture shown", !image->Image->Visible && !image->Highlight->Visible
		&& image->Disabled->Visible);
	Check("disabled: nothing is in", !item->Contains(Point2D{50, 70}));
	item->Set_Selected(false);
	Check("disabled, unselected: still the disabled picture", !image->Image->Visible && !image->Highlight->Visible
		&& image->Disabled->Visible);
	item->Set_Enabled(true);
	Check("enabled again: the normal picture", image->Image->Visible && !image->Highlight->Visible
		&& !image->Disabled->Visible);

	// No movie file: Activate plays nothing and makes nothing.
	item->Activate(&engine);
	Check("activate: no movie", engine.Anims.Count == 3);
	delete item; // the pictures stay the engine's
	Check("deleted: the pictures stay", engine.Anims.Count == 3);

	// With a sound: made from "HighlightSound" and the name (with a
	// device: the key's text, the name's volume), played when selected (an
	// empty function), destroyed with the item; the empty names make no
	// picture.
	CallBackProbe::ClockProbe device([] {});
	auto * const sounding = new GraphicMenuImageItem(2, &engine, Point2D{0, 0}, RectangleStruct{0, 0, 1, 1},
		Wstring(""), Wstring(""), Wstring(""), Wstring("MenuClick,10"), Wstring(""));
	Check("sound: made from the key and the name", sounding->HighlightSound != nullptr
		&& sounding->HighlightSound->Name == "HighlightSound" && sounding->HighlightSound->Volume == 25);
	Check("sound: no picture for an empty name", sounding->Image == nullptr && sounding->Highlight == nullptr
		&& sounding->Disabled == nullptr && engine.Anims.Count == 3);
	MenuSound * const sound = sounding->HighlightSound;
	sounding->Set_Selected(true);
	sounding->Set_Selected(false);
	sounding->Set_Enabled(false);
	Check("sound: the sound unchanged by the play", sounding->HighlightSound == sound && sound->Volume == 25);
	GraphicMenuItem * const base = sounding;
	delete base;
}

void TestKeys()
{
	Check("key: ctrl-a", Key_From_Text(Wstring("ctrl-a")) == 0x241);
	Check("key: Shift-B lowered", Key_From_Text(Wstring("Shift-B")) == 0x142);
	Check("key: ctrl-alt-shift-z", Key_From_Text(Wstring("ctrl-alt-shift-z")) == (0x700 | 0x5A));
	Check("key: alt before ctrl is not read", Key_From_Text(Wstring("alt-ctrl-x")) == 0);
	Check("key: esc", Key_From_Text(Wstring("esc")) == 0x1B);
	Check("key: ctrl-backspace", Key_From_Text(Wstring("ctrl-backspace")) == 0x208);
	Check("key: a digit less 0x20", Key_From_Text(Wstring("1")) == 0x11);
	Check("key: a space is worth 0", Key_From_Text(Wstring("ctrl- ")) == 0);
	Check("key: modifiers alone give 0", Key_From_Text(Wstring("shift-")) == 0);
	Check("key: an unknown name", Key_From_Text(Wstring("tab")) == 0);
	Check("key: empty", Key_From_Text(Wstring("")) == 0);

	// The first token is cut at ',' only, the rest at ',' or ';'.
	GraphicMenuItem * const item = new GraphicMenuShortcutItem(5, Wstring("a;b,c;ctrl-q,zz,esc"));
	auto * const shortcut = static_cast<GraphicMenuShortcutItem *>(item);
	Check("shortcut: the keys read", shortcut->Keys.Count == 3 && shortcut->Keys.Items[0] == 0x43
		&& shortcut->Keys.Items[1] == 0x251 && shortcut->Keys.Items[2] == 0x1B);
	Check("shortcut: own storage, a growth of 10", shortcut->Keys.IsAllocated && shortcut->Keys.CapacityIncrement == 10);
	Check("shortcut: a key it has", item->Handles_Key(0x251) && item->Handles_Key(0x1B));
	Check("shortcut: a key it has not", !item->Handles_Key(0x41));
	Check("shortcut: no point", !item->Contains(Point2D{0, 0}));
	item->Enabled = false;
	Check("shortcut: disabled, no key", !item->Handles_Key(0x251));
	delete item;

	GraphicMenuShortcutItem none(6, Wstring(""));
	Check("shortcut: no text, no keys", none.Keys.Count == 0 && none.Keys.Items == nullptr && !none.Handles_Key(0));
}

void TestMenu(MenuSurface & hidden, MenuSurface & background, MenuSurface & screen)
{
	(void)hidden;
	(void)background;
	(void)screen;
	auto * const menu = new GraphicMenu;
	Check("menu: names", menu->BackgroundName == "Title.PCX" && menu->ThemeName == "Intro");
	Check("menu: no background, no items", menu->Background == nullptr && menu->Items.Count == 0
		&& menu->Items.Items == nullptr && menu->Items.CapacityIncrement == 10 && menu->Items.IsInitialized);
	Check("menu: an empty engine", menu->Engine.Anims.Count == 0);

	auto * const first = new ProbeItem(3, "a");
	auto * const second = new ProbeItem(4, "b");
	auto * const third = new ProbeItem(3, "c");
	menu->Items.AddItem(first);
	menu->Items.AddItem(second);
	menu->Items.AddItem(third);
	events.clear();
	menu->Enable_Item(3, false);
	menu->Enable_Item(3, false);
	Check("enable: the items of that ID, once", events == Log{"a enabled 0", "c enabled 0"} && !first->Enabled
		&& second->Enabled && !third->Enabled);

	// The background: added when there is none; otherwise Replace with the
	// old one first, which adds it again and keeps the new one out.
	auto * const old = new ProbeAnim("old");
	menu->Set_Background(old);
	Check("background: added", menu->Background == old && menu->Engine.Anims.Count == 1
		&& menu->Engine.Anims.Items[0] == old);
	auto * const fresh = new ProbeAnim("new");
	events.clear();
	menu->Set_Background(fresh);
	Check("background: the old one in twice, the new one stored but not added", menu->Background == fresh
		&& menu->Engine.Anims.Count == 2 && menu->Engine.Anims.Items[0] == old && menu->Engine.Anims.Items[1] == old
		&& events.empty());
	menu->Engine.Anims.Items[1] = fresh; // each deleted once by the engine below

	menu->Items.AddItem(nullptr); // skipped by the destructor
	events.clear();
	delete menu;
	Check("deleted: items, surfaces, then the engine's animations", events == Log{"delete a", "delete b", "delete c",
		"fill background 0", "fill hidden 0", "whole screen <- hidden 01", "anim gone old", "anim gone new"});
}

void TestCursors()
{
	DynamicVectorClass<GraphicMenuItem *> items;
	GraphicMenuItem one(1);
	items.AddItem(&one);
	items.AddItem(&one);
	MenuItemCursor * const cursor = new MenuItemCursor(&items, 1);
	Check("item cursor: 1 of 2 valid", cursor->IsValid());
	cursor->Next();
	Check("item cursor: 2 of 2 not", cursor->Index == 2 && !cursor->IsValid());
	cursor->Previous();
	cursor->Previous();
	Check("item cursor: back to 0", cursor->Index == 0 && cursor->IsValid());
	cursor->Previous();
	Check("item cursor: below 0 is a huge index", cursor->Index == 0xFFFFFFFFu && !cursor->IsValid());
	items.Count = -1;
	Check("item cursor: a negative count is huge", cursor->Index == 0xFFFFFFFFu && !cursor->IsValid());
	cursor->Index = 5;
	Check("item cursor: under a negative count", cursor->IsValid());
	items.Count = 2;
	delete cursor;

	DynamicVectorClass<unsigned> keys;
	keys.AddItem(1);
	MenuKeyCursor * const keyCursor = new MenuKeyCursor(&keys, 0);
	Check("key cursor: 0 of 1", keyCursor->IsValid());
	keyCursor->Next();
	Check("key cursor: 1 of 1 not", keyCursor->Index == 1 && !keyCursor->IsValid());
	keyCursor->Previous();
	Check("key cursor: back", keyCursor->Index == 0 && keyCursor->IsValid());
	delete keyCursor;
}

} // namespace

int main()
{
	MenuSurface hidden("hidden", 640, 480);
	MenuSurface background("background", 640, 480);
	MenuSurface screen("screen", 640, 480);
	Surface * const savedAlternate = DSurface::Alternate;
	Surface * const savedHidden = DSurface::Hidden;
	Surface * const savedPrimary = DSurface::Primary;
	DSurface::Alternate = &background;
	DSurface::Hidden = &hidden;
	DSurface::Primary = &screen;

	TestBaseItem();
	{
		MSEngine engine;
		TestAnimItem(engine);
		TestImageItem(engine, hidden);
	}
	TestKeys();
	TestMenu(hidden, background, screen);
	TestCursors();

	DSurface::Alternate = savedAlternate;
	DSurface::Hidden = savedHidden;
	DSurface::Primary = savedPrimary;

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
