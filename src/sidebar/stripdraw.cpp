// The sidebar strip's drawing (wave 15b, upper range): StripClass::Draw
// and the cameo name under it, from the disassembly (the pseudocode loses
// the rectangles and points on the stack and the arguments of the
// __fastcall callees).

#include "sidebar/sidebarclass.h"

#include "library/delta1.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "library/gamma3.h"
#include "library/gamma4.h"
#include "runtime/fixes.h"
#include "bitfont/bitfont.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "drawing/textprint.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "graphics/sidebarpalette.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "platform/wprintf.h"
#include "runtime/color.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "text/stringtable.h"
#include "types/technotypeclass.h"
#include "ui/ownerdraw.h"
#include "library/gamma1.h"
#include "library/library.h"

#include <cstdarg>
#include <cstddef>

// The map object's diplomacy rows, read by their addresses.
HouseClass * (&SidebarClass::ObserverHouses)[8] = ScrollClass::Instance.DiplomacyHouses;    // 0x884B94
int (&SidebarClass::ObserverKills)[8] = ScrollClass::Instance.DiplomacyKills;               // 0x884BB4
int (&SidebarClass::ObserverUnits)[8] = ScrollClass::Instance.DiplomacyOwned;               // 0x884BD4
int (&SidebarClass::ObserverCredits)[8] = ScrollClass::Instance.DiplomacyPowerDrain;        // 0x884BF4
ColorScheme * (&SidebarClass::ObserverColors)[8] = ScrollClass::Instance.DiplomacyColors;   // 0x884C14
int (&SidebarClass::ObserverRanks)[8] = ScrollClass::Instance.unknown_544C;                 // 0x884C34
SHPStruct * SidebarClass::ObserverShapes[15] = {};  // 0xB0B490
WideChar SidebarClass::ObserverName[0x80] = {};     // 0xB078B0

namespace {

char const StripFile[] = "D:\\ra2mdpost\\Sidebar.CPP"; // 0x83FAC4, only for the debug print

// swprintf (0x7CA564) into `out`; unbounded in the original, cut at the
// buffer's end here.
template <std::size_t N>
void Format(WideChar (&out)[N], WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, N, format, args);
	va_end(args);
}

// _itow (0x7CBCAF) with radix 10: the decimal digits, a minus sign first
// for a negative value.
void IntToWide(int value, WideChar (&out)[20])
{
	char digits[12];
	int count = 0;
	unsigned magnitude = value < 0 ? 0u - static_cast<unsigned>(value) : static_cast<unsigned>(value);
	do {
		digits[count++] = static_cast<char>('0' + magnitude % 10);
		magnitude /= 10;
	} while (magnitude != 0);
	int at = 0;
	if (value < 0) {
		out[at++] = u'-';
	}
	while (count > 0) {
		out[at++] = static_cast<WideChar>(digits[--count]);
	}
	out[at] = 0;
}

// wcscpy (0x7CA489), cut at the buffer's end (the house's name is 21
// characters at most).
template <std::size_t N>
void CopyText(WideChar (&out)[N], WideChar const * text)
{
	std::size_t i = 0;
	for (; i + 1 < N && text[i] != 0; ++i) {
		out[i] = text[i];
	}
	out[i] = 0;
}

// The packed colour of the tab bar's text (TabClass::unknown_B0FA1C,
// Drawing::RGB_To_Int inlined in the original).
unsigned BarTextColor()
{
	ColorStruct const & color = TabClass::unknown_B0FA1C; // 0xB0FA1C
	return Drawing::RGB_To_Int(color.R, color.G, color.B);
}

// One overlay of a cameo: frame `frame` of `shape` at `where` within `clip`
// (CC_Draw_Shape 0x4AED70, brightness 1000).
void DrawPiece(ConvertClass * convert, SHPStruct * shape, int frame, Point2D const & where, RectangleStruct const & clip,
	unsigned flags)
{
	CC_Draw_Shape(DSurface::Sidebar, convert, shape, frame, &where, &clip, flags, nullptr, 0, 0, 1000, 0, nullptr, 0, 0, // 0x887300
		0);
}

