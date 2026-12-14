#include "library/gamma2.h"

#include "convert/colorscheme.h"
#include "game/fatal.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "messagelist/messagelistclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "text/stringtable.h"

// Not game functions: library Gamma 2, Ares 0.2; gamma2.h.

namespace Library {
namespace Gamma2 {

namespace {

bool DebugKeysEnabled = true; // [GlobalControls] DebugKeysEnabled=

} // namespace

void Read_Debug_Keys(CCINIClass * ini)
{
	if (ini == nullptr || ini != CCINIClass::INI_Rules) {
		return;
	}
	DebugKeysEnabled = ini->ReadBool("GlobalControls", "DebugKeysEnabled", DebugKeysEnabled);
}

bool Debug_Key_Refused(WideChar const * name)
{
	if (!In_Series() || DebugKeysEnabled) {
		return false;
	}
	// TXT_COMMAND_DISABLED with its one %s as the command's name.
	WideChar const * const form = StringTable::LoadString("TXT_COMMAND_DISABLED", nullptr, "gamma2ui.cpp", 0);
	WideChar text[0x100];
	int length = 0;
	int const room = static_cast<int>(sizeof(text) / sizeof(text[0])) - 1;
	bool named = false;
	for (WideChar const * at = form; at != nullptr && *at != 0 && length < room; ++at) {
		if (!named && at[0] == u'%' && at[1] == u's') {
			named = true;
			for (WideChar const * piece = name; piece != nullptr && *piece != 0 && length < room; ++piece) {
				text[length++] = *piece;
			}
			++at;
			continue;
		}
		text[length++] = *at;
	}
	text[length] = 0;
	// White; LightGrey (the neutral house's) without it.
	int scheme = ColorScheme::FindIndex("White", 0x35);
	if (scheme < 0) {
		scheme = ColorScheme::FindIndex("LightGrey", 0x35);
	}
	if (scheme < 0) {
		scheme = 0;
	}
	int const timeout = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MessageDelay, 900.0));
	MessageListClass::Instance.AddMessage(nullptr, 0, text, scheme, 0x4046, timeout, false);
	return true;
}

bool Blank_Text(WideChar const * text)
{
	if (!In_Series()) {
		return false;
	}
	for (WideChar const * at = text; at != nullptr && *at != 0; ++at) {
		if (*at != u' ' && *at != u'\t') {
			return false;
		}
	}
	return true;
}

void Strict_Error(char const * section, char const * key, char const * value)
{
	if (!In_Series() || !Gamma1::Strict_Switch()) {
		return;
	}
	Fatal("-STRICT: [%s] %s=%s cannot be parsed.", section != nullptr ? section : "", key != nullptr ? key : "",
		value != nullptr ? value : "");
}

void Reset_Debug_Keys()
{
	DebugKeysEnabled = true;
}

} // namespace Gamma2
} // namespace Library
