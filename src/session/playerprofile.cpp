// The player's online profile (session/playerprofile.h), waves 19b and 20a.

#include "session/playerprofile.h"

#include "file/cdfileclass.h"
#include "game/initialvalues.h"
#include "ini/iniclass.h"
#include "platform/wcsstr.h"
#include "text/convert.h"
#include "text/stringtable.h"
#include "ui/wolapioptions.h"

#include <new>

namespace {

// 0x849F8C, in the game's directory (CDFileClass looks along its paths).
char const ProfileFile[] = "wolinfoMD.ini";

// The executable's source file, which the string table calls name
// (0x84A0D0; only the compiled-out debug print reads it).
char const SourceFile[] = "D:\\ra2mdpost\\WOLPersonaInformation.cpp";

// The months: the English abbreviation the file keeps (0x84A0F8 ..
// 0x849FEC) and the string table's label of the name shown (0x84A0C4 ..
// 0x849FDC), with the source lines the two functions hand the string
// table: 0x778F30 at 0x7F + 5 * month, 0x779230 at 0xBF + 3 * month for
// the test and one more for the replacement.
struct Month
{
	WideChar const * English;
	char const * Label;
};

Month const Months[12] = {
	{u"Jan", "TXT_JANUARY"},   // 0x84A0F8, 0x84A0C4
	{u"Feb", "TXT_FEBRUARY"},  // 0x84A0BC, 0x84A0AC
	{u"Mar", "TXT_MARCH"},     // 0x84A0A4, 0x84A098
	{u"Apr", "TXT_APRIL"},     // 0x84A090, 0x84A084
	{u"May", "TXT_MAY"},       // 0x84A07C, 0x84A074
	{u"Jun", "TXT_JUNE"},      // 0x84A06C, 0x84A060
	{u"Jul", "TXT_JULY"},      // 0x84A058, 0x84A04C
	{u"Aug", "TXT_AUGUST"},    // 0x84A044, 0x84A038
	{u"Sep", "TXT_SEPTEMBER"}, // 0x84A030, 0x84A020
	{u"Oct", "TXT_OCTOBER"},   // 0x84A018, 0x84A00C
	{u"Nov", "TXT_NOVEMBER"},  // 0x84A004, 0x849FF4
	{u"Dec", "TXT_DECEMBER"},  // 0x849FEC, 0x849FDC
};

// The file opened the way Load, Default and Save open it: when it is not
// there it is made (created, closed) and opened for reading, the handle
// left open until the file object goes or is closed. Whether it is there
// now.
bool Open_Profile_File(CDFileClass & file)
{
	if (!file.BufferIOFileClass::Exists(false)) { // 0x431F10
		file.RawFileClass::CreateFile();                   // 0x65D150
		file.BufferIOFileClass::Close();                   // 0x4325C0
		file.OpenEx(ProfileFile, FileAccessMode::Read);    // 0x47AF10
	}
	return file.BufferIOFileClass::Exists(false);
}

// INIClass::ReadInteger (0x5278F0) of a key given as text: the key is a
// Wstring made for the call (0x7B4630) and dropped after it.
int Read_Integer(INIClass & ini, Wstring & section, char const * keyName, int defaultValue)
{
	Wstring key(keyName);
	return ini.ReadInteger(section, key, defaultValue);
}

// INIClass::ReadString (0x528C00) into `value`, which is its own default.
void Read_String(INIClass & ini, Wstring & section, char const * keyName, Wstring & value)
{
	Wstring key(keyName);
	ini.ReadString(section, key, value, value);
}

} // namespace

