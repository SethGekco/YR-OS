#pragma once

// The new nick from the log-in dialog (wave 24w, WOL pass, fork L1).

#include "platform/systemcall.h"
#include <cstdint>

namespace WOL {

// (?) The new-nick form's fields as its procedure read them at OK
// (New_Nick_Proc, 0x78E230): the month's place in the months (0 for
// January; 0 too without the combo box; a text matching no month leaves
// it), the day and the year (atol of the fields' texts; left without the
// field) and the newsletter box's check (0 without it). Named by
// behavior.
extern int NewNickMonth;      // 0xB73A1C
extern int NewNickDay;        // 0xB73AB8
extern int NewNickYear;       // 0xB7782C
extern int NewNickNewsletter; // 0xB76228

// (?) The registration form's "share my information" check (control
// 0x66B of form 0xF4, 0 without it) as Registration_Proc read it at OK.
// Named by behavior.
extern int NewNickShareInfo; // 0xB76C20

// (?) The answer to the new nick (RequestNewNick): New_Nick ends when it
// is not negative. Written by the net utility sink's OnNewNick
// (wol/sinknetutil.cpp); 0 at the start. Named by behavior.
extern int NewNickResult; // 0xB77DF0

// (?) A count of the registration form's 0x4DB messages (the focus passed
// on). Named by behavior.
extern int RegistrationTabs; // 0xB77E90

// (?) The new-nick flow the log-in dialog's "new" button (0x6EA) runs
// (0x788B00, __fastcall on the log-in dialog). The log-in dialog slides
// out (DrawCampaignMenuTransition, closing), the frame is drawn, the
// events reset, WOL:NewAccountFetch shown waiting (bit 0x80) and the
// update check asked of the chat object (RequestServerList with
// ProductSKU, 0x10001, "TibSun", "TibPass99", 0x23), waited for (100 ms
// at a time with the pump between) until event 0 or 1; the waiting dialog
// closed and the top dialog's 0x540 focused. On 0 the log-in dialog is
// shown again (SW_SHOW, its control image dropped) and nothing else.
// Otherwise the new-nick form (0xE7, New_Nick_Proc, the new-nick art)
// runs with the month (from 1), the day and the year (blank when not
// positive), the e-mail and the newsletter check of the last try, the
// log-in dialog hidden. Cancelled: the log-in dialog shown (SW_SHOWNORMAL
// then SW_SHOW), its image dropped, the art released, the end. At OK, a
// month below 1 is TXT_INVALID_MONTH; with day, year and an e-mail of six
// characters or more the age is checked (RequestAgeCheck, waited for with
// WOL:RequestingNickname, bit 0x100): no years (AgeCheckYears negative)
// is TXT_REQUIRED_FIELD for AgeCheckResult 0x80040100, TXT_CANT_CONNECT
// otherwise; under 13 without consent TXT_CONSENT_REQUIRED (yes/no) and
// on yes the consent form opened in the browser
// (http://apiregister.westwood.com/consent_form/index_<SKUByte>.html);
// both start the form again. Otherwise, or when the request fails
// (TXT_CANT_CONNECT), the registration form runs: 0xE6 under 13, 0xF3 to
// 17 (with the parent's e-mail), 0xF4 from 18 (with the share check;
// Registration_Proc, the registration art) with the nick, the parent's
// e-mail and both passwords of the last try. Cancelled: the new-nick form
// again. A password unlike its repeat is TXT_PASSWORD_VERIFY, one not of
// 8 characters TXT_PASSWORD_TOO_SHORT (the registration form again);
// then RequestNewNick (nick, password, e-mail, parent's e-mail,
// newsletter, share): a failure is TXT_CANT_CONNECT and the end, else
// TXT_REQ_NICK waited for (bit 0x100) and with NewNickResult not
// negative the end, the registration form again otherwise. The end: the
// log-in dialog shown (SW_SHOW), its image dropped, the registration art
// released. Without the day, the year or the e-mail the form's error is,
// in order, TXT_INVALID_MONTH for a month of 12 or more (December
// included), TXT_INVALID_DAY outside 1 to 31, TXT_INVALID_YEAR,
// TXT_INVALID_EMAIL under six characters, else TXT_REQUIRED_FIELD (never
// reached). Each
// message is NetShare's box (kind 0, the online pump). Named by behavior.
void New_Nick(void * dialog);

// (?) The new-nick form's procedure (0x78E230, a __stdcall DLGPROC
// outside the ledger). 0x497 sets the form up: the e-mail field sent
// 0x4D1 (1), the day limited to 2 characters and the year to 4 (EM_LIMITTEXT),
// the day focused, the months TXT_JANUARY to TXT_DECEMBER added to the
// combo box (0x4C2, after ClearComboBox), January selected, the form sent
// 0x4A9 (1). OK reads the fields (the e-mail into InitialValues::g_b76e34,
// the month's text into g_b73b30 and its place into NewNickMonth, the
// day's and year's texts into g_b7622c and g_b76908 and their numbers,
// the newsletter check) and closes the form with 1; Cancel closes it
// with 2; 0x576 opens http://privacypolicy.westwood.com (asked first).
// WM_PAINT paints (Paint, RunPendingFadeOut, ValidateRect); WM_DRAWITEM
// draws the item (1); 0x4DB passes the focus on from lParam
// (Focus_Next_Tab_Item, wParam not 0 backwards). 0 otherwise. Named by
// behavior.
std::intptr_t OPENYR_CALLBACK New_Nick_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The registration forms' procedure (0x78E950, a __stdcall DLGPROC
// outside the ledger). 0x497: the nick, password, repeat and parent's
// e-mail fields sent 0x4D1 (1), the nick limited to 9 characters and the
// passwords to 8, the nick focused. OK reads the nick, the password and
// its repeat (InitialValues::g_b77794, g_b778f4, g_b778fc), in form 0xF3
// the parent's e-mail (g_b765ec), in 0xF4 the share check
// (NewNickShareInfo, 0 first), and closes the form with 1; Cancel with 2.
// WM_PAINT and WM_DRAWITEM as New_Nick_Proc's; 0x4DB counts
// RegistrationTabs and passes the focus on. 0 otherwise. Named by
// behavior.
std::intptr_t OPENYR_CALLBACK Registration_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

} // namespace WOL
