#pragma once

// Not game functions: library Gamma 2 (Ares 0.2), "Customizable Campaign
// Buttons" and "Campaign List" (gamma2campaign.cpp; docs/LIBRARIES.md,
// Gamma 2's UI rows), for the campaign menu (dialog 0x94).
//
// uimd.ini's [UISettings] CampaignX= (X 1 to 4: the battle a button
// starts, or no; ALL1, SOV1, TUT1, no), CampaignX.Image= (a .shp; the
// first two default to gamemd's own pictures, the others to none: a third
// or fourth button shows only with its picture found), CampaignX.Palette=
// (fsalg.pal, fsslg.pal, fsbclg.pal: the first two gamemd's own),
// CampaignX.Subline= (the label under the button: STT:AlliedCampaignIcon,
// STT:SovietCampaignIcon, STT:CampaignAnimTutorial), CampaignX.Tooltip=
// (the subline's label by default); CampaignList= (the list instead of
// the buttons) and ShowDebugCampaigns= (the list shows DebugOnly=yes
// battles too). battlemd.ini's [Battle] HoverSound= (AlliedCampaignSelect,
// SovietCampaignSelect, BootCampSelect for ALL1, SOV1, TUT1) and Summary=
// (a CSF label shown under the slider while the battle is chosen in the
// list).
//
// The buttons: 1 is gamemd's Allied button (0x6EA, its label 0x7A7), 2 the
// Soviet one (0x6EC, 0x7A8), 3 the tutorial button gamemd handles but
// YR's menu lacks (0x6EB, label 0x7A9 new), 4 a new one (0x6ED, 0x7AA).
// The layout (modelled): two rows, the slider between them; a row of one
// button has gamemd's place, a row of two the halves. One shown button:
// the upper row; two: one each (gamemd's); three: one above, two below,
// unless the fourth is shown without the third (two above, one below);
// four: 1 and 2 above, 3 and 4 below. The list (modelled on the page's
// picture): gamemd's own list (0x455) centred over the slider at the top
// of the main area, its rows Gamma 7's CampaignListSize (7 before it), the
// slider and its labels under it, gamemd's Load button (0x40E), the
// buttons and their labels gone, the summary (0x7AB, new) under the
// slider's labels (not with Gamma 7's ShowSummary=no).
//
// Read_Campaign_Buttons takes the [UISettings] keys from `ui` (the others
// read UIMD.INI at their first ask in the series); Read_Campaign_Keys
// takes the battles' keys from a battle file just read (each campaign of
// CampaignClass::Array with a section in `ini`). Campaign_Template: the
// menu's template rebuilt for a layout other than gamemd's or the list
// (null: as it is). Campaign_Control_Rect: the places on a screen 800
// wide or more. Campaign_Button_Slot: the button (0 to 3) of a shown
// button's control, -1. Campaign_Button_Battle: its battle. Campaign_
// Button_Sound: its hover sound (a VocClass index, -1 none). Campaign_
// Button_Shape and _Drawer: its own picture and palette (null: gamemd's).
// Campaign_Tooltip: its tooltip's label. Campaign_List_Start: with the
// list, the battles put into it (true; gamemd's list code skipped).
// Campaign_Menu_Started, at the end of the menu's start: the sublines,
// the added buttons lit out and told of, the list's summary.
// Campaign_List_Command, for a WM_COMMAND: a selection in the list sets
// the summary and answers the battle's sound (-1 none), else -2.
// Campaign_List_Index: the campaign of a row of the list. Reset_Campaign_
// Buttons forgets the keys and frees the pictures.

#include <cstdint>

class ConvertClass;
class INIClass;
struct RectangleStruct;
struct SHPStruct;

namespace Library {
namespace Gamma2 {

int const Campaign_Slots = 4;
void Read_Campaign_Buttons(INIClass * ui);
void Read_Campaign_Keys(INIClass * ini);
void const * Campaign_Template(int id, void const * source);
bool Campaign_Control_Rect(int dialog, int id, int renderWidth, RectangleStruct * rect);
int Campaign_Button_Slot(int id);
char const * Campaign_Button_Battle(int id);
bool Campaign_Button_Sound(int id, int * sound);
SHPStruct * Campaign_Button_Shape(int dialog, int id);
ConvertClass * Campaign_Button_Drawer(int dialog, int id);
char const * Campaign_Tooltip(int dialog, int id);
bool Campaign_List_Start(void * dialog);
void Campaign_Menu_Started(void * dialog);
int Campaign_List_Command(void * dialog, std::uintptr_t wParam);
int Campaign_List_Index(int selection);
void Reset_Campaign_Buttons();

} // namespace Gamma2
} // namespace Library