// gamemd 0x779690 PlayerProfile::PlayerProfile(Wstring const &, int, bool, int, int, int, int, int, int, int, int, bool, WideWstring const &, WideWstring const &) (?)
PlayerProfile::PlayerProfile(Wstring const & server, int locale, bool localeVerified, int state, int country,
	int color, int rank, int points, int wins, int losses, int disconnects, bool matchByRes,
	WideWstring const & updateDate, WideWstring const & updateTime)
	: Changed(false), Server(server), Locale(locale), LocaleVerified(localeVerified), State(state),
	  Country(country), Color(color), Rank(rank), Points(points), Wins(wins), Losses(losses),
	  Disconnects(disconnects), MatchByRes(matchByRes),
	  UpdateTime(updateTime), // 0x7B6720, the last argument first
	  UpdateDate(updateDate)  // 0x7B6720
{
	// RefCount (+0x04) starts at 0: the pointer that takes the profile
	// counts it.
}

// The destructor and the vtable's deleting one, the same body (the
// memory is the language's part): the vtable stored, the members destroyed
// last first (UpdateDate +0x40 and UpdateTime +0x3C with 0x7B6760, Server
// +0x0C with 0x7B46F0), then the base's (0x65D660).
// gamemd 0x77A050 PlayerProfile::~PlayerProfile()
// gamemd 0x77B030 PlayerProfile::~PlayerProfile()
PlayerProfile::~PlayerProfile() = default;

// gamemd 0x778710 PlayerProfile::Default() (?)
void PlayerProfile::Default(RefCountPtr & profile)
{
	Wstring server;    // 0x7B4620
	Wstring text;
	WideWstring time;  // 0x7B66C0
	WideWstring date;
	int locale = 0;
	int country = -2;
	int color = -2;
	{
		CDFileClass file(ProfileFile); // 0x47A9D0
		if (Open_Profile_File(file)) {
			INIClass ini;
			ini.Load(file, false);           // 0x525A10
			file.BufferIOFileClass::Close(); // 0x4325C0
			Wstring & section = InitialValues::g_b73590; // 0xB73590 "_Default_"
			if (ini.GetSection(section.PeekBuffer()) != nullptr) { // 0x526810
				Read_String(ini, section, "Server", server);      // 0x849F84
				locale = Read_Integer(ini, section, "Locale", 0); // 0x849F7C
				country = Read_Integer(ini, section, "Country", -2); // 0x824D4C
				color = Read_Integer(ini, section, "Color", -2);     // 0x81B138
				Read_String(ini, section, "UpdateTime", text);    // 0x849F70
				Localize_Months(text, time);                      // 0x778F30
				// Freed, so that it is the next key's empty default.
				text.ReleaseBuffer();                             // 0x7B5340
				Read_String(ini, section, "UpdateDate", text);    // 0x849F64
				date.Set(CharToWideRing(text.PeekBuffer()));      // 0x735120, 0x7B7600
			}
		}
	}
	// operator new (0x7C8E17) may answer null: the constructor is skipped
	// and the pointer is then null.
	auto * const made = new (std::nothrow) PlayerProfile(server, locale, false, 0, country, color, -1, -1, -1, -1, -1,
		true, date, time); // 0x779690
	// The executable constructs the result in place (0x65D430, the
	// rc_ptr<PlayerProfile> vtable 0x7F3F44); here the caller's pointer is
	// assigned.
	profile.Assign(made); // 0x65D480
}

