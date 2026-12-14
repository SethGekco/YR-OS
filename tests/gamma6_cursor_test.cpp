// Library Gamma 6 (Ares 0.8): a cursor on one line, <base>=Frame,Count,
// Interval,MiniFrame,MiniCount,HotSpotX,HotSpotY, for every cursor read
// through Gamma 1's reader (a weapon's Cursor= and NoCursor=,
// [General] EngineerDamageCursor=); the separate keys after it.

#include "display/displayclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1cursor.h"
#include "library/library.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAILED: %s\n", what);
		++failures;
	}
}

bool Same(DisplayClass::MouseCursor const & cursor, int frame, int count, int interval, int miniFrame, int miniCount,
	int hotX, int hotY)
{
	return cursor.Frame == frame && cursor.Count == count && cursor.Interval == interval && cursor.MiniFrame == miniFrame
		&& cursor.MiniCount == miniCount && cursor.HotX == hotX && cursor.HotY == hotY;
}

} // namespace

int main()
{
	CCINIClass ini;
	ini.WriteString("G6CURSOR", "Cursor", "53, 10, 4, -1, 0, Left, Bottom");
	ini.WriteString("G6CURSOR", "Cursor.Interval", "7");
	ini.WriteString("G6SHORT", "Cursor", "12,3");
	DisplayClass::MouseCursor const start{1, 1, 5, 2, 2, 0x3039, 0x3039};

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	DisplayClass::MouseCursor cursor = start;
	Library::Gamma1::Read_Cursor_Keys(&ini, "G6CURSOR", "Cursor.", cursor);
	Check("gamma5: the separate keys only", Same(cursor, 1, 1, 7, 2, 2, 0x3039, 0x3039));

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	cursor = start;
	Library::Gamma1::Read_Cursor_Keys(&ini, "G6CURSOR", "Cursor.", cursor);
	Check("gamma6: the line, then the separate key", Same(cursor, 53, 10, 7, -1, 0, 0, 0xD431));
	cursor = start;
	Library::Gamma1::Read_Cursor_Keys(&ini, "G6SHORT", "Cursor.", cursor);
	Check("gamma6: a short line leaves the rest", Same(cursor, 12, 3, 5, 2, 2, 0x3039, 0x3039));
	cursor = start;
	Library::Gamma1::Cursor_Line("4,,9,,,Right", cursor);
	Check("gamma6: empty values leave theirs", Same(cursor, 4, 1, 9, 2, 2, 0xD431, 0x3039));

	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
