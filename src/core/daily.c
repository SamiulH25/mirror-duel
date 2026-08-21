/* P14 daily rite — one modifier per calendar day, rolled from the date itself.
 * Every rift that wakes on the same day wakes under the same sky. */
#include "core/daily.h"

#include <time.h>

uint32_t md_daily_today_yyyymmdd(void)
{
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    if (t == NULL) {
        return 0;
    }
    return (uint32_t)((t->tm_year + 1900) * 10000u + (unsigned)(t->tm_mon + 1) * 100u +
                      (unsigned)t->tm_mday);
}

void md_daily_boot_roll(MdProfile *p)
{
    if (p == NULL) {
        return;
    }
    uint32_t today = md_daily_today_yyyymmdd();
    if (today == 0 || p->daily_last_yyyymmdd == today) {
        return; /* already rolled this dawn */
    }
    p->daily_last_yyyymmdd = today;
}

int md_daily_modifier(const MdProfile *p)
{
    if (p == NULL) {
        return 0;
    }
    uint32_t today = md_daily_today_yyyymmdd();
    if (today == 0 || p->daily_last_yyyymmdd != today) {
        return 0; /* stale day — no roll, no shift */
    }
    return (int)(1u + ((today * 2654435761u) >> 8) % 5u);
}

const char *md_daily_name(int mod)
{
    switch (mod) {
    case 1:
        return "Low-Grav Dash";
    case 2:
        return "Twin Meter";
    case 3:
        return "Hush Round";
    case 4:
        return "Living Floor";
    case 5:
        return "Mirror Spawn";
    default:
        return "";
    }
}

void md_daily_apply(const MdProfile *p, MdFightState *f)
{
    if (f == NULL) {
        return;
    }
    f->daily_mod = md_daily_modifier(p);
}

void md_daily_record_result(MdProfile *p, bool player_won)
{
    if (p == NULL) {
        return;
    }
    uint32_t today = md_daily_today_yyyymmdd();
    if (today == 0 || p->daily_result_yyyymmdd == today) {
        return; /* only the first result of a day moves the streak */
    }
    p->daily_result_yyyymmdd = today;
    if (player_won) {
        p->daily_streak += 1;
    } else {
        p->daily_streak = 1;
    }
}
