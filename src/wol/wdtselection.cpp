// The World Domination Tour's selection screen (wol/wdt.h,
// WorldDominationTour::Selection), wave 24w: the screen of a campaign's
// map, the turns replayed since the player last looked, the announcer and
// the pick of a territory. WDTSel.cpp in the executable's strings.

#include "wol/wdt.h"

#include <new>

#include "audio/voxclass.h"
#include "convert/convertclass.h"
#include "bitfont/bitfont.h"
#include "drawing/drawing.h"
#include "file/ccfileclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ini/iniclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "shell/mapselect.h"
#include "shell/msanim.h"
#include "shell/msfont.h"
#include "text/stringtable.h"
#include "theme/themeclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/wwmouseclass.h"
#include "wol/wdtvoices.h"

using WorldDominationTour::Campaign;
using WorldDominationTour::CampaignProperties;
using WorldDominationTour::Conflict;
using WorldDominationTour::History;
using WorldDominationTour::Selection;
using WorldDominationTour::SelectionLayout;
using WorldDominationTour::State;
using WorldDominationTour::Territory;

// The vector constructors the screen's vectors start from (the template's
// body, runtime/vectorclass.h): its sounds (0x76C290) and Show_State's two
// lists of animations (in line there as DynamicVectorClass's).
// gamemd 0x76F1C0 VectorClass<MSAnim *>::VectorClass(int, MSAnim * *)
template VectorClass<MSAnim *>::VectorClass(int, MSAnim **);
// gamemd 0x76F210 VectorClass<MSSfxEntry *>::VectorClass(int, MSSfxEntry * *)
template VectorClass<MSSfxEntry *>::VectorClass(int, MSSfxEntry **);

namespace
{

char const SourceFile[] = "D:\\ra2mdpost\\WDTSel.cpp"; // 0x848DE4

// The string table's text of `label` (StringTable::LoadString 0x734E60,
// WDTSel.cpp `line`) as a wide string (0x7B66D0).
WideWstring Text(char const * label, int line)
{
	return WideWstring(StringTable::LoadString(label, nullptr, SourceFile, line));
}

CampaignProperties * Properties_Of(Campaign const * campaign)
{
	return static_cast<CampaignProperties *>(campaign->Properties.Pointer); // +0x0C
}

History * History_Of(Campaign const * campaign)
{
	return static_cast<History *>(campaign->Past.Pointer); // +0x14
}

State * State_Of(rc_ptr<State> const & state)
{
	return static_cast<State *>(state.Pointer);
}

Territory * Territory_Of(RefCountPtr const & territory)
{
	return static_cast<Territory *>(territory.Pointer);
}

// AddItem in line (grown by CapacityIncrement through SetCapacity, slot 2,
// when full; not added when the vector cannot take it).
template<class P>
void Add_Item(DynamicVectorClass<P> & vector, P item)
{
	if (vector.Count < vector.Capacity
		|| ((vector.IsAllocated || vector.Capacity == 0) && vector.CapacityIncrement > 0
			&& vector.SetCapacity(vector.Capacity + vector.CapacityIncrement, nullptr))) {
		vector.Items[vector.Count++] = item;
	}
}

} // namespace

// Not a game function (wol/wdt.h).
Selection::Selection() : Announcer(0)
{
}

Campaign * Selection::Tour() const
{
	return static_cast<Campaign *>(CampaignRef.Pointer); // +0x4C
}

SelectionLayout * Selection::Layout() const
{
	return static_cast<SelectionLayout *>(MapPointer.Pointer); // +0x45C; 0x76F080
}

