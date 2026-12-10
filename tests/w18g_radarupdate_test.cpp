// The radar layer's update and the transmission before an in-game movie,
// and the radar and sidebar layers' Load and Save (wave 18g), on the wave
// 10a world. Expected values by hand from the disassembly. The display
// layer's parts (DisplayClass::Update, Load and Save) are real: the update
// is seen settling the screen shake, the five drawing layers as five empty
// counts at the head of the stream.
// VERIFIES 0x653850
// VERIFIES 0x6578F0
// VERIFIES 0x6568A0
// VERIFIES 0x656AC0
// VERIFIES 0x6AC5D0
// VERIFIES 0x6AC5E0
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "audio/audiocontroller.h"
#include "audio/audioidxdata.h"
#include "audio/voxclass.h"
#include "display/displayclass.h"
#include "game/fpscounter.h"
#include "game/gameoptionsclass.h"
#include "game/mainloop.h"
#include "movie/movie.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/com.h"
#include "radar/radarclass.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "super/chronoscreeneffect.h"
#include "swizzle/swizzlemanagerclass.h"
#include "layer/layerclass.h"
#include "ui/wwmouseclass.h"

#include <cstring>
#include <vector>

using namespace W10a;

namespace {

long const E_FAIL_ = static_cast<long>(0x80004005u);

// A stream over a byte vector; call number FailAt (reads and writes
// counted from 1) fails with E_FAIL and moves nothing.
struct MemStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		if (++Calls == FailAt) {
			return E_FAIL_;
		}
		std::size_t const left = Bytes.size() - Position;
		std::size_t const take = count < left ? count : left;
		if (take != 0) {
			std::memcpy(buffer, Bytes.data() + Position, take);
		}
		Position += take;
		if (read != nullptr) {
			*read = static_cast<unsigned long>(take);
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		if (++Calls == FailAt) {
			return E_FAIL_;
		}
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	void Put(unsigned value)
	{
		for (int i = 0; i < 4; ++i) {
			Bytes.push_back(static_cast<unsigned char>(value >> (8 * i)));
		}
	}
	std::vector<unsigned> Words() const
	{
		std::vector<unsigned> words;
		for (std::size_t i = 0; i + 4 <= Bytes.size(); i += 4) {
			words.push_back(static_cast<unsigned>(Bytes[i]) | static_cast<unsigned>(Bytes[i + 1]) << 8
				| static_cast<unsigned>(Bytes[i + 2]) << 16 | static_cast<unsigned>(Bytes[i + 3]) << 24);
		}
		return words;
	}
	std::vector<unsigned char> Bytes;
	std::size_t Position = 0;
	int Calls = 0;
	int FailAt = 0;
};

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
};

struct Mode : MPGameModeClass
{
	Mode(bool first, bool second) : First(first), Second(second) {}
	bool vt_entry_08() override { return First; }
	bool vt_entry_04() override { return Second; }
	int FirstValidMapIndex() override { return 0; }
	void PopulateTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void DrawTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void PopulateTeamDropdownForPlayer(void *, int) override {}
	int RandomHumanCountryIndex() override { return 0; }
	bool StartingPositionsToHouseBaseCells(char) override { return false; }
	bool StartingPositionsToHouseBaseCells2(bool) override { return false; }
	bool AllyTeams() override { return false; }
	void CreateMPTeams(DynamicVectorClass<MPTeam *> *) override {}
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }
	bool First;
	bool Second;
};

void CursorFree()
{
	DisplayClass::CursorShown = false;
	DisplayClass::Instance.MouseCursorIndex = 9;
}

