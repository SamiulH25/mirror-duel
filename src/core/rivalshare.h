#ifndef MIRROR_DUEL_RIVALSHARE_H
#define MIRROR_DUEL_RIVALSHARE_H

#include <stdbool.h>

/* Style Exchange: pack a rival's learned habits into a shareable code. */

/* Build an ASCII code for the current rival save. False if no save exists or
 * the code would not fit out_n; out is NUL-terminated on success. */
bool md_rivalshare_export(char *out, int out_n);

/* Validate a code and install its rival save atomically, waking the imported
 * habits live when safe. False on malformed or corrupt codes; the previous
 * rival is left untouched. */
bool md_rivalshare_import(const char *code);

#endif /* MIRROR_DUEL_RIVALSHARE_H */
