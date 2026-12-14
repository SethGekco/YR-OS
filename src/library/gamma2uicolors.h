#pragma once

// Not game functions: library Gamma 2 (Ares 0.2), "User Interface Colors"
// (gamma2uicolors.cpp; docs/LIBRARIES.md, Gamma 2's UI rows): uimd.ini's
// [UISettings] Color.Border1=, Color.Border2=, Color.Text=,
// Color.Selection=, Color.Disabled= and Color.<X>.Text=, .Selection=,
// .Disabled= (R,G,B; X one of Button, Label, List, Checkbox, Combobox,
// Observer, Groupbox, Slider, Edit). Read_Ui_Colors takes them from `ui`
// (the first ask in the series reads UIMD.INI); Ui_Global_Colors puts the
// global keys and the Observer's over the owner-draw colours (as the
// dialogs set them: the borders, PrimaryTextColor, ListSelectionFillColor,
// DisabledTextColor, AltComboTextColor, AltSelectionFillColor,
// AltDisabledTextColor); Ui_Color answers the control kind's own colour
// for a text, selection or disabled colour that is the global one (`color`
// otherwise, or without the key); Ui_Button_Disabled: Color.Button.
// Disabled= over the button's own disabled shade. Reset_Ui_Colors forgets
// the keys.

class INIClass;

namespace Library {
namespace Gamma2 {

enum {
	Ui_Button,
	Ui_Label,
	Ui_List,
	Ui_Checkbox,
	Ui_Combobox,
	Ui_Observer,
	Ui_Groupbox,
	Ui_Slider,
	Ui_Edit,
	Ui_Kinds
};
void Read_Ui_Colors(INIClass * ui);
void Ui_Global_Colors();
unsigned Ui_Color(int kind, unsigned color);
unsigned Ui_Button_Disabled(unsigned color);
void Reset_Ui_Colors();

} // namespace Gamma2
} // namespace Library
