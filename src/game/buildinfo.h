#pragma once

// The build's stamp (wave 18a): what the sync files print as "Release
// Build: <number> by <builder> - <date>". Names chosen by behavior (?):
// YRpp declares none of this. The three values are the executable's
// initialized data (the date sits behind the marker
// "Insert1Build2Date3Here4" at 0x822D40, for a tool to write over).
namespace BuildInfo {

// (?) The build number: 25 (0x19).
extern int Number; // 0x822D1C
// (?) Who built it: "gsmallwoo" in 32 bytes.
extern char Builder[0x20]; // 0x822D20
// (?) When: a Win32 FILETIME (100 ns steps since 1601-01-01, UTC),
// 0x01C16168B983CC00 (2001-10-30 17:31:36).
extern unsigned long long Time; // 0x822D5C

// (?) Time as "MM/DD/YYYY - hh:mm:ss" (month, day, year, hour, minute,
// second; "%02d/%02d/%04d - %02d:%02d:%02d") into `buffer` (a __fastcall:
// `buffer` in ECX, `size` in EDX, which is not read). The FILETIME is
// taken as it is (FileTimeToSystemTime: no time zone); `buffer` is left
// alone when it cannot be converted (its top bit set). Named by behavior.
void Date(char * buffer, int size);

// (?) Number as "%d" into `buffer` (a __fastcall; `size` is not read);
// answers `buffer`. Named by behavior.
char * Number_Text(char * buffer, int size);

// (?) Number. Named by behavior.
int Number_Value();

// (?) Builder copied into `buffer` (strncpy of 0x20 bytes whatever `size`
// says; a __fastcall); answers `buffer`. Named by behavior.
char * Builder_Name(char * buffer, int size);

// (?) The builder's initials into `buffer` (0x777B80, a __fastcall;
// three bytes): Builder's first letter, then the letter after the first
// underscore in Builder (strchr '_'), when there is one, else nothing;
// answers `buffer`. For "gsmallwoo": "g". Wave 26 (w26b13). Named by
// behavior.
char * Builder_Initials(char * buffer);

// (?) The build's tag into `buffer` (0x777BB0, a __fastcall): the
// initials (as Builder_Initials, in line), "-" and Number ("%s-%s" of
// them; sprintf, unbounded): "g-25". Answers `buffer`. Wave 26 (w26b13).
// Named by behavior.
char * Build_Tag(char * buffer);

} // namespace BuildInfo
