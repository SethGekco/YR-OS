#pragma once

// Platform shim, not a conversion: the Win32 date and time calls the load
// and save dialog's file list makes (wave 22a): GetSystemTime (0x7E10D4),
// SystemTimeToFileTime (0x7E10FC), FileTimeToLocalFileTime (0x7E10F8),
// FileTimeToSystemTime (0x7E10F4), CompareFileTime (0x7E1100),
// GetDateFormatA (0x7E10F0) and GetTimeFormatA (0x7E10EC). A FILETIME is
// two unsigned words (low first): 100 ns steps since 1 January 1601 UTC.
// On Windows every call is the real one, unless a test installed a
// handler. On the host the conversions between a SYSTEMTIME and a
// FILETIME are computed here as Windows does them; the clock and the
// local time zone come from the host, the formats are the en-US user
// locale's (a stand-in: Windows writes the user's own locale). MERGE:
// with Platform::File_Time_Now (platform/storage.h).
namespace Platform {

// SYSTEMTIME (16 bytes).
struct SystemTime
{
	unsigned short Year = 0;         // +0x00
	unsigned short Month = 0;        // +0x02  1 to 12
	unsigned short DayOfWeek = 0;    // +0x04  0 Sunday
	unsigned short Day = 0;          // +0x06
	unsigned short Hour = 0;         // +0x08
	unsigned short Minute = 0;       // +0x0A
	unsigned short Second = 0;       // +0x0C
	unsigned short Milliseconds = 0; // +0x0E
};

// GetSystemTime: the time now (UTC) into `time`. The installed handler's
// when there is one, else the host's clock.
void Get_System_Time(SystemTime * time);
extern void (*SystemTimeHandler)(SystemTime * time);

// SystemTimeToFileTime: nonzero, with `fileTime` written, for a valid
// date and time from 1601 to 30827 (DayOfWeek is not read); 0 otherwise.
int System_Time_To_File_Time(SystemTime const * time, unsigned * fileTime);

// FileTimeToSystemTime: nonzero, with `time` written (DayOfWeek
// included), for a FILETIME below 0x8000000000000000; 0 otherwise.
int File_Time_To_System_Time(unsigned const * fileTime, SystemTime * time);

// FileTimeToLocalFileTime: the UTC `fileTime` moved into the local time
// zone (`local` may be `fileTime`); nonzero. The handler's minutes east
// of UTC when one is installed, else the host's offset at that time.
int File_Time_To_Local_File_Time(unsigned const * fileTime, unsigned * local);
extern int (*LocalOffsetHandler)(unsigned const * fileTime);

// CompareFileTime: -1, 0 or 1 as `first` is before, at or after `second`.
int Compare_File_Time(unsigned const * first, unsigned const * second);

// GetDateFormatA and GetTimeFormatA with no format string (the locale's
// own): on Windows the real calls with `locale` and `flags` (the
// executable passes 0x400, the user's locale). On the host `locale` is not
// read: the date of `time` (flags 1, DATE_SHORTDATE: "M/d/yyyy"; anything
// else the long date "dddd, MMMM d, yyyy") or its time ("h:mm:ss tt",
// flags not read), as the en-US user locale writes them, into `out` with
// its terminator: the characters written, 0 when they do not fit (nothing
// written then); a `size` of 0 only counts. The installed handler formats
// instead when there is one.
int Get_Date_Format(unsigned locale, unsigned flags, SystemTime const * time, char * out, int size);
extern int (*DateFormatHandler)(unsigned flags, SystemTime const * time, char * out, int size);
int Get_Time_Format(unsigned locale, unsigned flags, SystemTime const * time, char * out, int size);
extern int (*TimeFormatHandler)(unsigned flags, SystemTime const * time, char * out, int size);

} // namespace Platform