// gamemd 0x76C290 WorldDominationTour::Selection::Selection(rc_ptr<WorldDominationTour::Campaign> const &, int) (?)
Selection::Selection(rc_ptr<Campaign> const & campaign, int entry)
	: CampaignRef(campaign.Pointer), Announcer(static_cast<Campaign *>(campaign.Pointer)->unknown_44)
{
	// MSEngine's part (0x5D1AA0); CampaignRef (0x65D430, 0x7F6F24, 0x65D480)
	// and Chosen (0x7F6F34) made; the announcer (0x770270) of the side
	// (+0x44); Skip, LastMouse and HoverState from their initializers.
	Turn = Properties_Of(Tour())->Current_Turn(); // 0x76BFE0, +0x450
	SelectionLayout::Make(&MapPointer, Properties_Of(Tour())->Is_Europe(), entry, Tour()->unknown_44); // 0x76BFC0, 0x767FB0
	// Hovered -1, Shown empty (0x7F71C4), the target art and texts null,
	// TargetDividingFrame 0x20: their initializers.
	Font = new MSFont(false); // 0x7C8E17, 0x20 bytes; 0x5D2E00 (null when it fails)
	State::Make(&ShownState); // 0x76F500
	Theme = Wstring(nullptr); // 0x7B4630 of null: ""
	// Sounds: VectorClass<MSSfxEntry *>(0, 0) (0x76F210), the vtable
	// 0x7EEA54, CapacityIncrement 10, Count 0: the member's constructor.
	// The vtable 0x7F72B4.
	unsigned const color = OwnerDraw::PrimaryTextColor; // 0xAC18A4
	// The packing in line (Drawing's shifts 0x8A0DD0 .. 0x8A0DE4).
	unsigned const packed = Drawing::RGB_To_Int(static_cast<int>(color & 0xFF), static_cast<int>((color >> 8) & 0xFF),
		static_cast<int>((color >> 16) & 0xFF));
	OldColor = BitFont::Instance->SetColor(static_cast<unsigned short>(packed)) & 0xFFFF; // 0x89C4D0; 0x433C70; +0x4AC
	Add(Announcer.Make_Anim()); // 0x771800, 0x5D1C20
	CCFileClass file("WDTMAPMD.INI"); // 0x848E18; 0x4739F0
	INIClass ini;                     // 0x52ACE0 and the fields in line
	ini.Load(file, false);            // 0x525A10
	{
		Wstring section("VoiceOvers"); // 0x848E0C
		Load_Voices(ini, section);     // 0x76C970
	}
	{
		Wstring section("SOUNDS"); // 0x848E04
		Load_Sounds(ini, section); // 0x76CA60
	}
	Wstring layout; // 0x7B4620
	{
		Wstring none("");          // 0x889F64
		Wstring section("LAYOUTS"); // 0x848DFC
		Wstring key;
		key.FromInteger(Properties_Of(Tour())->Is_Available() ? 1 : 0); // 0x76BFB0 (EAX 1); 0x7B6290
		ini.ReadString(section, key, none, layout); // 0x528C00
	}
	Load_Layout(ini, layout); // 0x76CBF0
	Layout()->Load(ini, this, Tour()->Is_Out_Of_Date(entry) ? 1 : 0); // 0x764FC0, 0x7681E0
	WideWstring const title = Text("GUI:PlayWDT", 0x9D); // 0x848DD8
	// operator new (0x34 bytes) and 0x5CD330; the executable calls SetKeep
	// on null when it fails. Modelling: operator new throws.
	auto * const titleText = new MSBitPrintAnim(title, Layout()->TitleBox, true); // +0x9C
	titleText->SetKeep(true); // 0x5CD3C0
	Add(titleText);
	WideWstring const back = Text("TXT_BACK", 0xA4); // 0x848DCC
	auto * const backText = new MSBitPrintAnim(back, Layout()->BackTextBox, true); // +0xAC
	backText->SetKeep(true);
	Add(backText);
	Show(); // 0x76EEB0
} // the texts, `layout`, the INI (0x5256F0) and the file destroyed

// gamemd 0x76C6E0 WorldDominationTour::Selection::~Selection() (?)
// gamemd 0x76EFE0 WorldDominationTour::Selection::~Selection() (deleting) (?)
Selection::~Selection()
{
	// The vtable 0x7F72B4 stored.
	WWMouseClass::Instance->HideCursor(); // 0x887640 slot 3
	ThemeClass::Instance.Queue(-3);       // 0xA83D10; 0x720B20
	DSurface::Alternate->Fill(0);         // 0x887310 slot 6
	DSurface::Hidden->Fill(0);            // 0x88730C slot 6
	while (WWMouseClass::Instance->GetRefCount() < 0) { // slot 10
		WWMouseClass::Instance->ShowCursor();           // slot 4
	}
	Shown.Assign(nullptr); // +0x464; 0x65D480
	// Twice (quirk kept: the first walk takes every label).
	for (int pass = 0; pass < 2; ++pass) {
		TerritoryCursor cursor(&Layout()->Territories, 0); // +0x45C, +0x2C; 0x76F0C0
		while (cursor.IsValid()) { // slot 1
			MSShapeAnim * const label = Territory_Of(cursor.Vector->Items[cursor.Index])->Take_Label(); // 0x76F070, 0x76FF30
			if (label != nullptr) {
				Remove(label); // 0x5D1D80
			}
			cursor.Next(); // slot 2
		}
	}
	SfxCursor sounds(&Sounds, 0); // vtable 0x7F72C4, in line
	while (sounds.IsValid()) {
		MSSfxEntry * const sound = sounds.Vector->Items[sounds.Index];
		if (sound != nullptr) {
			delete sound; // 0x5D0580, 0x7C8B3D
		}
		sounds.Next();
	}
	delete TargetPalette; // +0x46C, slot 0 with 1, when not null
	delete ZoomingTarget; // +0x470: its name (0x7B46F0), 0x7C8B3D
	delete Target;        // +0x474
	delete Font;          // +0x484, slot 0 with 1
	BitFont::Instance->SetColor(static_cast<unsigned short>(OldColor)); // 0x433C70
	// Then Sounds (0x7EEAF4, 0x5D1550), Theme, ShownState (0x7F6F2C), Shown
	// (0x7F71C4), the map (0x7F712C), the announcer (0x770430), Chosen
	// (0x7F6F34), CampaignRef (0x7F6F24) and MSEngine's part (0x5D1B30), as
	// the members go.
}

// gamemd 0x76C970 WorldDominationTour::Selection::Load_Voices(INIClass &, Wstring &) (?)
void Selection::Load_Voices(INIClass & ini, Wstring & section)
{
	Announcer.Load(ini, section); // 0x770550
	{
		Wstring key("WinningThreshold"); // 0x848EB8
		WinningThreshold = ini.ReadInteger(section, key, WinningThreshold); // 0x5278F0, +0x434
	}
	{
		Wstring key("MegaWinningThreshold"); // 0x848EA0
		MegaWinningThreshold = ini.ReadInteger(section, key, MegaWinningThreshold); // +0x43C
	}
	{
		Wstring key("LosingThreshold"); // 0x848E90
		LosingThreshold = ini.ReadInteger(section, key, LosingThreshold); // +0x438
	}
	{
		Wstring key("MegaLosingThreshold"); // 0x848E7C
		MegaLosingThreshold = ini.ReadInteger(section, key, MegaLosingThreshold); // +0x440
	}
}

