// Library Delta 6 (Phobos 0.5): the credits indicator's step; delta6.h.
//
// uimd.ini [Sidebar] CreditsIndicator.MaxStep= (143; 0 or less: no limit)
// and CreditsIndicator.Smooth= (yes): how far the sidebar's credits move
// toward the house's money each update (TabDataClass::Update; gamemd: an
// eighth of the gap, at least 1, at most 143). Smooth=no: the whole gap,
// at most MaxStep=, so MaxStep=0 with Smooth=no shows the money at once.
// uimd.ini is read once, when first asked, and kept across games (as
// Delta 2's and 3's sidebar keys).

#include "library/delta6.h"

#include "file/ccfileclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"

namespace Library {
namespace Delta6 {

namespace {

int const Stock_Step = 0x8F; // gamemd's 143
bool uiRead = false;
int maxStep = Stock_Step; // CreditsIndicator.MaxStep=
bool smooth = true;       // CreditsIndicator.Smooth=

void Ensure_Credits_UI()
{
	if (uiRead) {
		return;
	}
	CCINIClass ui;
	CCFileClass file("UIMD.INI");
	if (file.Exists(false)) {
		ui.ReadCCFile(&file, false, false);
	}
	Read_Credits_UI(&ui);
}

} // namespace

void Read_Credits_UI(INIClass * ui)
{
	uiRead = true;
	maxStep = Stock_Step;
	smooth = true;
	if (ui == nullptr) {
		return;
	}
	maxStep = ui->ReadInteger("Sidebar", "CreditsIndicator.MaxStep", maxStep);
	smooth = ui->ReadBool("Sidebar", "CreditsIndicator.Smooth", smooth);
}

int Credits_Step(int gap, int step)
{
	if (!In_Series()) {
		return step;
	}
	Ensure_Credits_UI();
	int const size = gap < 0 ? -gap : gap;
	int result = smooth ? size >> 3 : size;
	if (result < 1) {
		result = 1;
	}
	if (maxStep > 0 && result > maxStep) {
		result = maxStep;
	}
	return result;
}

} // namespace Delta6
} // namespace Library
