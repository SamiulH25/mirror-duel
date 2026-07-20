#include "core/mastery.h"

#include <stdio.h>

int md_mastery_tier(MdWeaponId weapon, const MdProfile *p)
{
    if (p == NULL || weapon < 0 || weapon >= MD_WEAPON_COUNT) {
        return 0;
    }
    uint32_t w = p->weapon_wins[weapon];
    if (w >= 12) {
        return 3;
    }
    if (w >= 6) {
        return 2;
    }
    if (w >= 2) {
        return 1;
    }
    return 0;
}

const char *md_mastery_title(MdWeaponId weapon, const MdProfile *p)
{
    int tier = md_mastery_tier(weapon, p);
    switch (weapon) {
    case MD_WEAPON_EMBER_BLADES:
        switch (tier) {
        case 3:
            return "Twin Storm";
        case 2:
            return "Kindled Edge";
        case 1:
            return "Spark Duelist";
        default:
            return "Unblooded";
        }
    case MD_WEAPON_RIFT_GLAIVE:
        switch (tier) {
        case 3:
            return "Reach Sovereign";
        case 2:
            return "Long Warden";
        case 1:
            return "Pole Initiate";
        default:
            return "Unblooded";
        }
    case MD_WEAPON_CINDER_BOW:
        switch (tier) {
        case 3:
            return "Horizon Ash";
        case 2:
            return "Camp Marksman";
        case 1:
            return "String Learner";
        default:
            return "Unblooded";
        }
    case MD_WEAPON_MERCURY_SHIELD:
        switch (tier) {
        case 3:
            return "Living Bastion";
        case 2:
            return "Plate Guardian";
        case 1:
            return "Rim Guard";
        default:
            return "Unblooded";
        }
    default:
        return "Unblooded";
    }
}

bool md_mastery_has_apex_nick(const MdProfile *p, MdWeaponId weapon)
{
    if (p == NULL || weapon < 0 || weapon >= MD_WEAPON_COUNT) {
        return false;
    }
    return (p->apex_nicks & (1u << (unsigned)weapon)) != 0;
}

void md_mastery_on_apex_win(MdProfile *p, MdWeaponId weapon)
{
    if (p == NULL || weapon < 0 || weapon >= MD_WEAPON_COUNT) {
        return;
    }
    p->apex_nicks |= (1u << (unsigned)weapon);
}