// gamemd 0x76CA60 WorldDominationTour::Selection::Load_Sounds(INIClass &, Wstring &) (?)
void Selection::Load_Sounds(INIClass & ini, Wstring & section)
{
	Wstring value; // 0x7B4620
	int const count = ini.GetKeyCount(section);
	for (int i = 0; i < count; ++i) {
		Wstring key = ini.GetKeyName(section, i); // 0x526D90
		if (key != nullptr) { // 0x7B47F0
			Wstring none(nullptr); // 0x7B4630 of null: ""
			int const length = ini.ReadString(section, key, none, value); // 0x528C00
			if (length > 0) {
				if (key == "Theme") { // 0x824194; 0x7B4710
					Theme = value; // 0x7B4940
					break;
				}
				// operator new (0x10 bytes), 0x5D0470. Modelling: operator
				// new throws (the executable reads the name of a null one).
				auto * const sound = new MSSfxEntry(key, value);
				if (sound->Name == nullptr) { // 0x7B4710
					delete sound; // 0x7B46F0 (thunk), 0x7C8B3D
				} else {
					Add_Item(Sounds, sound); // in line; slot 2
				}
			}
		}
	}
}

// gamemd 0x76CBF0 WorldDominationTour::Selection::Load_Layout(INIClass &, Wstring &) (?)
void Selection::Load_Layout(INIClass & ini, Wstring & section)
{
	Wstring value;                                          // 0x7B4620
	Wstring const prefix(WOL::WDT_Side_Code(Tour()->unknown_44)); // 0x7AF2A0, 0x7B4690
	auto const read = [&](char const * name) {
		Wstring key = prefix + name; // 0x7B4DA0
		Wstring none(nullptr);       // ""
		return ini.ReadString(section, key, none, value); // 0x528C00
	};
	if (read("ZoomingTarget") > 0) { // 0x848EF0
		ZoomingTarget = new MSAnimEntry(value); // 0x10 bytes; 0x5D0380
	}
	read("TargetPalette"); // 0x848EE0
	TargetPalette = MSFont::Load_Palette(value); // 0x5CB590
	read("Target");
	Target = new MSAnimEntry(value);
	Wstring key = prefix + "TargetDividingFrame"; // 0x848ECC
	TargetDividingFrame = ini.ReadInteger(section, key, 0x20); // 0x5278F0
}

// gamemd 0x76CDA0 WorldDominationTour::Selection::Select() (?)
rc_ptr<Territory> Selection::Select()
{
	Set_Name(Properties_Of(Tour())->LongDescription, 0); // 0x76F020, +0x14; 0x76EA20
	Set_Hint(Text("WDT:TerritorySelectToolTip", 0x4CE)); // 0x848F24; 0x76EAF0
	bool done = false;
	bool chosen = false;
	InputManagerClass::Instance->DoSomething(); // 0x87F770; 0x54F720
	do {
		WOL::Pump(); // 0x77F900
		Pause_While_Unfocused(); // 0x5D2530
		Point2D point;
		point.Y = WWMouseClass::Instance->GetY(); // slot 12
		point.X = WWMouseClass::Instance->GetX(); // slot 11
		if (InputManagerClass::Instance->Check() != 0) { // 0x54F000
			unsigned const key = InputManagerClass::Instance->Get() & 0xFFFFu; // 0x54F050
			if (key == 1) {
				Click(&point, &chosen); // 0x76D180
			} else if (key == 0x801) {
				Layout()->Set_Pressed(this, false); // 0x7693A0
				if (Layout()->Is_Over_Back_Button(&point)) { // 0x769440
					Play_Sound(Wstring("Canceled")); // 0x848F18; 0x76EBE0's body in line
					done = true;
				}
			}
		} else if (point.X != LastMouse.X || point.Y != LastMouse.Y) { // +0x448, +0x44C
			LastMouse = point;
			int const place = Layout()->Is_Over_Back_Button(&point) ? 2 : 1;
			int const was = HoverState; // +0x454
			if (was != place) {
				if (was == 1) {
					Play_Sound(Wstring("MapLeave")); // 0x848F0C; 0x76EBE0
					Hovered = -1; // +0x460
					rc_ptr<Territory> const none; // 0x76A7C0
					Show_Territory(none);
				} else if (was == 2) {
					if (Layout()->Hover) { // +0x68
						Layout()->Set_Hover(this, false); // 0x7693F0
						Set_Hint(Text("WDT:TerritorySelectToolTip", 0x394));
					}
				}
			}
			if (place == 1) {
				if (HoverState != 1) {
					Play_Sound(Wstring("MapEnter")); // 0x848F00
				}
				int const index = Layout()->Territory_At(&point); // 0x769330
				if (index != Hovered) {
					Hovered = index;
					rc_ptr<Territory> found;
					Layout()->Find_Territory(&found, index); // 0x76F000
					Show_Territory(found); // 0x76DAD0
				} // 0x76F060
			} else if (HoverState != 2) {
				Hover_Back(); // 0x76E180
			}
			HoverState = place;
		}
		Run(1); // 0x5D2410
	} while (!done && !chosen);
	if (chosen) {
		return rc_ptr<Territory>(Shown); // 0x76F030 of +0x464
	}
	return rc_ptr<Territory>(); // an empty pointer (0x65D430, 0x7F71C4) copied (0x76F030)
}