void TestUpdate()
{
	RadarClass & radar = RadarClass::Instance;
	DisplayClass & display = DisplayClass::Instance;
	Point2D const savedDiplomacy = RadarClass::DiplomacyButtonPlace;
	Point2D const savedOptions = RadarClass::OptionsButtonPlace;
	RadarClass::DiplomacyButtonPlace = Point2D{100, 10};
	RadarClass::DiplomacyButtonSize = Point2D{20, 15};
	RadarClass::OptionsButtonPlace = Point2D{200, 10};
	RadarClass::OptionsButtonSize = Point2D{30, 15};
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	GameOptionsClass::Instance.SidebarMode = false;
	radar.unknown_14B0 = 1;
	int const savedDisable = VoxClass::DisableCount;
	int const savedDialog = Game::SpecialDialog;
	int const plain = 0x41;

	// The display layer's update first (an even frame settles the shake);
	// then the voices let speak (one off DisableCount).
	Unsorted::CurrentFrame = 12;
	display.ScreenShakeX = 5;
	VoxClass::DisableCount = 3;
	CursorFree();
	radar.Update(plain, Point2D{0, 0});
	Check("update: the display layer's first", display.ScreenShakeX == -4);
	Check("update: the voices enabled", VoxClass::DisableCount == 2);
	Check("update: off the buttons, the cursor left", display.MouseCursorIndex == 9);
	display.ScreenShakeX = 0;
	Unsorted::CurrentFrame = 13;

	// The chrono screen effect running: the voices stay off.
	ChronoScreenEffect::Status = 1;
	radar.Update(plain, Point2D{0, 0});
	Check("update: chrono effect, voices kept off", VoxClass::DisableCount == 2);
	ChronoScreenEffect::Status = 0;

	// Over the diplomacy button (its last pixel and one past it), and over
	// the options button: the default cursor.
	radar.Update(plain, Point2D{119, 24});
	Check("update: over the diplomacy button", display.MouseCursorIndex == 0);
	CursorFree();
	radar.Update(plain, Point2D{120, 24});
	radar.Update(plain, Point2D{119, 25});
	Check("update: just past the diplomacy button", display.MouseCursorIndex == 9);
	radar.Update(plain, Point2D{200, 10});
	Check("update: over the options button", display.MouseCursorIndex == 0);
	// With the sidebar on the right the buttons are a view's width further.
	CursorFree();
	GameOptionsClass::Instance.SidebarMode = true;
	radar.Update(plain, Point2D{105, 12});
	Check("update: sidebar right, the old place is not the button", display.MouseCursorIndex == 9);
	radar.Update(plain, Point2D{745, 12});
	Check("update: sidebar right, the moved button", display.MouseCursorIndex == 0);
	GameOptionsClass::Instance.SidebarMode = false;

	// The diplomacy button released: dialog 9 in a skirmish or a game whose
	// mode answers slots 2 and 1, else 8; the options button: dialog 1.
	SessionClass & session = SessionClass::Instance;
	int const savedMode = session.GameMode;
	MPGameModeClass * const savedGame = session.MPGameMode;
	int const diplomacy = 0x80F2;
	int const options = 0x80F3;
	session.GameMode = 0;
	radar.Update(diplomacy, Point2D{0, 0});
	Check("diplomacy: skirmish, dialog 9", Game::SpecialDialog == 9);
	session.GameMode = 1;
	radar.Update(diplomacy, Point2D{0, 0});
	Check("diplomacy: LAN, dialog 8", Game::SpecialDialog == 8);
	session.GameMode = 3;
	session.MPGameMode = nullptr;
	Game::SpecialDialog = 0;
	radar.Update(diplomacy, Point2D{0, 0});
	Check("diplomacy: mode 3 without a game mode, dialog 8", Game::SpecialDialog == 8);
	Mode both(true, true);
	Mode firstOnly(true, false);
	Mode secondOnly(false, true);
	session.MPGameMode = &both;
	radar.Update(diplomacy, Point2D{0, 0});
	Check("diplomacy: mode 3, both slots, dialog 9", Game::SpecialDialog == 9);
	session.GameMode = 4;
	session.MPGameMode = &firstOnly;
	radar.Update(diplomacy, Point2D{0, 0});
	Check("diplomacy: mode 4, slot 1 false, dialog 8", Game::SpecialDialog == 8);
	session.MPGameMode = &secondOnly;
	Game::SpecialDialog = 0;
	radar.Update(diplomacy, Point2D{0, 0});
	Check("diplomacy: mode 4, slot 2 false, dialog 8", Game::SpecialDialog == 8);
	session.GameMode = 2;
	session.MPGameMode = &both;
	radar.Update(diplomacy, Point2D{0, 0});
	Check("diplomacy: other modes, dialog 8", Game::SpecialDialog == 8);
	session.GameMode = 0;
	session.MPGameMode = savedGame;
	radar.Update(options, Point2D{0, 0});
	Check("options: dialog 1", Game::SpecialDialog == 1);
	session.GameMode = savedMode;

	// A movie listed while the radar shows mode 1: mode 1 put off, mode 4
	// shown, the transmission from its start, whose first step runs at once
	// (the voices disabled, the stage 1).
	MovieHandle * movies[1] = {nullptr};
	{
		LentArray<MovieHandle *> listed(Game::InGameMovies, movies, 1);
		radar.unknown_14B0 = 1;
		radar.unknown_14B4 = 0;
		radar.unknown_14B8 = 7;
		VoxClass::DisableCount = 0;
		radar.Update(plain, Point2D{0, 0});
		Check("movie: mode 1 put off, mode 4", radar.unknown_14B4 == 1 && radar.unknown_14B0 == 4);
		Check("movie: the transmission's first step", radar.unknown_14B8 == 1 && VoxClass::DisableCount == 1);
		// Mode 4 already: only the next step (the voice idle: the music
		// faded, stage 2), the voices not enabled.
		radar.Update(plain, Point2D{0, 0});
		Check("movie: the next step", radar.unknown_14B8 == 2 && radar.unknown_14B4 == 1 && VoxClass::DisableCount == 1);
		// Mode 3 (the movie showing): not touched, the voices enabled.
		radar.unknown_14B0 = 3;
		radar.Update(plain, Point2D{0, 0});
		Check("movie: mode 3 left", radar.unknown_14B0 == 3 && radar.unknown_14B8 == 2 && VoxClass::DisableCount == 0);
	}
	// No movie: mode 1 stays.
	radar.unknown_14B0 = 1;
	radar.unknown_14B8 = 7;
	radar.Update(plain, Point2D{0, 0});
	Check("no movie: mode 1 stays", radar.unknown_14B0 == 1 && radar.unknown_14B8 == 7);

	RadarClass::DiplomacyButtonPlace = savedDiplomacy;
	RadarClass::OptionsButtonPlace = savedOptions;
	RadarClass::DiplomacyButtonSize = Point2D{0, 0};
	RadarClass::OptionsButtonSize = Point2D{0, 0};
	VoxClass::DisableCount = savedDisable;
	Game::SpecialDialog = savedDialog;
}

