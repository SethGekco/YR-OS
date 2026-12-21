// Library Delta 6 (Phobos 0.5): "Low priority for deploy"; delta6.h.
//
// [TechnoType] LowDeployPriority= (no): the deploy command (Game::
// DeploySelected) leaves such a techno out when another selected one it
// deploys is not low priority; with only low priority ones they deploy as
// before. RA2MD.INI [Phobos] PriorityDeployFiltering= (yes) is the
// player's switch for it. The deploy cursor (one object selected) is not
// this command and is unchanged.
//
// Modelled: "another it deploys" is one the command's own tests pass
// (controllable or active, a techno that may deploy, not berserk); the
// mixed selection's deployed ones that stay as they are count too.

#include "library/delta6.h"

#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "object/objectclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <unordered_set>

namespace Library {
namespace Delta6 {

namespace {

bool filtering = true; // RA2MD.INI [Phobos] PriorityDeployFiltering=
std::unordered_set<TechnoTypeClass const *> lowTypes;

bool Low(TechnoClass const * techno)
{
	return lowTypes.count(techno->GetTechnoType()) != 0;
}

// Whether the deploy command's own tests let `object` deploy.
bool Deploys(ObjectClass * object)
{
	if (object == nullptr || (!object->IsControllable() && !object->IsActive())) {
		return false;
	}
	if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return false;
	}
	TechnoClass * const techno = static_cast<TechnoClass *>(object);
	return techno->vt_entry_310() && techno->CanDeploySlashUnload() && !techno->Berzerk;
}

} // namespace

void Read_Low_Deploy_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	filtering = CCINIClass::INI_RA2MD.ReadBool("Phobos", "PriorityDeployFiltering", true);
}

void Read_Low_Deploy_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "LowDeployPriority")) {
		return;
	}
	if (ini->ReadBool(type->ID, "LowDeployPriority", Low_Type(type))) {
		lowTypes.insert(type);
	} else {
		lowTypes.erase(type);
	}
}

bool Low_Type(TechnoTypeClass const * type)
{
	return lowTypes.count(type) != 0;
}

bool Low_Deploy_Skipped(TechnoClass const * techno)
{
	if (!In_Series() || !filtering || lowTypes.empty() || techno == nullptr || !Low(techno)) {
		return false;
	}
	DynamicVectorClass<ObjectClass *> const & selected = ObjectClass::CurrentObjects;
	for (int i = 0; i < selected.Count; ++i) {
		ObjectClass * const object = selected.Items[i];
		if (object != techno && Deploys(object) && !Low(static_cast<TechnoClass *>(object))) {
			return true;
		}
	}
	return false;
}

void Reset_Low_Deploy()
{
	filtering = true;
	lowTypes.clear();
}

} // namespace Delta6
} // namespace Library
