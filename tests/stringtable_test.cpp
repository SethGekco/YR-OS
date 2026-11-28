// VERIFIES 0x734E60
// VERIFIES 0x734D30
// VERIFIES 0x734FD0
// VERIFIES 0x734E60 (StringTable::LoadString), 0x734D30 (StringTable::Unload)
// and 0x734FD0 (StringTable::GetIsLoaded) on a string table built in memory.
// Expected values worked out by hand from the pseudocode.
#include "runtime/fixes.h"
#include "text/stringtable.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool WideEquals(WideChar const * text, char16_t const * expected)
{
	for (; *text == *expected; ++text, ++expected) {
		if (*text == 0) {
			return true;
		}
	}
	return false;
}

WideChar * WideCopy(char16_t const * text)
{
	std::size_t n = 0;
	while (text[n] != 0) {
		++n;
	}
	WideChar * copy = new WideChar[n + 1];
	for (std::size_t i = 0; i <= n; ++i) {
		copy[i] = text[i];
	}
	return copy;
}

char * NarrowCopy(char const * text)
{
	char * copy = new char[std::strlen(text) + 1];
	std::strcpy(copy, text);
	return copy;
}

void SetLabel(CSFLabel & label, char const * name, int index)
{
	std::memset(&label, 0, sizeof(label));
	std::strcpy(label.Name, name);
	label.NumValues = 1;
	label.FirstValueIndex = index;
}

} // namespace

int main()
{
	char * extra = reinterpret_cast<char *>(0x1);

	// Not loaded: the fatal text, and the extra value is cleared.
	Check("not loaded -> fatal text",
		WideEquals(StringTable::LoadString("GUI:OK", &extra, "test", 1), StringTable::FatalText));
	Check("not loaded clears extra", extra == nullptr);
	Check("not loaded flag", !StringTable::GetIsLoaded());

	// A table of four labels in _stricmp order (the loader sorts them).
	CSFLabel * labels = new CSFLabel[4];
	SetLabel(labels[0], "GUI:Cancel", 0);
	SetLabel(labels[1], "GUI:OK", 1);
	SetLabel(labels[2], "Name:E1", 2);
	SetLabel(labels[3], "TXT_ABOUT", 3);
	WideChar ** values = new WideChar *[4];
	values[0] = WideCopy(u"Cancel");
	values[1] = WideCopy(u"OK");
	values[2] = WideCopy(u"GI");
	values[3] = WideCopy(u"About");
	char ** extras = new char *[4];
	extras[0] = nullptr;
	extras[1] = nullptr;
	extras[2] = NarrowCopy("GIVoice");
	extras[3] = nullptr;
	StringTable::Labels = labels;
	StringTable::Values = values;
	StringTable::ExtraValues = extras;
	StringTable::LabelCount = 4;
	StringTable::ValueCount = 4;
	StringTable::MaxLabelLen = 10;
	StringTable::IsLoaded = true;
	Check("loaded flag", StringTable::GetIsLoaded());

	Check("exact label", StringTable::LoadString("GUI:OK", nullptr, "test", 2) == values[1]);
	Check("case-insensitive label", StringTable::LoadString("gui:ok", nullptr, "test", 3) == values[1]);
	Check("first label", StringTable::LoadString("GUI:CANCEL", nullptr, "test", 4) == values[0]);
	Check("last label", StringTable::LoadString("txt_about", nullptr, "test", 5) == values[3]);

	extra = reinterpret_cast<char *>(0x1);
	Check("extra value handed out", StringTable::LoadString("Name:E1", &extra, "test", 6) == values[2]);
	Check("extra value is the table's", extra == extras[2]);
	Check("no extra value -> null", StringTable::LoadString("GUI:OK", &extra, "test", 7) == values[1] && extra == nullptr);

	// Missing labels are made up and chained.
	extra = reinterpret_cast<char *>(0x1);
	WideChar const * missing = StringTable::LoadString("Nope", &extra, "test", 8);
	Check("missing text", WideEquals(missing, u"MISSING:'Nope'"));
	Check("missing clears extra", extra == nullptr);
	Check("missing chained", StringTable::LastLoadedString != nullptr
		&& StringTable::LastLoadedString->Text == missing
		&& StringTable::LastLoadedString->PreviousEntry == nullptr);
	CSFString * first = StringTable::LastLoadedString;
	WideChar const * missing2 = StringTable::LoadString("GUI:Nothing", nullptr, "test", 9);
	Check("second missing text", WideEquals(missing2, u"MISSING:'GUI:Nothing'"));
	Check("second missing chained before the first",
		StringTable::LastLoadedString->Text == missing2 && StringTable::LastLoadedString->PreviousEntry == first);
	Check("missing is not case folded", WideEquals(StringTable::LoadString("nope", nullptr, "test", 10), u"MISSING:'nope'"));
	// A high byte widens as the C locale does.
	Check("high byte widened", StringTable::LoadString("\xE9", nullptr, "test", 11)[9] == 0xE9);
	if constexpr (Fixes::Enabled) {
		// A label too long for the block is cut (FIX
		// StringTableMissingLabelBound: the executable writes past it).
		char longLabel[300];
		std::memset(longLabel, 'a', sizeof(longLabel) - 1);
		longLabel[sizeof(longLabel) - 1] = 0;
		WideChar const * cut = StringTable::LoadString(longLabel, nullptr, "test", 12);
		std::size_t cutLength = 0;
		while (cut[cutLength] != 0) {
			++cutLength;
		}
		Check("long label cut to the block", cutLength == 0x101 && cut[0x100] == u'\'');
	}

	// Unload frees everything and leaves the counts.
	StringTable::Unload();
	Check("unload clears labels", StringTable::Labels == nullptr);
	Check("unload clears values", StringTable::Values == nullptr && StringTable::ExtraValues == nullptr);
	Check("unload clears missing chain", StringTable::LastLoadedString == nullptr);
	Check("unload clears flag", !StringTable::IsLoaded && !StringTable::GetIsLoaded());
	Check("unload keeps counts", StringTable::LabelCount == 4 && StringTable::ValueCount == 4 && StringTable::MaxLabelLen == 10);
	Check("after unload -> fatal text",
		WideEquals(StringTable::LoadString("GUI:OK", nullptr, "test", 13), StringTable::FatalText));
	// Unloading again is harmless.
	StringTable::Unload();

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
