#include "pending/seams_foundation.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x648350 Wait_To_Exit_Game() (?)
void Wait_To_Exit_Game()
{
	return Pending::Call<void>(0x648350);
}

// pending 0x4C3E30 Show_Who_Was_Responsible() (?)
void Show_Who_Was_Responsible()
{
	return Pending::Call<void>(0x4C3E30);
}

// pending 0x5ADD10 ScenarioClass::Map_Selection() (?)
char const * Map_Selection(ScenarioClass * scenario)
{
	return Pending::Call<char const *>(0x5ADD10, scenario);
}

// pending 0x5ADE20 Next_Mission(ScenarioClass *, char const *) (?)
char const * Next_Mission(ScenarioClass * scenario, char const * name)
{
	return Pending::Call<char const *>(0x5ADE20, scenario, name);
}

// pending 0x5C9720 MPScore::Presentation() (?)
void MPScore_Presentation(MPScore * score)
{
	return Pending::Call<void>(0x5C9720, score);
}

// pending 0x6C8E80 ScoreClass::Presentation() (?)
void Score_Presentation(void * score)
{
	return Pending::Call<void>(0x6C8E80, score);
}

// pending 0x72AA40 OwnerDraw::Load_Frame_Art() (?)
void OwnerDraw_Load_Frame_Art()
{
	return Pending::Call<void>(0x72AA40);
}

// pending 0x55FC80 Options_Dialog() (?)
void Options_Dialog()
{
	return Pending::Call<void>(0x55FC80);
}

// pending 0x72D9A0 OwnerDraw::Load_Campaign_Art() (?)
void OwnerDraw_Load_Campaign_Art()
{
	return Pending::Call<void>(0x72D9A0);
}

// pending 0x72DAA0 OwnerDraw::Unload_Campaign_Art() (?)
void OwnerDraw_Unload_Campaign_Art()
{
	return Pending::Call<void>(0x72DAA0);
}

// pending 0x77B2A0 WOL::Main(bool) (?)
int WOL_Main(bool resumed)
{
	return Pending::Call<int>(0x77B2A0, resumed);
}

} // namespace Seam
