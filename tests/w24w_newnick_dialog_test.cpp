// The new nick's form procedures (wave 24w, fork L1): the executable's
// 0x78E230 and 0x78E950, outside the ledger (no VERIFIES line), expected
// values by hand from the disassembly. 0x497 sets each form up: the new
// nick's e-mail field 0x4D1 (1), the day limited to 2 and the year to 4,
// the day focused, the twelve months added (0x4C2) and January chosen,
// the form 0x4A9 (0, 1); the registration's four fields 0x4D1 (1), the
// nick limited to 9 and both passwords to 8, the nick focused. 0x4DB
// counts RegistrationTabs in the registration form only. Cancel closes
// with 2, other commands and messages answer 0. Their OK and the forms'
// flow are tests/w24w_newnick_test.cpp's.
#include "platform/window.h"
#include "platform/windowops.h"
#include "ui/ui.h"
#include "w20w_strings.h"
#include "w23d_stage.h"
#include "wol/newnick.h"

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

std::vector<void *> Focused;
void * const Form = &W23dStage::Windows[2];

int Id(void * window)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window) - 0x10000);
}

// The messages to the controls as "id:message:wParam" (0x4C2's text in
// place of wParam), and to the form as "form:message:wParam:lParam".
std::vector<std::string> Sent()
{
	std::vector<std::string> out;
	char line[64];
	for (W23dStage::Call const & call : W23dStage::Calls('S')) {
		if (call.Window == Form) {
			std::snprintf(line, sizeof line, "form:%X:%d:%d", call.Message, static_cast<int>(call.WParam),
				static_cast<int>(call.LParam));
			out.emplace_back(line);
			continue;
		}
		if (call.Message == 0x4C2) {
			std::string text;
			for (auto const * c = reinterpret_cast<WideChar const *>(call.LParam); *c != 0; ++c) {
				text.push_back(static_cast<char>(*c));
			}
			std::snprintf(line, sizeof line, "%X:4C2:", static_cast<unsigned>(Id(call.Window)));
			out.push_back(line + text);
			continue;
		}
		std::snprintf(line, sizeof line, "%X:%X:%d", static_cast<unsigned>(Id(call.Window)), call.Message,
			static_cast<int>(call.WParam));
		out.emplace_back(line);
	}
	return out;
}

bool Has(std::vector<std::string> const & lines, std::string const & line)
{
	for (std::string const & each : lines) {
		if (each == line) {
			return true;
		}
	}
	return false;
}

void Test_New_Nick_Form()
{
	W23dStage::Log.clear();
	Focused.clear();
	std::intptr_t const answer = WOL::New_Nick_Proc(Form, 0x497, 0, 0);
	std::vector<std::string> const sent = Sent();
	Check("form set-up: 0", answer == 0);
	Check("form set-up: the e-mail field and the limits", sent.size() > 3 && sent[0] == "626:4D1:1"
		&& sent[1] == "62F:C5:2" && sent[2] == "630:C5:4");
	Check("form set-up: the day focused", !Focused.empty() && Focused.front() == W23dStage::Item(0x62F));
	std::vector<std::string> months;
	for (std::string const & line : sent) {
		if (line.rfind("62E:4C2:", 0) == 0) {
			months.push_back(line.substr(8));
		}
	}
	Check("form set-up: the months", months == std::vector<std::string>{"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul",
		"Aug", "Sep", "Oct", "Nov", "Dec"});
	Check("form set-up: January chosen, then 0x4A9", sent.size() >= 2 && sent[sent.size() - 2] == "62E:14E:0"
		&& sent.back() == "form:4A9:0:1");
	int const tabs = WOL::RegistrationTabs;
	Check("form: 0x4DB answers 0, not counted", WOL::New_Nick_Proc(Form, 0x4DB, 0, 0) == 0
		&& WOL::RegistrationTabs == tabs);
	Check("form: other messages and commands 0", WOL::New_Nick_Proc(Form, 0x110, 0, 0) == 0
		&& WOL::New_Nick_Proc(Form, 0x111, 0x700, 0) == 0);
	UI::DialogResult = 0;
	Check("form: cancel closes with 2", WOL::New_Nick_Proc(Form, 0x111, 2, 0) == 0);
}

void Test_Registration_Form()
{
	W23dStage::Log.clear();
	Focused.clear();
	std::intptr_t const answer = WOL::Registration_Proc(Form, 0x497, 0, 0);
	Check("registration set-up: 0", answer == 0);
	Check("registration set-up: the fields and the limits", Sent() == std::vector<std::string>{"628:4D1:1", "72C:4D1:1",
		"627:4D1:1", "5E5:4D1:1", "628:C5:9", "72C:C5:8", "627:C5:8"});
	Check("registration set-up: the nick focused", Focused == std::vector<void *>{W23dStage::Item(0x628)});
	int const tabs = WOL::RegistrationTabs;
	WOL::Registration_Proc(Form, 0x4DB, 1, 0);
	WOL::Registration_Proc(Form, 0x4DB, 0, 0);
	Check("registration: 0x4DB counted", WOL::RegistrationTabs == tabs + 2);
	Check("registration: other messages and commands 0", WOL::Registration_Proc(Form, 0x110, 0, 0) == 0
		&& WOL::Registration_Proc(Form, 0x111, 0x576, 0) == 0);
	Check("registration: cancel answers 0", WOL::Registration_Proc(Form, 0x111, 2, 0) == 0);
}

} // namespace

int main()
{
	W20wStrings::Scope strings({{"TXT_JANUARY", u"Jan"}, {"TXT_FEBRUARY", u"Feb"}, {"TXT_MARCH", u"Mar"},
		{"TXT_APRIL", u"Apr"}, {"TXT_MAY", u"May"}, {"TXT_JUNE", u"Jun"}, {"TXT_JULY", u"Jul"}, {"TXT_AUGUST", u"Aug"},
		{"TXT_SEPTEMBER", u"Sep"}, {"TXT_OCTOBER", u"Oct"}, {"TXT_NOVEMBER", u"Nov"}, {"TXT_DECEMBER", u"Dec"}});
	W23dStage::Install();
	Platform::FocusHandler = [](void * window) -> void * {
		Focused.push_back(window);
		return nullptr;
	};
	Test_New_Nick_Form();
	Test_Registration_Form();
	W23dStage::Remove();
	if (failures == 0) {
		std::printf("w24w_newnick_dialog_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