// gamemd 0x76D180 WorldDominationTour::Selection::Click(Point2D const *, bool *) (?)
void Selection::Click(Point2D const * point, bool * chosen)
{
	if (Layout()->Is_Over_Back_Button(point)) { // 0x769440: the place 2
		Layout()->Set_Pressed(this, true); // 0x7693A0
		if (!Layout()->Hover) { // +0x68
			Layout()->Set_Hover(this, true); // 0x7693F0
			Play_Sound(Wstring("MouseCancel")); // 0x848F6C; 0x76EBE0
			Set_Hint(Text("WOL:WDTTerritoryBack", 0x37E)); // 0x848F54
		}
		return;
	}
	Layout()->Set_Pressed(this, false);
	int const index = Layout()->Territory_At(point); // 0x76F080, 0x769330
	if (index != Hovered) { // +0x460
		Hovered = index;
		rc_ptr<Territory> found;
		Layout()->Find_Territory(&found, index); // 0x76F000
		Show_Territory(found);
	}
	rc_ptr<Territory> found;
	Layout()->Find_Territory(&found, Hovered);
	rc_ptr<Territory> const copy(found); // 0x76F030; `found` destroyed after (0x76F060)
	bool const picked = Show_Territory(copy); // 0x76DAD0
	*chosen = picked;
	if (picked) {
		Play_Sound(Wstring("ConflictSelected")); // 0x848F40; 0x76EBE0's body in line
	}
}

// gamemd 0x76D3A0 WorldDominationTour::Selection::Click_Territory(Point2D const *) (?)
bool Selection::Click_Territory(Point2D const * point)
{
	int const index = Layout()->Territory_At(point); // +0x45C; 0x769330
	if (index != Hovered) { // +0x460
		Hovered = index;
		rc_ptr<Territory> found;
		Layout()->Find_Territory(&found, index); // 0x76F000
		Show_Territory(found); // 0x76DAD0
	} // 0x76F060
	rc_ptr<Territory> found;
	Territory::Find(&found, Layout()->Territories, Hovered); // 0x76FF40 over +0x2C
	rc_ptr<Territory> const copy(found); // 0x65D430, 0x7F71C4, 0x65D480; `found` released (0x65D460)
	return Show_Territory(copy);
}

// gamemd 0x76D470 WorldDominationTour::Selection::Hover_Territory(Point2D const *) (?)
void Selection::Hover_Territory(Point2D const * point)
{
	int const index = Layout()->Territory_At(point); // 0x769330
	if (index != Hovered) {
		Hovered = index;
		rc_ptr<Territory> found;
		Territory::Find(&found, Layout()->Territories, index); // 0x76FF40
		Show_Territory(found); // 0x76DAD0
	} // 0x7F71C4, 0x65D460
}

// gamemd 0x76DED0 WorldDominationTour::Selection::Remove_Labels() (?)
// gamemd 0x76DF50 WorldDominationTour::Selection::Remove_Labels() (?)
void Selection::Remove_Labels()
{
	TerritoryCursor cursor(&Layout()->Territories, 0); // vtable 0x7F72D8; +0x45C, +0x2C
	while (cursor.IsValid()) { // 0x7F72DC
		MSShapeAnim * const label = Territory_Of(cursor.Vector->Items[cursor.Index])->Take_Label(); // 0x76FF30
		if (label != nullptr) {
			Remove(label); // 0x5D1D80
		}
		cursor.Next(); // slot 2
	}
}

// gamemd 0x76DFD0 WorldDominationTour::Selection::Enter_Map() (?)
void Selection::Enter_Map()
{
	Play_Sound(Wstring("MapEnter")); // 0x848F00; 0x76EBE0's body in line
}

// gamemd 0x76E090 WorldDominationTour::Selection::Leave_Map() (?)
void Selection::Leave_Map()
{
	Play_Sound(Wstring("MapLeave")); // 0x848F0C; 0x76EBE0's body in line
	Hovered = -1; // +0x460
	rc_ptr<Territory> const none; // 0x65D430, 0x7F71C4
	Show_Territory(none); // 0x76DAD0
}

// gamemd 0x76E290 WorldDominationTour::Selection::Leave_Back() (?)
void Selection::Leave_Back()
{
	if (Layout()->Hover) { // +0x68
		Layout()->Set_Hover(this, false); // 0x7693F0
		Set_Hint(Text("WDT:TerritorySelectToolTip", 0x394)); // 0x848F24; 0x76EAF0
	}
}

// gamemd 0x76EC80 WorldDominationTour::Selection::Show_Prompt() (?)
void Selection::Show_Prompt()
{
	Set_Name(Properties_Of(Tour())->LongDescription, 0); // +0x4C, +0x0C, +0x14; 0x76EA20
	Set_Hint(Text("WDT:TerritorySelectToolTip", 0x4CE)); // 0x76EAF0
}