// A text on a dimmed box: the box the text takes at `where` with style
// `style` (Drawing::GetTextDimensions, two pixels more each side and one
// up and down), blended toward black at 0xAF (OwnerDraw::BlendRect
// 0x621B80), then the text (Fancy_Text_Print_Wide 0x4A60E0) in `color`.
// The executable hands the text on as the format, so a '%' in it is read
// as a conversion with no argument (see FIX StripTextAsFormat in Draw).
void DrawBoxedText(WideChar const * text, Point2D const & where, unsigned style, unsigned color,
	RectangleStruct const & surfaceRect)
{
	RectangleStruct box;
	Drawing::GetTextDimensions(&box, text, where, style, 2, 1); // 0x4A59E0
	OwnerDraw::BlendRect(&box, DSurface::Sidebar, 0, 0xAF);
	Point2D at;
	if constexpr (Fixes::Enabled) {
		Fancy_Text_Print_Wide(&at, u"%s", DSurface::Sidebar, &surfaceRect, &where, color, 0, style, text); // FIX StripTextAsFormat
	} else {
		Fancy_Text_Print_Wide(&at, text, DSurface::Sidebar, &surfaceRect, &where, color, 0, style);
	}
}

// Cameos[slot], unchecked: a slot past the 75 (the slot after a full
// strip's last, which the last rows can show) reads the 0x34 bytes after
// the array (the next strip's first fields, or the tab layer's for the
// last strip; see FIX StripCameoSlotBound in Draw).
BuildType const & CameoAt(StripClass const & strip, int slot)
{
	if constexpr (Library::Points) {
		if (Library::Gamma3::Cameos_Unbounded()) { // LIBRARY Gamma3 Whiteboy fix (Ares 0.3)
			return Library::Gamma3::Cameo_Read(strip, slot);
		}
	}
	if constexpr (Fixes::Enabled) {
		static BuildType const empty{};
		return slot >= 0 && slot < 75 ? strip.Cameos[slot] : empty; // FIX StripCameoSlotBound
	}
	return (&strip.Cameos[0])[slot];
}

