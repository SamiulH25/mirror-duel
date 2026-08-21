/* P14 wagers — a stake that rides on the next duel until it settles. */
#include "core/wager.h"

bool md_wager_armed(const MdProfile *p)
{
    return p != NULL && p->wager_armed != 0;
}

void md_wager_arm(MdProfile *p)
{
    if (p != NULL) {
        p->wager_armed = 1;
    }
}

void md_wager_settle(MdProfile *p, bool won)
{
    if (p == NULL || p->wager_armed == 0) {
        return; /* nothing riding */
    }
    p->wager_armed = 0;
    if (won) {
        p->ember_stakes_won += 1;
    }
}

const char *md_wager_flavor(uint32_t stakes_won)
{
    if (stakes_won >= 4u) {
        return "Hot-Handed";
    }
    if (stakes_won >= 1u) {
        return "Ember-Touched";
    }
    return "Unblooded";
}
