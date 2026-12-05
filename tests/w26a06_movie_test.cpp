// The movie players' out-of-line pieces (wave 26, w26a06): the VQA player's
// constructor and Unpause, the current VQA's blit (its whole path is
// covered through VQMovieHandle::Blit, which has it in line, by
// w15m_vqaplayer), the two handles' constructors and destructors and the
// base's destructor; and the player count of a map file by name
// (MPCooperativeClass's neighbour). Expected values by hand from the
// disassembly.
// VERIFIES 0x5C00D0
// VERIFIES 0x5C00E0
// VERIFIES 0x5C01A0
// VERIFIES 0x5C0240
// VERIFIES 0x5C0490
// VERIFIES 0x5C0510
// VERIFIES 0x5C0630
// VERIFIES 0x5C1300
#include "file/rawfileclass.h"
#include "movie/binkmoviehandle.h"
#include "movie/binkplayer.h"
#include "movie/movie.h"
#include "movie/vqaclass.h"
#include "movie/vqaplayer.h"
#include "movie/vqmoviehandle.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/bink.h"

#include <cstdio>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::vector<Platform::BinkMovie *> Closed;

void RecordClose(Platform::BinkMovie * movie)
{
	Closed.push_back(movie);
}

void TestVQA()
{
	VQAPlayer player;
	Check("VQAPlayer: the initializers", player.Movie == nullptr && player.Unknown04 == -1 && player.Target == nullptr
		&& player.Mode == 0 && player.StartFrame == 0 && player.EndFrame == 0 && player.UseRange == 0
		&& player.LoopCount == 1 && player.Marker == 0 && player.Source.Width == 0 && player.Area.Height == 0
		&& !player.Unknown44 && !player.Opened && player.Subtitles == nullptr);

	// Unpause: nothing for no player or no movie; else the movie goes on.
	VQAPlayer::Unpause(nullptr);
	VQAPlayer::Unpause(&player);
	VQAPlayer * const playing = new VQAPlayer;
	playing->Movie = new VQAClass("W26A06.VQA", 0, nullptr, nullptr, nullptr, -1, -1);
	playing->Movie->Paused = true;
	VQAPlayer::Unpause(playing);
	Check("Unpause: the movie goes on", !playing->Movie->Paused);

	// BlitCurrent: nothing at all while no VQA plays (no surface is there
	// to be touched).
	void * const saved = Game::CurrentVQA;
	Game::CurrentVQA = nullptr;
	VQAPlayer::BlitCurrent();
	Game::CurrentVQA = saved;

	// The handle: the movie's size, Done cleared; its destructor frees the
	// movie (never opened: Close does nothing) and leaves the player.
	playing->Movie->Width = 320;
	playing->Movie->Height = 200;
	playing->Opened = true;
	{
		VQMovieHandle * const handle = new VQMovieHandle(playing);
		Check("VQMovieHandle: the player and the size", handle->Player == playing && handle->Width == 320
			&& handle->Height == 200 && !handle->Done);
		MovieHandle * const base = handle;
		delete base; // the deleting destructor, then MovieHandle's
	}
	Check("~VQMovieHandle: the movie freed, the player kept", playing->Movie == nullptr && playing->Subtitles == nullptr
		&& !playing->Opened);
	delete playing;
}

void TestBink()
{
	Platform::BinkCloseHandler = RecordClose;
	static Platform::BinkMovie movie{};
	movie.Width = 512;
	movie.Height = 384;
	BinkPlayer * const player = new BinkPlayer("W26A06NONE.BIK");
	player->Movie = &movie;
	{
		BinkMovieHandle handle(player);
		Check("BinkMovieHandle: the movie's size", handle.Player == player && handle.Width == 512
			&& handle.Height == 384);
	}
	Check("~BinkMovieHandle: the player deleted", Closed.size() == 1 && Closed[0] == &movie);
	Platform::BinkCloseHandler = nullptr;
}

void WriteText(char const * name, char const * text)
{
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(text, static_cast<int>(std::strlen(text)));
	file.Close();
}

void TestMapPlayers()
{
	mkdir("w26a06_movie.d", 0755);
	if (chdir("w26a06_movie.d") != 0) {
		Check("the test's directory", false);
		return;
	}
	WriteText("w26a06_a.map", "[Waypoints]\n0=100\n2=200\n5=0\n7=7\n8=9\n9=10\n3=-1\n");
	WriteText("w26a06_b.map", "[Waypoints]\n10=4\n[RandomMap]\nNumPlayers=6\n");
	WriteText("w26a06_c.map", "[Basic]\nName=x\n");
	Check("MapPlayerCount: no name", MPCooperativeClass::MapPlayerCount(nullptr) == 0);
	Check("MapPlayerCount: waypoints 0, 2, 5, 7", MPCooperativeClass::MapPlayerCount("w26a06_a.map") == 4);
	Check("MapPlayerCount: NumPlayers", MPCooperativeClass::MapPlayerCount("w26a06_b.map") == 6);
	Check("MapPlayerCount: neither, 0 (no fallback to 8)", MPCooperativeClass::MapPlayerCount("w26a06_c.map") == 0);
	Check("MapPlayerCount: no file", MPCooperativeClass::MapPlayerCount("w26a06_none.map") == 0);
	for (char const * name : {"w26a06_a.map", "w26a06_b.map", "w26a06_c.map"}) {
		RawFileClass file(name);
		file.DeleteFile();
	}
	if (chdir("..") != 0) {
		Check("back from the test's directory", false);
	}
}

} // namespace

int main()
{
	TestVQA();
	TestBink();
	TestMapPlayers();
	if (failures == 0) {
		std::printf("w26a06 movie: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
