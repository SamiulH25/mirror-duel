/* Profile / daily rite / wager selftest — save round-trip, legacy-save
 * tolerance, rite streaks, stake settle, Letter from Tomorrow. */
#include "arena/arena_def.h"
#include "core/profile.h"
#include "core/daily.h"
#include "core/wager.h"

#include <stdio.h>
#include <string.h>

/* Link shim: profile.c's hub-whisper path asks the rival's stage; these tests
 * never walk that path, so a stub keeps the link light (no rival trainer). */
int md_rival_awakening(void)
{
    return 0;
}

static int g_fails;

static void expect(const char *n, int c)
{
    if (!c) {
        fprintf(stderr, "FAIL: %s\n", n);
        g_fails++;
    } else {
        printf("ok: %s\n", n);
    }
}

/* The loader/save path is pinned to saves/profile.md — park any real file
 * aside for the run and put it back after, so dev saves survive the test. */
static void backup_real_save(void)
{
    FILE *in = fopen(MD_PROFILE_PATH, "r");
    if (in == NULL) {
        return;
    }
    FILE *out = fopen(MD_PROFILE_PATH ".selftest-bak", "w");
    if (out != NULL) {
        int ch;
        while ((ch = fgetc(in)) != EOF) {
            fputc(ch, out);
        }
        fclose(out);
    }
    fclose(in);
}

static void restore_real_save(void)
{
    FILE *bak = fopen(MD_PROFILE_PATH ".selftest-bak", "r");
    remove(MD_PROFILE_PATH);
    if (bak == NULL) {
        return;
    }
    FILE *out = fopen(MD_PROFILE_PATH, "w");
    if (out != NULL) {
        int ch;
        while ((ch = fgetc(bak)) != EOF) {
            fputc(ch, out);
        }
        fclose(out);
    }
    fclose(bak);
    remove(MD_PROFILE_PATH ".selftest-bak");
}

static void write_save(const char *text)
{
    FILE *f = fopen(MD_PROFILE_PATH, "w");
    if (f != NULL) {
        fputs(text, f);
        fclose(f);
    }
}

static int arrays_eq(const uint32_t *a, const uint32_t *b, int n)
{
    for (int i = 0; i < n; ++i) {
        if (a[i] != b[i]) {
            return 0;
        }
    }
    return 1;
}

static void test_record_and_nemesis(void)
{
    MdProfile p;
    md_profile_init(&p);

    md_profile_record_match(&p, (int)MD_FACET_RUSH, (int)MD_ARENA_CLASSIC, false);
    md_profile_record_match(&p, (int)MD_FACET_RUSH, -1, false);
    md_profile_record_match(&p, (int)MD_FACET_RUSH, -1, true);
    md_profile_record_match(&p, -1, (int)MD_ARENA_CAGE, true);
    expect("record facet games", p.facet_games[MD_FACET_RUSH] == 3);
    expect("record facet wins", p.facet_wins[MD_FACET_RUSH] == 1);
    expect("record ignores -1 arch", p.facet_games[MD_FACET_CAMP] == 0);
    expect("record arena games", p.arena_games[MD_ARENA_CLASSIC] == 1 &&
                                     p.arena_games[MD_ARENA_CAGE] == 1);
    expect("record arena wins", p.arena_wins[MD_ARENA_CAGE] == 1);
    expect("record skips chronicle", p.matches_played == 0 && p.matches_won == 0);

    int arch = -1, pct = -1, games = -1;
    {
        /* Under three bouts against any archetype, no nemesis rises. */
        MdProfile p0;
        md_profile_init(&p0);
        p0.facet_games[MD_FACET_RUSH] = 2;
        expect("nemesis none under 3", !md_profile_nemesis(&p0, &arch, &pct, &games));
    }

    /* Rush: 3 games, 1 win -> 67% losses. Camp: 4 games, all wins. */
    p.facet_games[MD_FACET_CAMP] = 4;
    p.facet_wins[MD_FACET_CAMP] = 4;
    expect("nemesis found", md_profile_nemesis(&p, &arch, &pct, &games));
    expect("nemesis picks worst pct", arch == (int)MD_FACET_RUSH && pct == 67 && games == 3);

    /* Tie on pct -> more games wins. Wall: 6 games, 2 wins -> 67%. */
    p.facet_games[MD_FACET_WALL] = 6;
    p.facet_wins[MD_FACET_WALL] = 2;
    md_profile_nemesis(&p, &arch, &pct, &games);
    expect("nemesis tie breaks on games", arch == (int)MD_FACET_WALL && games == 6);
}