// gamemd 0x778A20 PlayerProfile::Load(Wstring const &) (?)
void PlayerProfile::Load(RefCountPtr & profile, Wstring const & name)
{
	CDFileClass file(ProfileFile); // 0x47A9D0
	if (!Open_Profile_File(file)) {
		Default(profile); // 0x778710
		return;
	}
	INIClass ini;
	ini.Load(file, false);           // 0x525A10
	file.BufferIOFileClass::Close(); // 0x4325C0
	Wstring section(name);           // 0x7B4690
	section.ToLower();               // 0x7B5B30
	if (ini.GetSection(section.PeekBuffer()) == nullptr) { // 0x526810
		Default(profile);
		return;
	}
	Wstring server;
	Read_String(ini, section, "Server", server);                  // 0x528C00; 0x849F84
	int const locale = Read_Integer(ini, section, "Locale", 0);   // 0x5278F0; 0x849F7C
	bool const verified = ini.ReadBool(section.PeekBuffer(), "LocaleVerified", false); // 0x5295F0; 0x849FCC
	int const country = Read_Integer(ini, section, "Country", -2);     // 0x824D4C
	int const color = Read_Integer(ini, section, "Color", -2);         // 0x81B138
	int const rank = Read_Integer(ini, section, "Rank", -1);           // 0x849FC4
	int const points = Read_Integer(ini, section, "Points", -1);       // 0x8439A8
	int const wins = Read_Integer(ini, section, "Wins", -1);           // 0x849FBC
	int const losses = Read_Integer(ini, section, "Losses", -1);       // 0x849FB4
	int const disconnects = Read_Integer(ini, section, "Disconnects", -1); // 0x849FA8
	bool const matchByRes = ini.ReadBool(section.PeekBuffer(), "MatchByRes", true); // 0x849F9C
	Wstring text;
	WideWstring time;
	Read_String(ini, section, "UpdateTime", text); // 0x849F70
	Localize_Months(text, time);                   // 0x778F30
	text.ReleaseBuffer();                          // 0x7B5340, see Default
	WideWstring date;
	Read_String(ini, section, "UpdateDate", text); // 0x849F64
	date.Set(CharToWideRing(text.PeekBuffer()));   // 0x735120, 0x7B7600
	// +0x18: 1 for a verified locale, 3 for one not (neg, sbb, and ~1,
	// add 3).
	auto * const made = new (std::nothrow) PlayerProfile(server, locale, verified, verified ? 1 : 3, country, color, rank,
		points, wins, losses, disconnects, matchByRes, date, time); // see Default
	profile.Assign(made); // 0x65D430, 0x65D480; see Default
}

// gamemd 0x77A080 PlayerProfile::Save(Wstring const &) (?)
void PlayerProfile::Save(Wstring const & name)
{
	// Quirk kept: the options are read from the registry before Changed is
	// looked at, on every call.
	WOLAPIOptions options; // Options 0, IsRead false
	options.Read();        // 0x5175F0
	if (!Changed) {        // +0x08
		return;
	}
	Wstring section(name); // 0x7B4690
	if (name.Length() == 0) { // 0x7B54B0
		section = InitialValues::g_b73590; // 0x7B4940; "_Default_"
	} else {
		section.ToLower(); // 0x7B5B30
		if (!options.IsBit1Clear()) { // 0x5176B0
			return;
		}
	}
	CDFileClass file(ProfileFile); // 0x47A9D0
	if (!Open_Profile_File(file)) {
		return;
	}
	INIClass ini;
	// Not closed after the load here. Quirk kept: a file just made is
	// still open for reading, so INIClass::Save writes through that
	// handle and nothing reaches the file, and Changed is cleared all the
	// same (w20a_profile_test shows it with the converted file classes).
	ini.Load(file, false); // 0x525A10
	auto write_integer = [&ini, &section](char const * keyName, int value) {
		Wstring key(keyName);
		ini.WriteInteger(section, key, value, 0); // 0x527640, decimal
	};
	auto write_bool = [&ini, &section](char const * keyName, bool value) {
		Wstring key(keyName);
		ini.WriteBool(section, key, value); // 0x5295A0
	};
	auto write_string = [&ini, &section](char const * keyName, Wstring & value) {
		Wstring key(keyName);
		ini.WriteString(section, key, value); // 0x5289E0
	};
	write_string("Server", Server);                 // +0x0C
	write_integer("Locale", Locale);                // +0x10
	write_bool("LocaleVerified", LocaleVerified);   // +0x14
	write_integer("Country", Country);              // +0x1C
	write_integer("Color", Color);                  // +0x20
	write_integer("Rank", Rank);                    // +0x24
	write_integer("Points", Points);                // +0x28
	write_integer("Wins", Wins);                    // +0x2C
	write_integer("Losses", Losses);                // +0x30
	write_integer("Disconnects", Disconnects);      // +0x34
	write_bool("MatchByRes", MatchByRes);           // +0x38
	Wstring text;                                   // 0x7B4620
	Unlocalize_Months(UpdateTime, text);            // 0x779230; +0x3C
	write_string("UpdateTime", text);
	text.ReleaseBuffer();                           // 0x7B5340
	text.Set(WideToCharRing(UpdateDate.PeekBuffer())); // 0x7B7140, 0x7350C0, 0x7B5A40; +0x40
	write_string("UpdateDate", text);
	ini.Save(file);                  // 0x526420
	file.BufferIOFileClass::Close(); // 0x4325C0
	Changed = false;                 // +0x08
}