// gamemd 0x76EF80 WorldDominationTour::Selection::Clear_Screens() (?)
void Selection::Clear_Screens()
{
	WWMouseClass::Instance->HideCursor(); // 0x887640 slot 3
	ThemeClass::Instance.Queue(-3);       // 0xA83D10; 0x720B20
	DSurface::Alternate->Fill(0);         // 0x887310 slot 6
	DSurface::Hidden->Fill(0);            // 0x88730C slot 6
	while (WWMouseClass::Instance->GetRefCount() < 0) { // slot 10
		WWMouseClass::Instance->ShowCursor();           // slot 4
	}
}

// gamemd 0x76D4D0 WorldDominationTour::Selection::Show_State(rc_ptr<WorldDominationTour::State> const &, bool, bool) (?)
void Selection::Show_State(rc_ptr<State> const & state, bool targets, bool unused)
{
	{
		TerritoryCursor cursor(&Layout()->Territories, 0); // 0x76F080, +0x2C; 0x76F0C0
		while (cursor.IsValid()) {
			MSShapeAnim * const label = Territory_Of(cursor.Vector->Items[cursor.Index])->Take_Label(); // 0x76F070, 0x76FF30
			if (label != nullptr) {
				Remove(label); // 0x5D1D80
			}
			cursor.Next();
		}
	}
	// The two lists (VectorClass<MSAnim *>(0, 0), 0x76F1C0; then the
	// vtable 0x7EEC04, CapacityIncrement 10, Count 0).
	DynamicVectorClass<MSAnim *> zooms;
	DynamicVectorClass<MSAnim *> labels;
	TerritoryCursor cursor(&Layout()->Territories, 0);
	while (cursor.IsValid()) {
		Territory * const territory = Territory_Of(cursor.Vector->Items[cursor.Index]);
		unsigned const index = static_cast<unsigned>(territory->Index); // +0x08
		int const before = State_Of(ShownState)->Owner(index); // +0x48C; 0x76F600
		int const after = State_Of(state)->Owner(index);
		if (after != before) {
			Poll_Skip(); // in line
			territory->Show_Owner(after, this, !Skip || unused ? 1 : 0); // 0x76FD40
		}
		if (targets && after == 1) {
			int const x = Layout()->Origin.X + territory->Target.X; // +0x44, +0x10
			int const y = territory->Target.Y + Layout()->Origin.Y; // +0x14, +0x48
			if (ZoomingTarget != nullptr) { // +0x470
				CCFileClass file(ZoomingTarget->Name); // 0x473A30
				if (file.Exists(false)) { // 0x473C50
					// operator new (0x48 bytes), 0x5CBD20; the executable adds
					// null when it fails. Modelling: operator new throws.
					MSAnim * const zoom = new MSFadeAnim(ZoomingTarget->Name, x, y, TargetPalette, 3, 0x200, &Anims);
					Add_Item(zooms, zoom); // in line; 0x5D2960
				}
			} // the file destroyed (0x43AE50, 0x431B80)
			CCFileClass file(Target->Name); // +0x474
			if (file.Exists(false)) {
				// operator new (0x40 bytes), 0x5CB6D0; the executable calls
				// the frame setters on null when it fails. Modelling:
				// operator new throws.
				auto * const label = new MSShapeAnim(Target->Name, x, y, TargetPalette, 5, true, 0x200);
				label->SetLastFrame(static_cast<unsigned>(TargetDividingFrame - 1)); // 0x5CB860
				label->SetFirstFrame(0); // 0x5CB840
				label->SetFrame(0);      // 0x5CB790
				territory->Set_Label(label); // 0x76FF20
				Add_Item(labels, static_cast<MSAnim *>(label));
			} // 0x43AE50, 0x535A60
		}
		cursor.Next();
	}
	AnimCursor zoom(&zooms, 0);   // vtable 0x7F72EC, in line
	AnimCursor label(&labels, 0);
	while (label.IsValid()) { // 0x7F72F0
		Poll_Skip(); // in line
		if (zoom.IsValid()) {
			MSAnim * const anim = zoom.Vector->Items[zoom.Index];
			if (Skip) {
				if (anim != nullptr) {
					delete anim; // slot 0 with 1
				}
			} else {
				Play_Sound(Wstring("TargetZoom")); // 0x849058; 0x76EBE0's body in line
				Add(anim);              // 0x5D1C20
				Wait_For(anim, 300000); // 0x5D1DF0
			}
			zoom.Next();
		}
		Add(label.Vector->Items[label.Index]);
		label.Next();
	}
	ShownState.Assign(state.Pointer); // +0x488; 0x65D480
} // the cursors and the lists (their blocks freed when owned, 0x7C8B3D)