// One cameo slot of the strip, at `row` (from the top one shown) and
// `column`, for anyone but the observer.
void DrawSlot(StripClass & strip, int row, int column, bool full, bool busy, RectangleStruct const & surfaceRect)
{
	bool draw = full;                // the cameo is drawn
	int clockFrame = 0;              // the clock's frame less one
	SHPStruct * cameo = nullptr;     // the picture
	FactoryClass * factory = nullptr;
	WideChar const * text = nullptr; // the readiness text
	bool darken = false;             // DARKEN_SHP over the picture
	bool overlay = false;            // the text and the clock
	bool noClock = false;
	bool hover = false;
	WideChar const * name = nullptr;
	TechnoTypeClass * type = nullptr;
	SuperWeaponTypeClass const * superType = nullptr; // Gamma 2's SidebarPCX=
	int const slot = (row + strip.TopRowIndex) * 2 + column; // +0x44
	int x = SidebarClass::CameoColumnSpacing * column - DSurface::SidebarBounds.X + strip.Location.X; // 0xB0B4FC; 0x886F90; +0x20
	int y = SidebarClass::CameoRowSpacing * row + 1 + strip.Location.Y;                               // 0xB0B500; +0x24
	if (strip.unknown_3F != 0) { // +0x3F
		y += static_cast<int>(strip.unknown_4C) - SidebarClass::CameoRowSpacing; // +0x4C
	}
	if (slot < strip.CameoCount) { // +0x54
		// The button showing the slot: the strip's 60 from Index * 60.
		// Past the 240 (only more than 30 rows reach it) the button is read
		// past the array (see FIX StripButtonBound in Draw).
		int const button = strip.Index * 60 + row * 2 + column; // +0x38
		bool inside = true;
		if constexpr (Fixes::Enabled) {
			inside = button >= 0 && button < 240; // FIX StripButtonBound
		}
		hover = inside && (&SelectClass::Buttons[0])[button].IsMouseOver // 0xB07E80; +0x34
			&& !Unsorted::UserInputLocked; // 0xA8ED9C
		BuildType const & entry = CameoAt(strip, slot);
		if (entry.ItemType == AbstractType::Special) { // 0x1F
			// The type is read before the executable's own bound check
			// (which only drops the picture), the weapon unchecked (see FIX
			// StripSuperIndexBound in Draw).
			unsigned const index = static_cast<unsigned>(entry.ItemIndex);
			HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
			bool known = true;
			if constexpr (Fixes::Enabled) {
				known = index < static_cast<unsigned>(SuperWeaponTypeClass::ArrayCount) // FIX StripSuperIndexBound
					&& index < static_cast<unsigned>(player->Supers.Count);
			}
			if (known) {
				SuperWeaponTypeClass * const weaponType = SuperWeaponTypeClass::ArrayItems[index]; // 0xA8E334, unchecked
				if constexpr (Library::Points) {
					superType = weaponType;
				}
				name = weaponType->UIName;          // +0x60
				cameo = index < static_cast<unsigned>(SuperWeaponTypeClass::ArrayCount) // 0xA8E340
					? weaponType->SidebarImage : nullptr; // +0xB8
				overlay = true;
				SuperClass * const weapon = player->Supers.Items[index]; // +0x258, unchecked
				noClock = !weapon->ShouldDrawProgress(); // 0x6CDE90
				text = weapon->NameReadiness();          // 0x6CC2B0
				clockFrame = weapon->AnimStage();        // 0x6CBEE0
				draw = true;
				if constexpr (Library::Points) {
					// LIBRARY Gamma4 (Ares 0.4): greyed while its
					// Money.Amount= cannot be paid.
					if (Library::Gamma4::Cameo_Unaffordable(weapon)) {
						darken = true;
					}
					// LIBRARY Gamma12 SW.UseAITargeting= (Ares 3.0): greyed
					// while its constraints are not met.
					if (Library::Gamma12::Cameo_Held(weapon)) {
						darken = true;
					}
				}
			}
		} else {
			type = TechnoTypeClass::GetByTypeAndIndex(entry.ItemType, entry.ItemIndex); // 0x48DCD0
			if (type != nullptr) {
				name = type->UIName; // +0x60
				bool dim = false;
				if ((type->WhatAmI() == AbstractType::BuildingType && busy) // slot 11
					|| type->FindFactory(true, true, true, HouseClass::CurrentPlayer) == nullptr) { // slot 37
					dim = true;
				} else {
					// The type is looked up again; both questions are asked.
					TechnoTypeClass * const again = TechnoTypeClass::GetByTypeAndIndex(entry.ItemType, entry.ItemIndex);
					bool const forNow = HouseClass::CurrentPlayer->CanBuild(again, false, false) // 0x4F7870
						== CanBuildResult::TemporarilyUnbuildable;
					bool const atLimit = HouseClass::CurrentPlayer->IsAtBuildLimit(again); // 0x50B370
					dim = forNow || atLimit;
				}
				cameo = type->GetCameo(); // slot 38
				factory = entry.CurrentFactory; // +0x0C
				if (factory != nullptr) {
					overlay = true;
					noClock = factory->IsDone(); // 0x4CA130
					if (noClock) {
						text = StringTable::LoadString("TXT_READY", nullptr, StripFile, 0xD53); // 0x81B454
					} else {
						draw = true;
					}
					int progress = 0;
					if (entry.CurrentFactory != nullptr) {
						progress = entry.CurrentFactory->GetProgress(); // 0x4CA120
					}
					if (entry.unknown_10 == 1 && entry.Progress.Value > progress) { // +0x10, +0x14
						progress = (progress + entry.Progress.Value) / 2;
					}
					clockFrame = progress;
				} else {
					darken = dim;
					switch (entry.unknown_10) {
					case 0:
						if (!full) {
							return;
						}
						break;
					case 1:
						draw = true;
						overlay = true;
						if (entry.Progress.Value > 0) {
							clockFrame = entry.Progress.Value / 2;
						}
						darken = false;
						break;
					case 2:
						overlay = true;
						darken = true;
						break;
					case 3:
						overlay = true;
						noClock = true;
						darken = false;
						break;
					default:
						break;
					}
				}
			}
		}
	}
	RectangleStruct const clip{0, 0, x + 60, y + 48};
	if (!draw) {
		return;
	}
	Point2D const where{x, y};
	bool pcx = false; // Gamma 2's PCX picture drawn
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 CameoPCX, AltCameoPCX, SidebarPCX (Ares 0.2): a
		// PCX picture in place of the SHP.
		pcx = Library::Gamma2::Draw_Cameo_PCX(type, superType, where, clip);
	}
	if (pcx) {
	} else if (cameo != nullptr) {
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 (Ares 0.1): [Art] CameoPalette=, [SuperWeapon]
			// SidebarPalette=.
			DrawPiece(Library::Gamma1::Cameo_Palette(type, cameo, FileSystem::CAMEO_PAL), cameo, 0, where, clip, 0x400);
		} else {
			DrawPiece(FileSystem::CAMEO_PAL, cameo, 0, where, clip, 0x400); // 0x87F6B0
		}
	}
	if (hover) {
		RectangleStruct const frame{x, y, 60, 48};
		DSurface::Sidebar->DrawRectEx(&clip, &frame, BarTextColor()); // slot 21
	}
	if (darken) {
		DrawPiece(FileSystem::SIDEBAR_PAL, FileSystem::DARKEN_SHP, 0, where, clip, 0x401); // 0x87F6CC, 0xB07BC0
	}
	if (CameoAt(strip, slot).FlashEndFrame > Unsorted::CurrentFrame && Unsorted::CurrentFrame % 16 > 8) { // +0x30; 0xA8ED84
		DrawPiece(FileSystem::SIDEBAR_PAL, FileSystem::DARKEN_SHP, 0, where, clip, 0x404);
	}
	if (name != nullptr) {
		Point2D const under{x, y + 0x24};
		StripClass::DrawCameoName(name, &under, &surfaceRect, 60); // 0x6AC480
	}
	unsigned const color = BarTextColor();
	bool counted = false;
	if (type != nullptr) {
		// The type's kind asked again (slot 11) for the player's primary
		// factory of it.
		FactoryClass * const primary = HouseClass::CurrentPlayer->GetPrimaryFactory(type->WhatAmI(), type->Naval, 0); // 0x500510; +0xCCE
		if (primary != nullptr) {
			int const count = primary->CountTotal(type); // 0x4CA670
			bool show = count > 1;
			if (count == 1) {
				TechnoClass * const object = primary->Object; // +0x58
				show = object == nullptr
					|| (object->GetTechnoType() != nullptr && object->GetTechnoType() != type); // slot 33, asked twice
			}
			if (show) {
				WideChar digits[0x100];
				Format(digits, u"%d", count); // 0x81B3D0
				Point2D const corner{x + 60, y + 1};
				RectangleStruct box;
				Drawing::GetTextDimensions(&box, digits, corner, 0x242, 2, 1);
				OwnerDraw::BlendRect(&box, DSurface::Sidebar, 0, 0xAF); // 0x621B80
				Point2D at;
				Fancy_Text_Print_Wide(&at, u"%d", DSurface::Sidebar, &surfaceRect, &corner, color, 0, 0x242, count);
				counted = true;
			}
		}
	}
	if (!overlay) {
		return;
	}
	if (text != nullptr) {
		DrawBoxedText(text, Point2D{x + 30, y + 1}, 0x142, color, surfaceRect);
	}
	if (noClock) {
		return;
	}
	DrawPiece(FileSystem::SIDEBAR_PAL, FileSystem::GCLOCK2_SHP, clockFrame + 1, where, clip, 0x404); // 0xB0B484
	if ((factory != nullptr && (factory->Production.Rate == 0 || factory->IsSuspended)) // +0x38, +0x70
		|| CameoAt(strip, slot).unknown_10 == 2) {
		WideChar const * const hold = StringTable::LoadString("TXT_HOLD", nullptr, StripFile, 0xE34); // 0x83FB2C
		// Left-aligned at the corner beside a count, else centred.
		if (counted) {
			DrawBoxedText(hold, Point2D{x + 2, y + 1}, 0x42, color, surfaceRect);
		} else {
			DrawBoxedText(hold, Point2D{x + 30, y + 1}, 0x142, color, surfaceRect);
		}
	}
}