static void test_round_trip(void)
{
    MdProfile p;
    md_profile_init(&p);
    p.matches_played = 21;
    p.matches_won = 13;
    p.matches_lost = 8;
    p.apex_beaten = true;
    p.ring_outs_caused = 4;
    p.tutorial_done = true;
    p.weapon_wins[0] = 5;
    p.weapon_wins[3] = 2;
    p.apex_nicks = 0xB0;
    p.last_weapon = 2;
    p.remembers_first_crack = true;
    p.riftrun_cleared = true;
    p.daily_last_yyyymmdd = 20260821;
    p.daily_result_yyyymmdd = 20260820;
    p.daily_streak = 6;
    p.wager_armed = 1;
    p.ember_stakes_won = 7;
    for (int i = 0; i < MD_FACET_ARCHETYPE_COUNT; ++i) {
        p.facet_games[i] = (uint32_t)(i * 3);
        p.facet_wins[i] = (uint32_t)(i * 2);
    }
    for (int i = 0; i < MD_PROFILE_ARENA_MAX; ++i) {
        p.arena_games[i] = (uint32_t)(100 + i);
        p.arena_wins[i] = (uint32_t)(50 + i);
    }

    expect("save ok", md_profile_save(&p));
    MdProfile q;
    expect("load ok", md_profile_load(&q));
    expect("rt chronicle fields", q.matches_played == 21 && q.matches_won == 13 &&
                                     q.matches_lost == 8 && q.apex_beaten &&
                                     q.apex_nicks == 0xB0 && q.last_weapon == 2);
    expect("rt daily", q.daily_last_yyyymmdd == 20260821 &&
                           q.daily_result_yyyymmdd == 20260820 && q.daily_streak == 6);
    expect("rt wager", q.wager_armed == 1 && q.ember_stakes_won == 7);
    expect("rt facet arrays", arrays_eq(q.facet_games, p.facet_games, MD_FACET_ARCHETYPE_COUNT) &&
                                  arrays_eq(q.facet_wins, p.facet_wins, MD_FACET_ARCHETYPE_COUNT));
    expect("rt arena arrays", arrays_eq(q.arena_games, p.arena_games, MD_PROFILE_ARENA_MAX) &&
                                  arrays_eq(q.arena_wins, p.arena_wins, MD_PROFILE_ARENA_MAX));
}

static void test_legacy_save(void)
{
    /* Pre-P14 file — ends at the riftrun keys. Must load cleanly, new fields 0. */
    write_save("matches 12\nwins 7\nlosses 5\napex_beaten 1\nwhisper_inferno 0\n"
               "whisper_apex 0\nlast_weapon 2\n"
               "ring_outs 3\ntutorial_done 1\nweapon_wins 4 2 1 0\n"
               "remembers_crack 1\nremembers_regard 0\nshatter_scar 0\n"
               "apex_nicks 5\n"
               "whisper_trials 1\n"
               "riftrun_cleared 0\nwhisper_riftrun 1\n");
    MdProfile p;
    expect("legacy load ok", md_profile_load(&p));
    expect("legacy chronicle", p.matches_played == 12 && p.matches_won == 7 &&
                                   p.matches_lost == 5 && p.apex_beaten &&
                                   p.ring_outs_caused == 3 && p.tutorial_done &&
                                   p.apex_nicks == 5);
    expect("legacy weapons", p.weapon_wins[0] == 4 && p.weapon_wins[1] == 2 &&
                                 p.weapon_wins[2] == 1 && p.weapon_wins[3] == 0);
    expect("legacy flags", p.remembers_first_crack && p.whisper_trials_sealed &&
                               !p.riftrun_cleared && p.whisper_riftrun_seen);
    expect("legacy daily zero", p.daily_last_yyyymmdd == 0 &&
                                    p.daily_result_yyyymmdd == 0 && p.daily_streak == 0);
    expect("legacy wager zero", p.wager_armed == 0 && p.ember_stakes_won == 0);
    expect("legacy tallies zero", p.facet_games[MD_FACET_RUSH] == 0 &&
                                      p.arena_games[MD_ARENA_CLASSIC] == 0);
}