// gamemd 0x76DAD0 WorldDominationTour::Selection::Show_Territory(rc_ptr<WorldDominationTour::Territory> const &) (?)
bool Selection::Show_Territory(rc_ptr<Territory> const & territory)
{
	bool result = Chosen.Pointer != nullptr; // +0x54
	if (territory.Pointer == Shown.Pointer) { // +0x468
		return result;
	}
	if (Shown.Pointer != nullptr) {
		if (Chosen.Pointer != nullptr) {
			Chosen.Assign(nullptr);
		}
		Territory_Of(Shown)->Show_Highlight(false, this); // 0x76FEB0
		MSShapeAnim * const label = Territory_Of(Shown)->Label; // +0x2C
		if (label != nullptr) {
			label->SetLastFrame(static_cast<unsigned>(TargetDividingFrame - 1)); // +0x478; 0x5CB860
			label->SetFirstFrame(0);
			label->SetFrame(0);
		}
	}
	Shown.Assign(territory.Pointer); // 0x65D480
	if (Shown.Pointer == nullptr) {
		Set_Name(Properties_Of(Tour())->LongDescription, 0); // 0x76F020, +0x14
		Set_Hint(Text("WDT:TerritorySelectToolTip", 0x4CE));
		Announcer.Say(1, false, 30); // 0x7714B0
		return result;
	}
	result = false;
	WideWstring options; // 0x7B66C0
	WideWstring shown;   // its copy (both 0x7B66C0)
	Territory * const current = Territory_Of(Shown);
	int const owner = State_Of(ShownState)->Owner(static_cast<unsigned>(current->Index)); // 0x76F600
	int const outcome = owner == 1 || owner == 0 ? 2 : (Tour()->unknown_44 != owner ? 1 : 0);
	Announcer.Say(3, outcome, false, false, 30); // 0x7712C0
	switch (owner) {
	case 1:
		Set_Hint(Text("WDT:TerritorySelDispToolTip", 0x2B5)); // 0x84908C
		break;
	case 2:
		Set_Hint(Text("WDT:AlliedHeldTooltip", 0x2AD)); // 0x8490A8
		break;
	case 3:
		Set_Hint(Text("WDT:SovietHeldTooltip", 0x2B1)); // 0x8490C0
		break;
	default:
		Set_Hint(Text("WDT:TerritorySelectToolTip", 0x2B9));
		break;
	}
	current->Show_Highlight(true, this);
	if (Properties_Of(Tour())->Current_Turn() == Turn) { // 0x76BFE0, +0x450
		// The campaign's conflicts walked in line (vtable 0x7F6F9C).
		ConflictCursor conflicts(&Tour()->Conflicts, 0); // +0x18
		while (conflicts.IsValid()) { // 0x7F6FA0
			RefCounted * const item = conflicts.Vector->Items[conflicts.Index].Pointer;
			if constexpr (Fixes::Enabled) {
				// FIX WDTSelectEmptyConflict: the executable reads an empty
				// conflict's key through null; this skips the conflict.
				if (item == nullptr) {
					conflicts.Next();
					continue;
				}
			}
			if (static_cast<Conflict *>(item)->Key() == current->Index) { // 0x766060
				break;
			}
			conflicts.Next(); // slot 2
		}
		if (conflicts.IsValid()) {
			result = true;
			auto * const conflict = static_cast<Conflict *>(conflicts.Vector->Items[conflicts.Index].Pointer);
			Chosen.Assign(conflict); // +0x50
			options = conflict->Options_Text(); // 0x7665D0, 0x7B68E0
			shown = options;
			MSShapeAnim * const label = Territory_Of(territory)->Label;
			if (label != nullptr) {
				label->SetLastFrame(0xFFFFFFFFu); // -1
				label->SetFirstFrame(static_cast<unsigned>(TargetDividingFrame));
				label->SetFrame(TargetDividingFrame);
			}
		}
	}
	WideWstring name = (StringTable::LoadString("WDT:TerritoryPrefix", nullptr, SourceFile, 0x2D7) // 0x849064
		+ current->unknown_0C) // 0x7B8090
		+ StringTable::LoadString("WDT:TerritorySuffix", nullptr, SourceFile, 0x2D7); // 0x849078; 0x7B6BE0
	if (shown.Length() != 0) { // 0x7B71B0
		name += options; // 0x7B6B60
	}
	Set_Name(name, 0);
	return result;
}

// gamemd 0x76E180 WorldDominationTour::Selection::Hover_Back() (?)
void Selection::Hover_Back()
{
	if (Layout()->Hover) { // +0x45C, +0x68
		return;
	}
	Layout()->Set_Hover(this, true); // 0x7693F0
	Play_Sound(Wstring("MouseCancel")); // 0x848F6C; 0x76EBE0's body in line
	Set_Hint(Text("WOL:WDTTerritoryBack", 0x37E));
}

// gamemd 0x76E2F0 WorldDominationTour::Selection::Show_Turn(int) (?)
void Selection::Show_Turn(int entry)
{
	Set_Name(WideWstring(nullptr), 0); // 0x7B66D0 of null: u""
	int const turn = Properties_Of(Tour())->Current_Turn(); // 0x76BFE0
	bool nothing = true;
	int day = Tour()->Last_Day(entry); // 0x764FF0
	if (turn - day > 8) {
		day = turn - 8;
	}
	if (day != turn) {
		nothing = !Replay(day, turn); // 0x76E8B0
	} else {
		bool mega = false;
		int const outcome = Outcome(static_cast<unsigned>(turn), &mega); // 0x76E430
		Announcer.Say(2, outcome, mega, true, 0); // 0x7712C0
	}
	Set_Name(WideWstring(nullptr), 0);
	Poll_Skip(); // in line
	rc_ptr<State> state;
	History_Of(Tour())->Get_State(&state, static_cast<unsigned>(turn)); // 0x767BB0
	Show_State(state, true, nothing); // 0x76D4D0
	// `state` released (0x7F6F2C, 0x65D460) before:
	Tour()->Mark_Read(entry); // 0x765000
}

