#pragma once

// A movie's subtitles (wave 16v, the upper range's 0x6C9900 .. 0x6CABA0):
// the lines subtitlemd.txt gives the movie, each shown from its time for
// its duration, drawn onto a picture of their own (640 x 255, two bytes a
// pixel) that the movie players copy under the frames, or handed to a
// callback instead (the sidebar's movies put them in the message list).
// SubTitle is the executable's RTTI name for a line (the vectors of them,
// 0x7F3F6C and 0x7F3F8C); MovieSubtitles and SubtitleParser are named by
// behavior.
//
// subtitlemd.txt is UTF-16LE with a byte-order mark. A movie's entry is
// the lines between `BeginMovie <name>` and `EndMovie` (keywords and the
// name compared ignoring case; the name without its path and extension),
// one line of the form `<Time=hh:mm:ss:ff, Duration=..., Position=row:
// Left|Right|Center, Color=r:g:b, Text="...">` each. Empty lines and lines
// starting with ';' are skipped. Times are in 1/60 s (ff is hundredths).

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

class Straw;
class Surface;

// One subtitle line, 0x18 bytes (no vtable).
class SubTitle
{
public:
	// How a line is placed across the picture (+0x10).
	enum Alignment : int
	{
		Left = 0,
		Right = 1,
		Center = 2,
	};

	SubTitle();
	~SubTitle();

	SubTitle(SubTitle const &) = delete;
	SubTitle & operator=(SubTitle const &) = delete;

	// (?) Color from the low bytes of the three: 0xRRGGBB.
	void SetColor(int red, int green, int blue);

	// (?) The old text freed (and forgotten); then a copy of `text`, none
	// for null (or when the copy cannot be allocated).
	void SetText(WideChar const * text);

	unsigned Time = 0;          // +0x00  when it shows, in 1/60 s
	unsigned Duration = 0x4B0;  // +0x04  how long, in 1/60 s (20 s)
	unsigned Color = 0xFFFFFF;  // +0x08  0xRRGGBB
	int Row = 15;               // +0x0C  the text line of the picture, from 1
	int Align = Center;         // +0x10  an Alignment
	WideChar * Text = nullptr;  // +0x14  owned (operator new)
};

// The callback a movie's subtitles call with each line due instead of
// drawing it (a __fastcall in the executable: the line in ECX).
using SubtitleCallback = void (*)(SubTitle const * line);

class MovieSubtitles
{
public:
	// gamemd 0x6C9AC0 MovieSubtitles::MovieSubtitles() (?)
	// The executable's constructor zeroes +0x00 .. +0x20 and leaves
	// Previous (+0x24) as the allocation had it; zero here (the
	// initializers below). Load holds it in line.
	MovieSubtitles() = default;
	MovieSubtitles(MovieSubtitles const &) = delete;
	MovieSubtitles & operator=(MovieSubtitles const &) = delete;

	// (?) The subtitles of the movie `name` (a __fastcall, the name in
	// ECX): null for a null or empty name or when the object cannot be
	// allocated. Otherwise a new object (operator new, 0x34 bytes; the
	// caller frees it with Free and operator delete) with no lines, line
	// or callback; when subtitlemd.txt has lines for the movie (LoadFile
	// with the name's file name, _splitpath) they are its Lines and its
	// Picture is a new 640 x 255 BSurface filled with 0. The object comes
	// back also when there are none (Lines null).
	static MovieSubtitles * Load(char const * name);

	// (?) The lines (each SubTitle destroyed and freed, then the vector
	// deleted) and the picture deleted; the pointers are left as they
	// were (the object itself is not freed).
	void Free();

	// (?) Lines read from subtitlemd.txt for the movie `name` (a file
	// name without path or extension): false for a null or empty name or
	// when the file does not exist (Lines untouched); otherwise Lines is
	// what SubtitleParser::FindMovie answers and the answer is whether
	// that is not null.
	bool LoadFile(char const * name);

	// (?) The lines due at `time` (1/60 s, compared unsigned) shown in
	// turn, each becoming CurrentLine: handed to the callback, or drawn
	// (DrawLine) when there is none. Then a current line whose time is
	// over is dropped; without a callback its place on the picture is
	// filled with 0 and becomes Previous (Drawn emptied). True when the
	// picture changed; false without lines.
	bool Update(unsigned time);

	// (?) Back to the first line, none current.
	void Rewind();

	// (?) The callback that receives the lines instead of the picture.
	void SetCallback(SubtitleCallback callback);

	// (?) `line` drawn onto the picture (nothing without one): the old
	// line's place filled with 0; the text in the line's colour
	// (packed for the display's 16-bit format) with BitFont::Instance,
	// bounded by the picture, at the line's row and placed left, right
	// or centred. Drawn becomes the text's rectangle, Previous the old
	// one.
	void DrawLine(SubTitle const * line);

