// The build's stamp (wave 18a).
#include "game/buildinfo.h"

#include <cstdio>
#include <cstring>

namespace BuildInfo {

int Number = 0x19;                           // the executable's data
char Builder[0x20] = "gsmallwoo";            // the executable's data
unsigned long long Time = 0x01C16168B983CC00ull; // the executable's data

namespace {

// Platform shim, not a conversion: FileTimeToSystemTime (0x7E10F4) for
// the fields the date prints. False for a time with its top bit set (the
// API's failure); the proleptic Gregorian calendar from 1601-01-01.
struct SystemTime
{
	int Year;
	int Month;
	int Day;
	int Hour;
	int Minute;
	int Second;
};

bool FileTimeToSystemTime(unsigned long long time, SystemTime * out)
{
	if ((time >> 63) != 0) {
		return false;
	}
	unsigned long long const seconds = time / 10000000ull;
	long long const days = static_cast<long long>(seconds / 86400ull);
	unsigned const ofDay = static_cast<unsigned>(seconds % 86400ull);
	out->Hour = static_cast<int>(ofDay / 3600);
	out->Minute = static_cast<int>(ofDay / 60 % 60);
	out->Second = static_cast<int>(ofDay % 60);
	// Days to a civil date: the count shifted to start on 0000-03-01
	// (1601-01-01 is 584,694 days after it), then 400-year eras.
	long long const z = days + 584694;
	long long const era = z / 146097;
	long long const ofEra = z - era * 146097;
	long long const yearOfEra = (ofEra - ofEra / 1460 + ofEra / 36524 - ofEra / 146096) / 365;
	long long const dayOfYear = ofEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100);
	long long const shifted = (5 * dayOfYear + 2) / 153;
	out->Day = static_cast<int>(dayOfYear - (153 * shifted + 2) / 5 + 1);
	out->Month = static_cast<int>(shifted < 10 ? shifted + 3 : shifted - 9);
	out->Year = static_cast<int>(yearOfEra + era * 400 + (out->Month <= 2 ? 1 : 0));
	return true;
}

} // namespace

// gamemd 0x777AC0 BuildInfo::Date(char *, int) (?)
void Date(char * buffer, int /*size*/)
{
	SystemTime time{};
	if (FileTimeToSystemTime(Time, &time)) { // 0x822D5C
		std::sprintf(buffer, "%02d/%02d/%04d - %02d:%02d:%02d", time.Month, time.Day, time.Year, time.Hour,
			time.Minute, time.Second); // 0x7C8EF4; 0x849F20
	}
}

// gamemd 0x777B30 BuildInfo::Number_Text(char *, int) (?)
char * Number_Text(char * buffer, int /*size*/)
{
	std::sprintf(buffer, "%d", Number); // 0x817F6C
	return buffer;
}

// gamemd 0x777B50 BuildInfo::Number_Value() (?)
int Number_Value()
{
	return Number;
}

// gamemd 0x777B60 BuildInfo::Builder_Name(char *, int) (?)
char * Builder_Name(char * buffer, int /*size*/)
{
	std::strncpy(buffer, Builder, 0x20); // 0x7C91D0
	return buffer;
}

// gamemd 0x777B80 BuildInfo::Builder_Initials(char *) (?)
char * Builder_Initials(char * buffer)
{
	buffer[0] = Builder[0]; // 0x822D20
	buffer[1] = 0;
	buffer[2] = 0;
	char const * const underscore = std::strchr(Builder, '_'); // 0x7CAF30
	if (underscore != nullptr) {
		buffer[1] = underscore[1];
	}
	return buffer;
}

// gamemd 0x777BB0 BuildInfo::Build_Tag(char *) (?)
char * Build_Tag(char * buffer)
{
	char number[0x80];
	std::sprintf(number, "%d", Number); // 0x7C8EF4; 0x817F6C, 0x822D1C
	char initials[4]; // the stack's three bytes (and one unused)
	initials[0] = Builder[0];
	initials[1] = 0;
	initials[2] = 0;
	char const * const underscore = std::strchr(Builder, '_');
	if (underscore != nullptr) {
		initials[1] = underscore[1];
	}
	std::sprintf(buffer, "%s-%s", initials, number); // 0x849F40
	return buffer;
}

} // namespace BuildInfo