// gamemd 0x76E430 WorldDominationTour::Selection::Outcome(unsigned, bool *) (?)
int Selection::Outcome(unsigned turn, bool * mega)
{
	rc_ptr<State> state;
	History_Of(Tour())->Get_State(&state, turn); // 0x767BB0
	if (state.Pointer != nullptr) {
		int const held = State_Of(state)->Count(Tour()->unknown_44); // 0x76F670
		if (held <= LosingThreshold) { // +0x438
			*mega = held <= MegaLosingThreshold; // +0x440
			return 1;
		}
		if (held >= WinningThreshold) { // +0x434
			*mega = held >= MegaWinningThreshold; // +0x43C
			return 0;
		}
	}
	*mega = false;
	return 2;
}

// gamemd 0x76E4F0 WorldDominationTour::Selection::Play_Turns(int, int) (?)
bool Selection::Play_Turns(int from, int to)
{
	bool first = true;
	int prefix = 0;
	if (from > to) {
		return first;
	}
	int turn = from;
	for (;;) {
		Poll_Skip(); // in line
		if (Skip) {
			return first;
		}
		WideWstring text = Text("WDT:ReviewingHistory", 0x3E3); // 0x8490F0
		text += u"\n"; // 0x830174; 0x7B6AE0
		if (first) {
			prefix = static_cast<int>(text.Length()); // 0x7B71B0
		}
		int const next = turn + 1;
		WideWstring number;
		number.FromInteger(next, 2); // 0x7B7E40
		WideWstring const space(u" "); // 0x82083C
		WideWstring const day = Text("WDT:ReviewingHistoryDay", 0x3EB); // 0x8490D8
		text += (day + space) + number; // 0x7B6CB0 twice, 0x7B6B60
		Set_Name(text, first ? 0 : prefix); // 0x76EA20
		{
			rc_ptr<State> state;
			History_Of(Tour())->Get_State(&state, static_cast<unsigned>(turn)); // 0x767BB0
			Show_State(state, false, first); // 0x76D4D0
		}
		first = false;
		Wait_For(NameText, 300000); // +0x47C; 0x5D1DF0
		if (!Skip) {
			int frames = 5;
			while (frames-- != 0) {
				Run(5); // 0x5D2410
				Poll_Skip(); // in line
				if (Skip) {
					break;
				}
			}
		}
		if (Skip) {
			return first;
		}
		turn = next;
		if (turn > to) {
			return first;
		}
	}
}

// gamemd 0x76E750 WorldDominationTour::Selection::Review_History(int) (?)
void Selection::Review_History(int entry)
{
	Set_Name(WideWstring(u""), 0); // 0x887734, the empty wide string
	int const turn = Properties_Of(Tour())->Current_Turn();
	int day = Tour()->Last_Day(entry); // 0x764FF0
	if (turn - day > 8) {
		day = turn - 8;
	}
	rc_ptr<State> state;
	History_Of(Tour())->Get_State(&state, static_cast<unsigned>(day)); // 0x767BB0
	if (state.Pointer == nullptr) {
		return;
	}
	int const held = State_Of(state)->Count(Tour()->unknown_44); // 0x76F670
	if (held >= MegaWinningThreshold) { // +0x43C
		Announcer.Say(0, 0, held >= 30, true, 0); // 0x7712C0
	} else if (held > MegaLosingThreshold) { // +0x440
		Announcer.Say(0, 2, true, true, 0);
	} else {
		Announcer.Say(0, 1, held <= 0, true, 0);
	}
	Play_Turns(day, turn); // 0x76E4F0
	while (Announcer.Is_Busy() && !Skip) { // +0x58; 0x7717F0, a jump to VoxClass::IsBusy
		Run(5);
		Poll_Skip(); // in line
	}
}

// gamemd 0x76E8B0 WorldDominationTour::Selection::Replay(int, int) (?)
bool Selection::Replay(int from, int to)
{
	rc_ptr<State> first;
	History_Of(Tour())->Get_State(&first, static_cast<unsigned>(from)); // 0x767BB0
	int const before = State_Of(first)->Count(Tour()->unknown_44); // 0x76F670
	rc_ptr<State> last;
	History_Of(Tour())->Get_State(&last, static_cast<unsigned>(to));
	int const after = State_Of(last)->Count(Tour()->unknown_44);
	int const change = after - before;
	int outcome = 0;
	bool emphasis = false;
	if (change < -1) {
		outcome = 1;
		emphasis = change < -3 || after <= MegaLosingThreshold; // +0x440
	} else if (change <= 1) {
		outcome = 2;
		bool mega = false;
		emphasis = Outcome(static_cast<unsigned>(to), &mega) == 1 && mega; // 0x76E430
	} else {
		outcome = 0;
		emphasis = change > 3 || after >= MegaWinningThreshold; // +0x43C
	}
	Announcer.Say(1, outcome, emphasis, true, 0); // 0x7712C0
	return !Play_Turns(from, to); // 0x76E4F0
} // `last`, then `first` released (0x7F6F2C, 0x65D460)