	DynamicVectorClass<SubTitle *> * Lines = nullptr; // +0x00  null: no lines
	int NextLine = 0;                                 // +0x04  the index of the next line to show
	SubTitle * CurrentLine = nullptr;                 // +0x08  the line shown
	SubtitleCallback Callback = nullptr;              // +0x0C  called instead of drawing
	Surface * Picture = nullptr;                      // +0x10  a BSurface; the line drawn
	RectangleStruct Drawn{0, 0, 0, 0};                // +0x14  the part of Picture that holds the line
	RectangleStruct Previous{0, 0, 0, 0};             // +0x24  the part the line before held (to erase)
};

// (?) Reads subtitlemd.txt through a straw (0x808 bytes, a local of
// MovieSubtitles::LoadFile). Named by behavior.
class SubtitleParser
{
public:
	// The units of one line read (ReadLine's limit).
	static constexpr int LineLength = 0x400;

	// (?) Reads from `input`: the first two bytes are taken (a file that
	// does not start with the UTF-16 mark 0xFEFF is logged, dropped, and
	// read on). The line count starts at 0.
	explicit SubtitleParser(Straw * input);

	SubtitleParser(SubtitleParser const &) = delete;
	SubtitleParser & operator=(SubtitleParser const &) = delete;

	// (?) A __fastcall (the straw in ECX, the buffer in EDX): up to `max`
	// UTF-16 units of one line into `buffer`, '\r' dropped, ended by
	// '\n' (not kept) or by `max` units; then a terminator at the end
	// (so `buffer` holds max + 1 units). True at the end of the input
	// (a short read), with what was read so far.
	static bool ReadLine(Straw * input, WideChar * buffer, int max);

	// (?) The entry of the movie `name`: the lines after its BeginMovie
	// line up to EndMovie, each made a SubTitle (ParseLine) and kept
	// when it parses; null when the input ends before the entry, or when
	// the entry has no line that parsed (the vector is deleted).
	DynamicVectorClass<SubTitle *> * FindMovie(char const * name);

	// (?) `text` (the inside of a line's <...>, cut in place) read as
	// `key=value` pairs separated by ',' or ' ' (a quoted value may hold
	// both), each known key given to its reader: Time, Duration,
	// Position, Color, Text (ignoring case; others are skipped). False
	// (logged, dropped) for a pair without '=', an unmatched quote or an
	// empty key; true when the text is used up.
	bool ParseLine(WideChar * text, SubTitle * line);

	// (?) A __fastcall (the text in ECX): "hh:mm:ss:ff" in 1/60 s:
	// ((h * 60 + m) * 60 + s) * 60 + ff * 60 / 100, unsigned (the first
	// 11 units of `text` are read).
	static unsigned ParseTime(WideChar const * text);

	// (?) The readers ParseLine calls (__fastcall: the value in ECX, the
	// line in EDX). Time: ParseTime. Position: "row:place" (the row by
	// wcstol, any base; without ':' the row is kept and the whole is the
	// place), the place Left, Right or Center (ignoring case), Center for
	// anything else.
	static void ReadTime(WideChar * value, SubTitle * line);
	static void ReadPosition(WideChar * value, SubTitle * line);
	// (?) Duration: ParseTime, kept unless it reads as 0. Color: "r:g:b",
	// each by wcstoul in base 10, the two ':' cut unchecked (see FIX
	// SubtitleColorColons), then SetColor. Text: SetText.
	static void ReadDuration(WideChar * value, SubTitle * line);
	static void ReadColor(WideChar * value, SubTitle * line);
	static void ReadText(WideChar * value, SubTitle * line);

	// (?) The reader of `key` (ParseLine's table, compared ignoring case)
	// given `value` and `line` (0x6CA4A0; ParseLine holds it in line);
	// nothing for a null key or one the table lacks. Named by behavior.
	void ReadPair(WideChar const * key, WideChar * value, SubTitle * line);

	// (?) The input read on to the BeginMovie line of `name` (0x6CA1E0;
	// FindMovie holds it in line): `name` widened into 0x20 units
	// (mbstowcs; see FIX SubtitleMovieNameBound), then lines read (ReadLine
	// in line, the line count one more each), trimmed; empty and ';' lines
	// skipped (false when the input has ended), a line starting with
	// "BeginMovie" (ignoring case) whose text after its first ' ', trimmed,
	// is `name` (ignoring case) ends it: true. Named by behavior.
	bool FindEntry(char const * name);

	// (?) The next line that says something (0x6CA4F0): lines read
	// (ReadLine in line, the line count one more each) and trimmed until
	// one is not empty and does not start with ';' (answered, in Line);
	// null when the input ends first. Nothing calls it. Named by behavior.
	WideChar * NextText();

	// The line number the original keeps at +0x804 (for its logs, which
	// are dropped). It shares its bytes with the units after the line
	// (see Line).
	int LineNumber() const;

	Straw * Input = nullptr; // +0x00
	// +0x04: the line read (0x400 units). The original's terminator after
	// a full line lands on the low half of the line number at +0x804,
	// and the line then reads on through the number's two halves: those
	// are the two units after the 0x400 here, and one more zero unit
	// stands for whatever the original read after them (only reached
	// past 65,535 lines).
	WideChar Line[LineLength + 3] = {};
};
