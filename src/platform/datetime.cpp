// The date and time shim (see platform/datetime.h).

#include "platform/datetime.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace Platform {

void (*SystemTimeHandler)(SystemTime * time) = nullptr;
int (*LocalOffsetHandler)(unsigned const * fileTime) = nullptr;
int (*DateFormatHandler)(unsigned flags, SystemTime const * time, char * out, int size) = nullptr;
int (*TimeFormatHandler)(unsigned flags, SystemTime const * time, char * out, int size) = nullptr;

namespace {

constexpr unsigned long long TicksPerSecond = 10000000ull;
constexpr unsigned long long TicksPerDay = 86400ull * TicksPerSecond;
// Days from 1 January 1601 to 1 January 1970.
constexpr long long DaysTo1970 = 134774;

bool IsLeap(int year)
{
	return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

int DaysInMonth(int year, int month)
{
	static int const days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
	return month == 2 && IsLeap(year) ? 29 : days[month - 1];
}

// Days since 1 January 1601 of a date (proleptic Gregorian).
long long DaysFrom1601(int year, int month, int day)
{
	long long const y = year - 1601;
	long long days = y * 365 + y / 4 - y / 100 + y / 400;
	for (int m = 1; m < month; ++m) {
		days += DaysInMonth(year, m);
	}
	return days + day - 1;
}

unsigned long long Join(unsigned const * fileTime)
{
	return static_cast<unsigned long long>(fileTime[0]) | static_cast<unsigned long long>(fileTime[1]) << 32;
}

void Split(unsigned long long value, unsigned * fileTime)
{
	fileTime[0] = static_cast<unsigned>(value);
	fileTime[1] = static_cast<unsigned>(value >> 32);
}

// Writes `text` with its terminator into `out` as the format calls do.
int Answer(std::string const & text, char * out, int size)
{
	int const needed = static_cast<int>(text.size()) + 1;
	if (size == 0) {
		return needed;
	}
	if (size < needed || out == nullptr) {
		return 0;
	}
	std::memcpy(out, text.c_str(), static_cast<std::size_t>(needed));
	return needed;
}

} // namespace

void Get_System_Time(SystemTime * time)
{
	if (SystemTimeHandler != nullptr) {
		SystemTimeHandler(time);
		return;
	}
	auto const now = std::chrono::system_clock::now().time_since_epoch();
	long long const ticks = std::chrono::duration_cast<std::chrono::nanoseconds>(now).count() / 100;
	unsigned fileTime[2];
	Split(static_cast<unsigned long long>(ticks) + static_cast<unsigned long long>(DaysTo1970) * TicksPerDay, fileTime);
	File_Time_To_System_Time(fileTime, time);
}

int System_Time_To_File_Time(SystemTime const * time, unsigned * fileTime)
{
	if (time->Year < 1601 || time->Year > 30827 || time->Month < 1 || time->Month > 12 || time->Day < 1
		|| time->Day > DaysInMonth(time->Year, time->Month) || time->Hour > 23 || time->Minute > 59 || time->Second > 59
		|| time->Milliseconds > 999) {
		return 0;
	}
	unsigned long long const days = static_cast<unsigned long long>(DaysFrom1601(time->Year, time->Month, time->Day));
	unsigned long long const seconds = days * 86400ull + time->Hour * 3600ull + time->Minute * 60ull + time->Second;
	Split(seconds * TicksPerSecond + time->Milliseconds * 10000ull, fileTime);
	return 1;
}

int File_Time_To_System_Time(unsigned const * fileTime, SystemTime * time)
{
	unsigned long long const value = Join(fileTime);
	if (value >= 0x8000000000000000ull) {
		return 0;
	}
	long long days = static_cast<long long>(value / TicksPerDay);
	unsigned long long const rest = value % TicksPerDay;
	// 1 January 1601 was a Monday.
	time->DayOfWeek = static_cast<unsigned short>((days + 1) % 7);
	int year = 1601;
	for (;;) {
		long long const length = IsLeap(year) ? 366 : 365;
		if (days < length) {
			break;
		}
		days -= length;
		++year;
	}
	int month = 1;
	while (days >= DaysInMonth(year, month)) {
		days -= DaysInMonth(year, month);
		++month;
	}
	time->Year = static_cast<unsigned short>(year);
	time->Month = static_cast<unsigned short>(month);
	time->Day = static_cast<unsigned short>(days + 1);
	unsigned long long const seconds = rest / TicksPerSecond;
	time->Hour = static_cast<unsigned short>(seconds / 3600);
	time->Minute = static_cast<unsigned short>(seconds / 60 % 60);
	time->Second = static_cast<unsigned short>(seconds % 60);
	time->Milliseconds = static_cast<unsigned short>(rest % TicksPerSecond / 10000);
	return 1;
}

int File_Time_To_Local_File_Time(unsigned const * fileTime, unsigned * local)
{
	long long minutes = 0;
	if (LocalOffsetHandler != nullptr) {
		minutes = LocalOffsetHandler(fileTime);
	} else {
#ifdef _WIN32
		FILETIME utc;
		FILETIME here;
		utc.dwLowDateTime = fileTime[0];
		utc.dwHighDateTime = fileTime[1];
		BOOL const ok = ::FileTimeToLocalFileTime(&utc, &here);
		local[0] = here.dwLowDateTime;
		local[1] = here.dwHighDateTime;
		return ok ? 1 : 0;
#else
		long long const seconds =
			static_cast<long long>(Join(fileTime) / TicksPerSecond) - DaysTo1970 * 86400ll;
		std::time_t const at = static_cast<std::time_t>(seconds);
		std::tm utc{};
		std::tm here{};
		if (gmtime_r(&at, &utc) != nullptr && localtime_r(&at, &here) != nullptr) {
			utc.tm_isdst = here.tm_isdst;
			minutes = static_cast<long long>(std::difftime(std::mktime(&here), std::mktime(&utc))) / 60;
		}
#endif
	}
	unsigned long long const shift = static_cast<unsigned long long>(minutes * 60) * TicksPerSecond;
	Split(Join(fileTime) + shift, local);
	return 1;
}

int Compare_File_Time(unsigned const * first, unsigned const * second)
{
	unsigned long long const a = Join(first);
	unsigned long long const b = Join(second);
	return a < b ? -1 : (a > b ? 1 : 0);
}

int Get_Date_Format(unsigned, unsigned flags, SystemTime const * time, char * out, int size)
{
	if (DateFormatHandler != nullptr) {
		return DateFormatHandler(flags, time, out, size);
	}
	char text[64];
	if (flags == 1) {
		std::snprintf(text, sizeof text, "%u/%u/%u", time->Month, time->Day, time->Year);
	} else {
		static char const * const days[7] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday",
			"Saturday"};
		static char const * const months[12] = {"January", "February", "March", "April", "May", "June", "July",
			"August", "September", "October", "November", "December"};
		std::snprintf(text, sizeof text, "%s, %s %u, %u", days[time->DayOfWeek % 7],
			months[(time->Month + 11) % 12], time->Day, time->Year);
	}
	return Answer(text, out, size);
}

int Get_Time_Format(unsigned, unsigned flags, SystemTime const * time, char * out, int size)
{
	if (TimeFormatHandler != nullptr) {
		return TimeFormatHandler(flags, time, out, size);
	}
	unsigned const hour = time->Hour % 12 == 0 ? 12u : time->Hour % 12u;
	char text[32];
	std::snprintf(text, sizeof text, "%u:%02u:%02u %s", hour, time->Minute, time->Second, time->Hour < 12 ? "AM" : "PM");
	return Answer(text, out, size);
}

} // namespace Platform