// gamemd 0x76E9D0 WorldDominationTour::Selection::Poll_Skip() (?)
void Selection::Poll_Skip()
{
	Pause_While_Unfocused(); // 0x5D2530
	while (InputManagerClass::Instance->Check() != 0) { // 0x87F770; 0x54F000
		if (InputManagerClass::Instance->Get() == 0x1B) { // 0x54F050
			Skip = true; // +0x444
		}
	}
}

// gamemd 0x76EBE0 WorldDominationTour::Selection::Play_Sound(Wstring const &) (?)
void Selection::Play_Sound(Wstring const & name)
{
	if (name != nullptr) { // 0x7B47F0
		SfxCursor cursor(&Sounds, 0); // vtable 0x7F72C4, in line; +0x494
		while (cursor.IsValid() && name == cursor.Vector->Items[cursor.Index]->Name) { // 0x7F72C8; 0x7B4780 (the entry's Name, +0x00)
			cursor.Next(); // slot 2
		}
		if (cursor.IsValid()) {
			cursor.Vector->Items[cursor.Index]->Play(); // 0x5D0590
		}
	}
}

// gamemd 0x76ECD0 WorldDominationTour::Selection::Review(rc_ptr<WorldDominationTour::Campaign> const &, int) (?)
void Selection::Review(rc_ptr<Campaign> const & campaign, int entry)
{
	InputManagerClass::Instance->DoSomething(); // 0x54F720
	Selection screen(campaign, entry); // 0x76C290, 0x4B0 bytes of stack
	screen.Review_History(entry);      // 0x76E750
} // 0x76C6E0

// gamemd 0x76ED10 WorldDominationTour::Selection::Choose(rc_ptr<WorldDominationTour::Campaign> const &, int) (?)
bool Selection::Choose(rc_ptr<Campaign> const & campaign, int entry)
{
	if (campaign.Pointer == nullptr) {
		return false;
	}
	Selection screen(campaign, entry); // 0x76C290
	screen.Set_Name(Properties_Of(screen.Tour())->LongDescription, 0); // 0x76F020, +0x14
	screen.Set_Hint(Text("WDT:TerritorySelectToolTip", 0x4CE));
	screen.Show_Turn(entry); // 0x76E2F0
	rc_ptr<Territory> const picked = screen.Select(); // 0x76CDA0
	bool ok = picked.Pointer != nullptr;
	if (ok) {
		int const index = Territory_Of(picked)->Index; // +0x08
		SessionClass::Instance.unknown_08 = index; // 0xA8B240
		rc_ptr<WDTTerritory> rules; // vtable 0x7EBFA4
		WOL::Ladder_Rules(&rules, index); // 0x7B0390
		if (rules.Pointer != nullptr) {
			auto const * const target = static_cast<WDTTerritory const *>(rules.Pointer);
			GameOptionsType & config = SessionClass::Instance.Config; // 0xA8B250
			unsigned const flags = static_cast<unsigned>(target->unknown_38); // +0x38
			config.UnitCount = target->UnitCount;    // +0x0E; 0xA8B270
			Unsorted::TechLevel = target->TechLevel; // +0x0F; 0x822CF4
			config.Money = static_cast<unsigned short>(target->unknown_10); // +0x10; 0xA8B25C
			config.HarvesterTruce = false;                   // 0xA8B31D
			config.AlliesAllowed = ((flags >> 2) & 1) != 0;  // 0xA8B31C
			config.Bases = ((flags >> 4) & 1) != 0;          // 0xA8B258
			config.MCVRedeploy = ((flags >> 5) & 1) != 0;    // 0xA8B320
			config.FogOfWar = false;                         // 0xA8B31F
			config.BridgeDestruction = true;                 // 0xA8B260
			config.Crates = ((flags >> 8) & 1) != 0;         // 0xA8B261
			config.ShortGame = ((flags >> 10) & 1) != 0;     // 0xA8B262
			config.BuildOffAlly = false;                     // 0xA8B264
			config.SWAllowed = ((flags >> 9) & 1) != 0;      // 0xA8B263
			config.AIPlayers = 0;                            // 0xA8B274
			config.AIDifficulty = 1;                         // 0xA8B278
		} else {
			ok = false;
		}
	} // `rules` released (0x65D460)
	return ok;
} // `picked` (0x7F71C4) released, the screen destroyed (0x76C6E0)

// gamemd 0x76EEB0 WorldDominationTour::Selection::Show() (?)
void Selection::Show()
{
	Unsorted::UserInputLocked = false; // 0xA8ED9C
	if (Theme != nullptr) { // +0x490; 0x7B47F0
		ThemeClass::Instance.Play(ThemeClass::Instance.FindIndex(Theme.PeekBuffer())); // 0x7B5400, 0x721210, 0x720BB0
		ThemeClass::Instance.IsScoreRepeat = true; // 0xA83D20
	}
	WWMouseClass::Instance->HideCursor(); // slot 3
	DSurface::Alternate->Fill(0); // slot 6
	DSurface::Hidden->Fill(0);
	DSurface::Primary->CopyFromWhole(DSurface::Hidden, false, true); // 0x887308 slot 1
	InputManagerClass::Instance->DoSomething(); // 0x54F720
	Layout()->Play_Opening(this, &Announcer); // 0x7692F0
	while (WWMouseClass::Instance->GetRefCount() < 0) { // slot 10
		WWMouseClass::Instance->ShowCursor();           // slot 4
	}
}