void TestTransmission()
{
	RadarClass & radar = RadarClass::Instance;
	int const savedDisable = VoxClass::DisableCount;
	unsigned const savedRate = Detail::MinFrameRate;
	int const voices = VoxClass::Array.Count;
	VoxClass * const incoming = new VoxClass("EVA_IncomingTransmission");
	radar.unknown_int_14D4 = voices; // its index

	// Stage 0: the voice asked for (no stream: nothing plays), the voices
	// disabled, stage 1.
	radar.unknown_14B8 = 0;
	VoxClass::DisableCount = 0;
	radar.UpdateTransmission();
	Check("stage 0: voices disabled, stage 1", VoxClass::DisableCount == 1 && radar.unknown_14B8 == 1);
	// Stage 1 while the voice speaks: waits.
	incoming->State = VoxClass::Playing;
	radar.UpdateTransmission();
	Check("stage 1: the voice speaking, waits", radar.unknown_14B8 == 1);
	// Idle: stage 2 (no music list: nothing to fade).
	incoming->State = VoxClass::Idle;
	radar.UpdateTransmission();
	Check("stage 1: the voice done, stage 2", radar.unknown_14B8 == 2);

	// Stage 2 without a movie: mode 3 shown (the radar closed: opened at
	// once), the sound handle given MovieOn's event (none: no sound
	// system), the movie frame rate (20).
	radar.unknown_14B0 = 4;
	radar.unknown_14AC = 0;
	Detail::MinFrameRate = 15;
	radar.UpdateTransmission();
	Check("stage 2: mode 3 shown", radar.unknown_14B0 == 3 && radar.unknown_14AC == 3);
	Check("stage 2: the movie frame rate", Detail::MinFrameRate == 20);
	Check("stage 2: the stage kept, voices still off", radar.unknown_14B8 == 2 && VoxClass::DisableCount == 1);

	// Stage 2 with a movie listed and the streams settled: the voices
	// enabled and the audio held for the movie first.
	MovieHandle * movies[1] = {nullptr};
	{
		LentArray<MovieHandle *> listed(Game::InGameMovies, movies, 1);
		radar.unknown_14B0 = 4;
		radar.unknown_14AC = 1; // open: mode 3 runs the opening
		Detail::MinFrameRate = 15;
		bool const savedHeld = Game::AudioHeldForMovie;
		Game::AudioHeldForMovie = false;
		radar.UpdateTransmission();
		Check("stage 2 with a movie: voices enabled, audio held", VoxClass::DisableCount == 0 && Game::AudioHeldForMovie);
		Check("stage 2 with a movie: mode 3 opening", radar.unknown_14B0 == 3 && radar.unknown_14AC == 4
			&& radar.unknown_14FC == 0x19 && Detail::MinFrameRate == 20);
		Game::AudioHeldForMovie = savedHeld;
	}

	// Any other stage: nothing.
	radar.unknown_14B8 = 3;
	radar.unknown_14B0 = 4;
	Detail::MinFrameRate = 15;
	VoxClass::DisableCount = 5;
	radar.UpdateTransmission();
	Check("stage 3: nothing", radar.unknown_14B8 == 3 && radar.unknown_14B0 == 4 && Detail::MinFrameRate == 15
		&& VoxClass::DisableCount == 5);

	radar.unknown_14B0 = 0;
	radar.unknown_14AC = 0;
	radar.unknown_14B8 = 0;
	radar.unknown_int_14D4 = 0;
	VoxClass::DisableCount = savedDisable;
	Detail::MinFrameRate = savedRate;
}

