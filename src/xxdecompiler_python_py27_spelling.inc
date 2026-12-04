/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* A definition's code name is lexical, while its parent store is mangled.
 * Prove that relation in the nearest active class before spelling the header.
 * References can keep their explicit mangled identifiers without renaming. */
static bool p27_definition_spelling(p27_source *s, size_t index, const char *lexical, const char *stored)
{
    if (!lexical || !stored || !identifier(lexical, s->codes[index].view.metadata.flags)) return false;
    size_t ln = strlen(lexical), sn = strlen(stored);
    if (ln > s->print_work || sn > s->print_work - ln) return false;
    s->print_work -= ln + sn;
    if (!mangled(lexical)) return !strcmp(lexical, stored);
    size_t at = index;
    for (unsigned depth = 0; at < s->count && depth < 65; depth++) {
        if (!s->print_work) return false;
        --s->print_work;
        if (s->codes[at].class_body) {
            const char *cls = text(s, s->codes[at].view.members[F(NAME)]);
            if (!cls) return false;
            size_t cn = strlen(cls);
            if (cn > s->print_work) return false;
            s->print_work -= cn;
            cls += strspn(cls, "_"); cn = strlen(cls);
            if (!cn) return !strcmp(lexical, stored);
            /* Long historical mangling rules are deliberately left closed. */
            if (ln > 255 || cn > 255 - ln || ln + cn >= 255) {
                reason(s, index, 0, "2.7 private definition mangling exceeds the spelling proof limit"); return false;
            }
            bool matches = sn == 1 + cn + ln && stored[0] == '_' && !memcmp(stored + 1, cls, cn)
                && !memcmp(stored + 1 + cn, lexical, ln);
            if (!matches) reason(s, index, 0, "2.7 private definition binding differs from the active class mangling");
            return matches;
        }
        at = s->codes[at].parent;
    }
    return !strcmp(lexical, stored);
}
