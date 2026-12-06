// The date and time shim's Windows path (wave 28a, platform/datetime.h):
// GetSystemTime, SystemTimeToFileTime, FileTimeToSystemTime,
// FileTimeToLocalFileTime, CompareFileTime, GetDateFormatA and
// GetTimeFormatA. On Windows each default (no handler) is checked against
// what the API answers directly, with the executable's locale 0x400; on
// the host the host's computed answers. Expected values by hand
// (1 January 1601 is FILETIME 0; 2001-09-09 01:46:40.123 UTC is
// 1,000,000,000.123 seconds after 1970).
#include "platform/datetime.h"

#include <cstdio>
#include <cstring>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

Platform::SystemTime Moment()
{
	Platform::SystemTime time;
	time.Year = 2001;
	time.Month = 9;
	time.Day = 9;
	time.Hour = 13; // 01:46:40 PM, so the time's text has PM
	time.Minute = 46;
	time.Second = 40;
	time.Milliseconds = 123;
	return time;
}

void TestComputed()
{
	// The same on both: the conversions are Windows' own.
	Platform::SystemTime const time = Moment();
	unsigned fileTime[2] = {};
	Check("convert: a valid time", Platform::System_Time_To_File_Time(&time, fileTime) != 0);
	// (11,644,473,600 + 1,000,000,000 + 12 * 3,600) seconds, 123 ms, in 100 ns.
	unsigned long long const expected = (11644473600ull + 1000000000ull + 43200ull) * 10000000ull + 1230000ull;
	Check("convert: its FILETIME", fileTime[0] == static_cast<unsigned>(expected)
		&& fileTime[1] == static_cast<unsigned>(expected >> 32));
	Platform::SystemTime back;
	Check("convert: back", Platform::File_Time_To_System_Time(fileTime, &back) != 0);
	Check("convert: the same time, a Sunday", back.Year == 2001 && back.Month == 9 && back.Day == 9
		&& back.Hour == 13 && back.Minute == 46 && back.Second == 40 && back.Milliseconds == 123
		&& back.DayOfWeek == 0);
	Platform::SystemTime bad = Moment();
	bad.Month = 13;
	Check("convert: month 13 refused", Platform::System_Time_To_File_Time(&bad, fileTime) == 0);
	unsigned const zero[2] = {0, 0};
	unsigned const one[2] = {1, 0};
	unsigned const high[2] = {0, 1};
	Check("compare: before, after, the same", Platform::Compare_File_Time(zero, one) == -1
		&& Platform::Compare_File_Time(high, one) == 1 && Platform::Compare_File_Time(one, one) == 0);
	unsigned const tooLate[2] = {0, 0x80000000u};
	Check("convert: from 0x8000000000000000 refused", Platform::File_Time_To_System_Time(tooLate, &back) == 0);
}

#ifdef _WIN32

void TestWindows()
{
	SYSTEMTIME before;
	SYSTEMTIME after;
	::GetSystemTime(&before);
	Platform::SystemTime now;
	Platform::Get_System_Time(&now);
	::GetSystemTime(&after);
	FILETIME a;
	FILETIME b;
	::SystemTimeToFileTime(&before, &a);
	::SystemTimeToFileTime(&after, &b);
	unsigned mine[2] = {};
	Platform::System_Time_To_File_Time(&now, mine);
	FILETIME const shim = {mine[0], mine[1]};
	Check("now: GetSystemTime's clock", ::CompareFileTime(&a, &shim) <= 0 && ::CompareFileTime(&shim, &b) <= 0);
	Check("now: its day of the week", now.DayOfWeek == before.wDayOfWeek || now.DayOfWeek == after.wDayOfWeek);

	unsigned fileTime[2] = {};
	Platform::SystemTime const time = Moment();
	Platform::System_Time_To_File_Time(&time, fileTime);
	FILETIME const utc = {fileTime[0], fileTime[1]};
	FILETIME local;
	::FileTimeToLocalFileTime(&utc, &local);
	unsigned shimLocal[2] = {};
	Check("local: answered", Platform::File_Time_To_Local_File_Time(fileTime, shimLocal) != 0);
	Check("local: FileTimeToLocalFileTime's", shimLocal[0] == local.dwLowDateTime
		&& shimLocal[1] == local.dwHighDateTime);

	SYSTEMTIME native;
	std::memcpy(&native, &time, sizeof native);
	char shimText[128] = {};
	char direct[128] = {};
	int const length = Platform::Get_Date_Format(0x400, 1, &time, shimText, 0x80);
	int const directLength = ::GetDateFormatA(0x400, 1, &native, nullptr, direct, 0x80);
	Check("date: GetDateFormatA's short date", length == directLength && length != 0
		&& std::strcmp(shimText, direct) == 0);
	Check("date: counted only", Platform::Get_Date_Format(0x400, 1, &time, nullptr, 0) == directLength);
	Check("date: too small", Platform::Get_Date_Format(0x400, 1, &time, shimText, 2) == 0);
	int const longLength = Platform::Get_Date_Format(0x400, 2, &time, shimText, 0x80);
	Check("date: the long date", longLength == ::GetDateFormatA(0x400, 2, &native, nullptr, direct, 0x80)
		&& std::strcmp(shimText, direct) == 0);
	int const timeLength = Platform::Get_Time_Format(0x400, 0, &time, shimText, 0x80);
	Check("time: GetTimeFormatA's", timeLength == ::GetTimeFormatA(0x400, 0, &native, nullptr, direct, 0x80)
		&& timeLength != 0 && std::strcmp(shimText, direct) == 0);
}

#else

void TestHost()
{
	Platform::SystemTime const time = Moment();
	char text[64] = {};
	Check("host: the short date", Platform::Get_Date_Format(0x400, 1, &time, text, sizeof text) == 9
		&& std::strcmp(text, "9/9/2001") == 0);
	Check("host: the long date", Platform::Get_Date_Format(0x400, 0, &time, text, sizeof text) > 0
		&& std::strcmp(text, "Sunday, September 9, 2001") == 0);
	Check("host: the time", Platform::Get_Time_Format(0x400, 0, &time, text, sizeof text) > 0
		&& std::strcmp(text, "1:46:40 PM") == 0);
	Platform::SystemTime now;
	Platform::Get_System_Time(&now);
	Check("host: a time now", now.Year >= 2024 && now.Month >= 1 && now.Month <= 12);
}

#endif

} // namespace

int main()
{
	TestComputed();
#ifdef _WIN32
	TestWindows();
#else
	TestHost();
#endif
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