void ClearLayers()
{
	for (LayerClass & layer : LayerArray) {
		layer.Count = 0;
	}
}

void TestSave()
{
	RadarClass & radar = RadarClass::Instance;
	ClearLayers();
	radar.unknown_points_125C.Clear();
	radar.unknown_cells_1224.Clear();
	radar.unknown_points_125C.AddItem(RadarClass::Pixel(Point2D{3, 4}));
	radar.unknown_points_125C.AddItem(RadarClass::Pixel(Point2D{-5, 6}));
	radar.unknown_cells_1224.AddItem(CellStruct{7, 8});
	radar.unknown_14B0 = 11;
	radar.unknown_14AC = 12;
	radar.unknown_14B4 = 13;
	radar.unknown_14B8 = 14;
	std::vector<unsigned> const expected{0, 0, 0, 0, 0, // the five drawing layers
		2, 3, 4, 0xFFFFFFFBu, 6, // the pixels
		1, 0x00080007u, // the cells
		11, 12, 13, 14};
	MemStream stream;
	Check("save: 0", radar.Save(&stream) == 0);
	Check("save: the words", stream.Words() == expected);
	// The sidebar layer's slot is the radar layer's.
	MemStream sidebar;
	Check("sidebar save: 0", TabClass::Instance.Save(&sidebar) == 0 && sidebar.Words() == expected);
	// A failed write is the answer, nothing written after it: the display
	// layer's (the second layer's count), the pixel count, a pixel, the
	// cell count, the last word.
	for (int const failAt : {2, 6, 8, 9, 14}) {
		MemStream failing;
		failing.FailAt = failAt;
		Check("save: a failure answered", radar.Save(&failing) == E_FAIL_ && failing.Calls == failAt);
	}
	radar.unknown_points_125C.Clear();
	radar.unknown_cells_1224.Clear();
}

void Fill(MemStream & stream)
{
	for (int i = 0; i < 5; ++i) {
		stream.Put(0); // the drawing layers
	}
	stream.Put(2);
	stream.Put(3);
	stream.Put(4);
	stream.Put(0xFFFFFFFBu);
	stream.Put(6);
	stream.Put(1);
	stream.Put(0x00080007u);
	stream.Put(21);
	stream.Put(22);
	stream.Put(23);
	stream.Put(24);
}

