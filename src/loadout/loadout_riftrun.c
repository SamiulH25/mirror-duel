#include "loadout/loadout_riftrun.h"

void md_loadout_sync_riftrun_legacy(MdRiftRunState *rr)
{
    if (rr == NULL) {
        return;
    }
    int frame = 0;
    int hp_l = 0;
    int hp_r = 0;
    md_loadout_to_legacy(&rr->mech_loadout, &frame, &hp_l, &hp_r, &rr->active_hardpoint,
                         &rr->systems_mask);
    rr->frame = (MdFrameClass)frame;
    rr->hardpoint[MD_HP_LEFT] = (MdWeaponId)hp_l;
    rr->hardpoint[MD_HP_RIGHT] = (MdWeaponId)hp_r;
    if (rr->active_hardpoint < 0 || rr->active_hardpoint >= MD_HP_COUNT) {
        rr->active_hardpoint = MD_HP_LEFT;
    }
    rr->player_weapon = rr->hardpoint[rr->active_hardpoint];
    rr->mech_canonical = true;
}

void md_loadout_sync_riftrun_from_mech(MdRiftRunState *rr)
{
    if (rr == NULL) {
        return;
    }
    md_loadout_from_legacy((int)rr->frame, (int)rr->hardpoint[MD_HP_LEFT],
                           (int)rr->hardpoint[MD_HP_RIGHT], rr->active_hardpoint, rr->systems_mask,
                           &rr->mech_loadout);
    rr->mech_canonical = true;
}