// One of the observer's texts: `text` at `where` in `scheme` (the colour
// scheme form of Fancy_Text_Print_Wide, 0x4A61C0), style 0x42. The
// executable hands the text on as the format (a '%' in a player's name is
// read as a conversion; see FIX StripTextAsFormat in Draw).
void PrintRow(WideChar const * text, Point2D const & where, ColorScheme * scheme, RectangleStruct const & surfaceRect)
{
	Point2D at;
	if constexpr (Fixes::Enabled) {
		Fancy_Text_Print_Wide(&at, u"%s", DSurface::Sidebar, &surfaceRect, &where, scheme, nullptr, 0x42, text); // FIX StripTextAsFormat
	} else {
		Fancy_Text_Print_Wide(&at, text, DSurface::Sidebar, &surfaceRect, &where, scheme, nullptr, 0x42);
	}
}

// The observer's row `row` (from the top one shown); false when the table
// ends there.
bool DrawObserverRow(StripClass const & strip, int row, RectangleStruct const & surfaceRect)
{
	int const index = row + strip.TopRowIndex;
	int y = strip.Location.Y + 1 + SidebarClass::CameoRowSpacing * row * 2;
	int x = strip.Location.X - DSurface::SidebarBounds.X;
	// The table has eight rows; it is read on past them while
	// ObserverRowCount says so (see FIX StripObserverRowBound in Draw).
	if (index >= SidebarClass::ObserverRowCount) { // 0x884CF8
		return false;
	}
	if constexpr (Fixes::Enabled) {
		if (index >= 8) {
			return false; // FIX StripObserverRowBound
		}
	}
	HouseClass * const house = (&SidebarClass::ObserverHouses[0])[index]; // 0x884B94, unchecked
	if (house == nullptr) {
		return false;
	}
	bool ownBack = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma3 File.ObserverBackground (0.3).
		ownBack = Library::Gamma3::Draw_Observer_Piece(house->Type, false, Point2D{x, y});
	}
	if (ownBack) {
	} else if (house->Type != nullptr) { // +0x34
		SHPStruct * back = nullptr;
		switch (house->Type->SideIndex) { // +0xBC
		case 0:
			back = SidebarClass::ObserverShapes[0]; // 0xB0B490
			break;
		case 1:
			back = SidebarClass::ObserverShapes[1];
			break;
		case 2:
			back = SidebarClass::ObserverShapes[2];
			break;
		default:
			break;
		}
		if (back != nullptr) {
			RectangleStruct const clip{0, 0, back->Width + x, back->Height + y}; // +0x02, +0x04
			DrawPiece(FileSystem::OBSERVER_PAL, back, 0, Point2D{x, y}, clip, 0x400); // 0x87F6D0
		}
	}
	bool ownFlag = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma3 File.ObserverFlag (0.3).
		ownFlag = Library::Gamma3::Draw_Observer_Piece(house->Type, true, Point2D{x + 0x46, y + 0x46});
	}
	if (ownFlag) {
	} else if (house->Type != nullptr) {
		int const country = house->Type->ArrayIndex; // +0xB8
		SHPStruct * flag = nullptr;
		if (country == -3) {
			flag = SidebarClass::ObserverShapes[4]; // 0xB0B4A0 OBSI
		} else if (country == -2) {
			flag = SidebarClass::ObserverShapes[3]; // 0xB0B49C RANI
		} else if (country >= 0 && country <= 9) {
			flag = SidebarClass::ObserverShapes[5 + country]; // 0xB0B4A4 on
		}
		if (flag != nullptr) {
			ConvertClass * convert = FileSystem::OBSERVER_PAL;
			if (country == 9) {
				convert = OwnerDraw::GetYuriFlagConvert(); // 0x72F4D0
			}
			RectangleStruct const clip{0, 0, flag->Width + 0x46 + x, flag->Height + 0x46 + y};
			DrawPiece(convert, flag, 0, Point2D{x + 0x46, y + 0x46}, clip, 0x400);
		}
	}
	CopyText(SidebarClass::ObserverName, house->UIName); // 0xB078B0; +0x1602A
	bool const internet = SessionClass::Instance.GameMode == static_cast<int>(GameMode::Internet); // 0xA8B238
	WideChar rank[20];
	WideChar kills[20];
	WideChar units[20];
	WideChar credits[20];
	if (internet) {
		IntToWide(SidebarClass::ObserverRanks[index], rank); // 0x884C34
	}
	IntToWide(SidebarClass::ObserverKills[index], kills);     // 0x884BB4
	IntToWide(SidebarClass::ObserverUnits[index], units);     // 0x884BD4
	IntToWide(SidebarClass::ObserverCredits[index], credits); // 0x884BF4
	ColorScheme * const scheme = SidebarClass::ObserverColors[index]; // 0x884C14
	// The texts move down with unknown_3F; the pictures above did not.
	if (strip.unknown_3F != 0) {
		y += static_cast<int>(strip.unknown_4C) - SidebarClass::CameoRowSpacing;
	}
	Point2D where{x + 8, y + 4};
	PrintRow(SidebarClass::ObserverName, where, scheme, surfaceRect);
	WideChar line[0x60];
	if (internet) {
		where.Y += 0x11;
		if (SidebarClass::ObserverRanks[index] < 1) {
			CopyText(line, StringTable::LoadString("TXT_UNRANKED", nullptr, StripFile, 0xEC5)); // 0x83FB1C
		} else {
			Format(line, StringTable::LoadString("GUI:ObsRank", nullptr, StripFile, 0xEC9), rank); // 0x83FB10
		}
		PrintRow(line, where, scheme, surfaceRect);
	}
	where.Y += 0x11;
	Format(line, StringTable::LoadString("GUI:ObsKills", nullptr, StripFile, 0xEDF), kills); // 0x83FB00
	PrintRow(line, where, scheme, surfaceRect);
	where.Y += 0x11;
	Format(line, StringTable::LoadString("GUI:ObsUnits", nullptr, StripFile, 0xEEE), units); // 0x83FAF0
	PrintRow(line, where, scheme, surfaceRect);
	where.Y += 0x11;
	Format(line, StringTable::LoadString("GUI:ObsCredits", nullptr, StripFile, 0xEFB), credits); // 0x83FAE0
	PrintRow(line, where, scheme, surfaceRect);
	return true;
}

} // namespace