void Dirty(RadarClass & radar)
{
	radar.unknown_points_125C.AddItem(RadarClass::Pixel(Point2D{90, 91}));
	radar.unknown_cells_1224.AddItem(CellStruct{92, 93});
	radar.FoundationTypePixels[0].AddItem(Point2D{1, 1});
	radar.FoundationTypePixels[21].AddItem(Point2D{2, 2});
	radar.unknown_14C0.Stamp = 77;
	radar.unknown_14C0.AudioIndex = nullptr;
	radar.unknown_14B0 = radar.unknown_14AC = radar.unknown_14B4 = radar.unknown_14B8 = -1;
}

void TestLoad()
{
	RadarClass & radar = RadarClass::Instance;
	ClearLayers();
	Dirty(radar);
	MemStream stream;
	Fill(stream);
	Check("load: 0", radar.Load(&stream) == 0 && stream.Position == stream.Bytes.size());
	Check("load: the pixels made anew", radar.unknown_points_125C.Count == 2 && radar.unknown_points_125C.Items[0].X == 3
		&& radar.unknown_points_125C.Items[0].Y == 4 && radar.unknown_points_125C.Items[1].X == -5
		&& radar.unknown_points_125C.Items[1].Y == 6 && radar.unknown_points_125C.CapacityIncrement == 10);
	Check("load: the cells made anew", radar.unknown_cells_1224.Count == 1 && radar.unknown_cells_1224.Items[0].X == 7
		&& radar.unknown_cells_1224.Items[0].Y == 8);
	bool emptied = true;
	for (DynamicVectorClass<Point2D> const & pixels : radar.FoundationTypePixels) {
		emptied = emptied && pixels.Count == 0 && pixels.Capacity == 0 && pixels.IsInitialized && pixels.CapacityIncrement == 10;
	}
	Check("load: the foundation pixels emptied", emptied);
	Check("load: the four words", radar.unknown_14B0 == 21 && radar.unknown_14AC == 22 && radar.unknown_14B4 == 23
		&& radar.unknown_14B8 == 24);
	Check("load: the sound handle made anew", radar.unknown_14C0.Stamp == 0
		&& radar.unknown_14C0.AudioIndex == &AudioIDXData::Instance && radar.unknown_14C0.Event == nullptr);

	// The sidebar layer's slot is the radar layer's.
	Dirty(radar);
	MemStream sidebar;
	Fill(sidebar);
	Check("sidebar load: 0", TabClass::Instance.Load(&sidebar) == 0 && radar.unknown_points_125C.Count == 2
		&& radar.unknown_14B8 == 24);

	// The pixel count fails: the answer, nothing made anew.
	Dirty(radar);
	MemStream count;
	Fill(count);
	count.FailAt = 6;
	Check("load: the count fails", radar.Load(&count) == E_FAIL_ && radar.unknown_points_125C.Count == 3
		&& radar.unknown_14C0.Stamp == 77 && radar.FoundationTypePixels[0].Count == 1);
	// The second pixel fails: the handle and the pixels made anew, the
	// first pixel in, nothing more.
	Dirty(radar);
	MemStream pixel;
	Fill(pixel);
	pixel.FailAt = 8;
	Check("load: a pixel fails", radar.Load(&pixel) == E_FAIL_ && radar.unknown_points_125C.Count == 1
		&& radar.unknown_14C0.Stamp == 0 && radar.unknown_cells_1224.Count == 3 && radar.unknown_14B0 == -1);
	// The last word fails: the vectors read, the first three words in.
	Dirty(radar);
	MemStream last;
	Fill(last);
	last.FailAt = 14;
	Check("load: the last word fails", radar.Load(&last) == E_FAIL_ && radar.unknown_cells_1224.Count == 1
		&& radar.FoundationTypePixels[0].Count == 0 && radar.unknown_14B4 == 23 && radar.unknown_14B8 == -1);

	radar.unknown_points_125C.Clear();
	radar.unknown_cells_1224.Clear();
	for (DynamicVectorClass<Point2D> & pixels : radar.FoundationTypePixels) {
		pixels.Clear();
	}
	radar.unknown_14B0 = radar.unknown_14AC = radar.unknown_14B4 = radar.unknown_14B8 = 0;
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World theWorld;
	Mouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	TestUpdate();
	TestTransmission();
	TestSave();
	TestLoad();
	WWMouseClass::Instance = savedMouse;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
