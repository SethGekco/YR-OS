// Library Gamma 10 (Ares 0.E): the movie list. moviemd.ini's [Movies]
// read (Read_Movie_List), the list box filled with the unlocked and the
// not Unlockable movies in list order (Fill_Movies), the list's answer
// found (Listed_Movie) and a played movie unlocked into RA2MD.INI's
// [UnlockedMovies] (Unlock_Movie). The hooks (Fill_Movie_List,
// Movie_Of_Answer, Game::PlayMovie) are checked by the code review.

#include "w10a_world.h"

#include "ini/cciniclass.h"
#include "library/gamma10.h"
#include "library/library.h"
#include "movie/movie.h"
#include "platform/window.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace W10a;

namespace {

std::vector<std::intptr_t> Added; // the item data, in order
int Items = 0;

std::intptr_t Record(void *, unsigned message, std::uintptr_t, std::intptr_t lParam)
{
	if (message == 0x4CD) {
		return Items++;
	}
	if (message == 0x19A) {
		Added.push_back(lParam);
	}
	return 0;
}

int Fill(bool & filled)
{
	Added.clear();
	Items = 0;
	int box = 0;
	filled = Library::Gamma10::Fill_Movies(&box);
	return static_cast<int>(Added.size());
}

MovieUnlockableInfo const * Entry(int index)
{
	return reinterpret_cast<MovieUnlockableInfo const *>(Added[static_cast<std::size_t>(index)]);
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	auto const before = Platform::SendMessageHandler;
	Platform::SendMessageHandler = &Record;
	CCINIClass list;
	list.WriteString("Movies", "1", "G10MOV1");
	list.WriteString("Movies", "2", "G10MOV2.BIK");
	list.WriteString("Movies", "3", "G10NODESC");
	list.WriteString("G10MOV1", "Description", "TXT_G10MOV1");
	list.WriteString("G10MOV2", "Description", "TXT_G10MOV2");
	list.WriteString("G10MOV2", "Unlockable", "no");
	bool filled = false;

	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Library::Gamma10::Read_Movie_List(&list);
	Check("gamma9: gamemd's list", Fill(filled) == 0 && !filled);
	Check("gamma9: nothing unlocked", !Library::Gamma10::Unlock_Movie("G10MOV1"));

	Library::Clear();
	Library::Select(Library::Id::Gamma10);
	Library::Gamma10::Read_Movie_List(&list);
	Check("gamma10: only the one not Unlockable", Fill(filled) == 1 && filled
		&& std::strcmp(Entry(0)->Filename, "G10MOV2") == 0);
	Check("gamma10: its answer found, no disc asked", Library::Gamma10::Listed_Movie(static_cast<int>(
		static_cast<std::uint32_t>(Added[0]))) == Entry(0) && Entry(0)->DiskRequired == -1);
	Check("gamma10: a stock answer not", Library::Gamma10::Listed_Movie(static_cast<int>(
		static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&MovieUnlockableInfo::Common[0])))) == nullptr);
	Check("gamma10: played, unlocked", Library::Gamma10::Unlock_Movie("MOVIES\\g10mov1.bik")
		&& CCINIClass::INI_RA2MD.ReadBool("UnlockedMovies", "G10MOV1", false));
	Check("gamma10: once", !Library::Gamma10::Unlock_Movie("G10MOV1"));
	Check("gamma10: not Unlockable, nothing to unlock", !Library::Gamma10::Unlock_Movie("G10MOV2"));
	Check("gamma10: an unlisted one, nothing", !Library::Gamma10::Unlock_Movie("G10MOV3"));
	Check("gamma10: both in list order", Fill(filled) == 2 && std::strcmp(Entry(0)->Filename, "G10MOV1") == 0
		&& std::strcmp(Entry(1)->Filename, "G10MOV2") == 0);
	Library::Gamma10::Read_Movie_List(&list);
	Check("gamma10: the unlock read back", Fill(filled) == 2);
	CCINIClass empty;
	Library::Gamma10::Read_Movie_List(&empty);
	Check("gamma10: an empty list, gamemd's", Fill(filled) == 0 && !filled);

	Library::Clear();
	Check("cleared", Fill(filled) == 0 && !filled);
	Platform::SendMessageHandler = before;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