// gamemd 0x6A9540 StripClass::Draw(bool) (?)
void StripClass::Draw(bool full)
{
	if (!AllowedToDraw) { // +0x1C
		return;
	}
	if (!NeedsRedraw && !full) { // +0x3C
		return;
	}
	NeedsRedraw = false;
	SidebarClass::ActiveStripChanged = true; // 0xB0B518
	// FIX StripTextAsFormat: the executable hands a cameo's or a player's
	// text on as the format of Fancy_Text_Print_Wide (a '%' in it reads an
	// argument that is not there); this prints it through "%s".
	// FIX StripCameoSlotBound: the executable reads a slot past the 75
	// cameos (the slot after a full strip's last) from the bytes after the
	// array (garbage C++ cannot reproduce; the default reads past it); this
	// reads it as an empty slot.
	// FIX StripButtonBound: the executable reads the hover of a button
	// past the 240 (more than 30 rows) past the array; this takes it as
	// not hovered.
	// FIX StripSuperIndexBound: the executable reads a special cameo's
	// super weapon type and the player's weapon at its index unchecked;
	// this draws an empty slot for an index past either.
	// FIX StripObserverRowBound: the executable reads the observer's table
	// on past its eight rows while ObserverRowCount says so; this stops at
	// eight.
	RectangleStruct const surfaceRect{0, 0, DSurface::Sidebar->GetWidth(), DSurface::Sidebar->GetHeight()}; // slots 31, 32
	HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	HouseClass * const observer = HouseClass::Observer;    // 0xAC1198
	// Whether a cameo is in state 1 or 2 (none is looked at for the
	// observer).
	bool busy = false;
	for (int i = player == observer ? CameoCount : 0; i < CameoCount; ++i) {
		int const state = CameoAt(*this, i).unknown_10;
		if (state == 1 || state == 2) {
			busy = true;
			break;
		}
	}
	int const sideRoom = (Library::Points ? !Library::Delta1::GDI_Positions(ScenarioClass::Instance->PlayerSideIndex == 0) // LIBRARY Delta1 (Phobos 0.1)
										   : ScenarioClass::Instance->PlayerSideIndex != 0) ? 0x12 : 0x1A; // 0xA8B230; +0x34B8
	int const rows = (DSurface::SidebarBounds.Height - SidebarClass::StripTop - sideRoom - 7 + DSurface::SidebarBounds.Y) / 50 // 0x886F9C, 0xB0B4F8, 0x886F94
		+ (unknown_3F != 0 ? 1 : 0);
	if (player != observer) {
		for (int row = 0; row < rows; ++row) {
			for (int column = 0; column < 2; ++column) {
				DrawSlot(*this, row, column, full, busy, surfaceRect);
			}
		}
		// The two are read again.
		if (HouseClass::CurrentPlayer != HouseClass::Observer) {
			unknown_50 = unknown_4C; // +0x50, +0x4C
			return;
		}
	}
	for (int row = 0; row < rows / 2; ++row) {
		if (!DrawObserverRow(*this, row, surfaceRect)) {
			break;
		}
	}
	unknown_50 = unknown_4C;
}