// gamemd 0x778F30 PlayerProfile::Localize_Months(Wstring const &, WideWstring &) (?)
void PlayerProfile::Localize_Months(Wstring const & text, WideWstring & out)
{
	// The non-const PeekBuffer (0x7B5440) in the executable; the text is
	// not changed.
	out.Set(CharToWideRing(text.PeekBuffer())); // 0x735120, 0x7B7600
	for (int month = 0; month < 12; ++month) {
		if (Platform_Wcsstr(out.PeekBuffer(), Months[month].English) != nullptr) { // 0x7B7100, 0x7CC682
			WideChar const * const shown = StringTable::LoadString(Months[month].Label, nullptr, SourceFile,
				0x7F + 5 * month); // 0x734E60
			out.ReplaceAll(Months[month].English, shown); // 0x7B73F0
			return; // only the first month found
		}
	}
}

// gamemd 0x779230 PlayerProfile::Unlocalize_Months(WideWstring const &, Wstring &) (?)
void PlayerProfile::Unlocalize_Months(WideWstring const & text, Wstring & out)
{
	WideWstring copy;            // 0x7B66C0
	copy.Set(text.PeekBuffer()); // 0x7B7140, 0x7B7600
	for (int month = 0; month < 12; ++month) {
		// Quirk kept: every month is tried (a name changed back can match
		// a later month's name), and the name is asked of the string
		// table twice, for the test and for the replacement.
		WideChar const * const shown = StringTable::LoadString(Months[month].Label, nullptr, SourceFile,
			0xBF + 3 * month); // 0x734E60
		if (Platform_Wcsstr(copy.PeekBuffer(), shown) != nullptr) { // 0x7B7100, 0x7CC682
			copy.ReplaceAll(StringTable::LoadString(Months[month].Label, nullptr, SourceFile, 0xC0 + 3 * month),
				Months[month].English); // 0x7B73F0
		}
	}
	out.Set(WideToCharRing(copy.PeekBuffer())); // 0x7B7100, 0x7350C0, 0x7B5A40
}

// gamemd 0x77A870 PlayerProfile::Add_Wins(int) (?)
void PlayerProfile::Add_Wins(int count)
{
	if (Wins != -1) { // +0x2C
		Changed = true; // +0x08
		Wins += count;
	}
}

// gamemd 0x77A890 PlayerProfile::Add_Losses(int) (?)
void PlayerProfile::Add_Losses(int count)
{
	if (Losses != -1) { // +0x30
		Changed = true;
		Losses += count;
	}
}

// gamemd 0x77A8B0 PlayerProfile::Add_Disconnects(int) (?)
void PlayerProfile::Add_Disconnects(int count)
{
	if (Disconnects != -1) { // +0x34
		Changed = true;
		Disconnects += count;
	}
}

// gamemd 0x779650 PlayerProfile::Widen(Wstring const &, WideWstring &) (?)
void PlayerProfile::Widen(Wstring const & text, WideWstring & out)
{
	out.Set(CharToWideRing(text.PeekBuffer())); // 0x7B5440, 0x735120, 0x7B7600
}

// gamemd 0x779670 PlayerProfile::Narrow(WideWstring const &, Wstring &) (?)
void PlayerProfile::Narrow(WideWstring const & text, Wstring & out)
{
	out.Set(WideToCharRing(text.PeekBuffer())); // 0x7B7140, 0x7350C0, 0x7B5A40
}