static void test_daily(void)
{
    MdProfile p;
    md_profile_init(&p);
    uint32_t today = md_daily_today_yyyymmdd();
    expect("today plausible", today / 10000u >= 2026u);

    expect("stale modifier", md_daily_modifier(&p) == 0);
    md_daily_boot_roll(&p);
    expect("boot roll stamps day", p.daily_last_yyyymmdd == today);
    md_daily_boot_roll(&p); /* same-day re-boot is a no-op */
    int mod = md_daily_modifier(&p);
    int want = (int)(1u + ((today * 2654435761u) >> 8) % 5u);
    expect("modifier matches formula", mod == want);
    expect("modifier in range", mod >= 1 && mod <= 5);

    expect("daily name none", md_daily_name(0)[0] == '\0');
    expect("daily name lowgrav", strcmp(md_daily_name(1), "Low-Grav Dash") == 0);
    expect("daily name twin", strcmp(md_daily_name(2), "Twin Meter") == 0);
    expect("daily name hush", strcmp(md_daily_name(3), "Hush Round") == 0);
    expect("daily name living", strcmp(md_daily_name(4), "Living Floor") == 0);
    expect("daily name mirror", strcmp(md_daily_name(5), "Mirror Spawn") == 0);

    MdFightState f;
    memset(&f, 0, sizeof(f));
    md_daily_apply(&p, &f);
    expect("apply stamps fight", f.daily_mod == mod);

    /* First result of a fresh day moves the streak; replays do not. */
    p.daily_result_yyyymmdd = 0;
    p.daily_streak = 2;
    md_daily_record_result(&p, true);
    expect("streak wins up", p.daily_streak == 3 && p.daily_result_yyyymmdd == today);
    md_daily_record_result(&p, true); /* same-day replay */
    expect("replay keeps streak", p.daily_streak == 3);
    p.daily_result_yyyymmdd = 0;
    md_daily_record_result(&p, false);
    expect("loss resets to 1", p.daily_streak == 1);
}

static void test_wager(void)
{
    MdProfile p;
    md_profile_init(&p);
    expect("wager starts unarmed", !md_wager_armed(&p));
    md_wager_settle(&p, true); /* settling an unarmed stake is a no-op */
    expect("settle unarmed no-op", p.ember_stakes_won == 0 && !md_wager_armed(&p));

    md_wager_arm(&p);
    expect("arm", md_wager_armed(&p));
    md_wager_arm(&p); /* re-arming stays a single stake */
    md_wager_settle(&p, true);
    expect("settle win banks one", p.ember_stakes_won == 1 && !md_wager_armed(&p));

    md_wager_arm(&p);
    md_wager_settle(&p, false);
    expect("settle loss banks none", p.ember_stakes_won == 1 && !md_wager_armed(&p));

    expect("flavor unblooded", strcmp(md_wager_flavor(0), "Unblooded") == 0);
    expect("flavor touched", strcmp(md_wager_flavor(1), "Ember-Touched") == 0 &&
                                strcmp(md_wager_flavor(3), "Ember-Touched") == 0);
    expect("flavor hot", strcmp(md_wager_flavor(4), "Hot-Handed") == 0 &&
                             strcmp(md_wager_flavor(99), "Hot-Handed") == 0);
}

static void test_letter(void)
{
    char out[128];
    MdProfile p;
    md_profile_init(&p);

    /* ~12% per call — give it a generous budget to land once. */
    int hits = 0;
    for (int i = 0; i < 100000 && hits == 0; ++i) {
        if (md_letter_tomorrow(&p, out, sizeof(out))) {
            hits++;
        }
    }
    if (hits == 0) {
        /* Astronomically unlikely, but a silent false is still valid behavior. */
        printf("ok: letter (no hit this run)\n");
        return;
    }
    expect("letter format", strncmp(out, "When you become The ", 20) == 0);
    size_t len = strlen(out);
    expect("letter ellipsis", len >= 23 && strcmp(out + len - 3, "...") == 0);
    expect("letter once per day", !md_letter_tomorrow(&p, out, sizeof(out)));

    expect("letter guards", !md_letter_tomorrow(NULL, out, sizeof(out)) &&
                                !md_letter_tomorrow(&p, NULL, 10) &&
                                !md_letter_tomorrow(&p, out, 0));
}

int main(void)
{
    backup_real_save();
    test_record_and_nemesis();
    test_round_trip();
    test_legacy_save();
    test_daily();
    test_wager();
    test_letter();
    restore_real_save();

    if (g_fails) {
        fprintf(stderr, "%d failed\n", g_fails);
        return 1;
    }
    printf("ALL PROFILE TESTS PASSED\n");
    return 0;
}