// gamemd 0x6AC480 StripClass::DrawCameoName(wchar_t const *, Point2D const *, RectangleStruct const *, int) (?)
void StripClass::DrawCameoName(WideChar const * name, Point2D const * where, RectangleStruct const * bounds, int width)
{
	if (!HideName || name == nullptr) { // 0x884B8C
		return;
	}
	int const x = where->X;
	int const y = where->Y;
	BitFont * const font = BitFont::Instance; // 0x89C4D0
	ColorScheme * const scheme = ColorScheme::Find("DarkRed", 1); // 0x836ED8; 0x68CA50
	if constexpr (Fixes::Enabled) {
		// FIX CameoNameNoScheme: the executable reads the colour of the
		// DarkRed scheme unchecked (through null without one); this draws
		// nothing then.
		if (scheme == nullptr) {
			return;
		}
	}
	HsvColor const hsv{scheme->BaseColor.R, scheme->BaseColor.G, scheme->BaseColor.B}; // +0x308
	ColorStruct rgb;
	hsv.ToRgb(&rgb); // 0x517440
	unsigned const color = Drawing::RGB_To_Int(rgb.R, rgb.G, rgb.B);
	LTRBStruct const box{bounds->X, bounds->Y, bounds->X + bounds->Width, bounds->Y + bounds->Height};
	font->SetField41(true);                             // 0x433C90
	font->SetBounds(&box);                              // 0x433CA0
	font->SetColor(static_cast<unsigned short>(color)); // 0x433C70
	int textWidth = 0;
	int textHeight = 0;
	font->GetTextDimension(name, &textWidth, &textHeight, width); // 0x433CF0
	BitText::Instance.DrawText(font, DSurface::Sidebar, name, x, y + (font->LineHeight - textHeight), width, 0, 0, 0, // 0x89C4B8; 0x434CD0; +0x1C
		0);
}
