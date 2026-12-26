/* NetHack 5.0	i18n_mon.c	*/
/* Copyright (c) Gabriele Brosulo, 2026. */
/* NetHack may be freely redistributed.  See license for details. */

#include "hack.h"

#ifdef I18N

/*
 * Monster names in the language chosen with the "language" option.
 *
 * x_monnam() calls i18n_monnam() first when i18n_names() is true; FALSE
 * means that some part of the name has no translation and the caller makes
 * the whole name in English, so a name is never half translated.  Only
 * when a random number was drawn for it, by a hallucinating hero, the name
 * has to be finished here: x_monnam() would draw another one and the game
 * would go a different way.  Then the words without a translation stay
 * English.  Every monster name function (mon_nam, Monnam, a_monnam,
 * y_monnam, noit_*, some_mon_nam, Adjmonnam, noname_monnam...) goes
 * through x_monnam().
 *
 * The noun is a catalog entry with msgctxt "monster" whose msgid is what
 * pmname() gives in English ("newt", "priestess"); see i18n_mnoun() in
 * i18n.c for its gender tags and the form for a female monster.  The
 * words that stand in for a monster nobody can see, "it", "someone" and
 * "something", are entries with msgctxt "pronoun", and so are "himself",
 * "herself", "itself" and "themselves" (i18n_reflexive() below).  What the
 * name says besides the noun is a template with msgctxt "monnam" whose
 * msgid is the English with %s for the noun phrase: "invisible %s",
 * "saddled %s", and "poor %s" for each adjective the code passes in; the
 * translation puts the words where the language wants them and agrees
 * them with %{1:...}.  The decisions copy those of x_monnam().
 *
 * A monster with a given name is just the name, which takes no article
 * unless there is an adjective, with the gender of its kind for the words
 * that agree with it.  Three more templates hold a name and a noun:
 * "%s's %s" (somebody's ghost), "%s called %s" and "%s the %s" (a player
 * monster and its rank, a shopkeeper that is something else).  What a
 * hallucinating hero sees is a noun like any other: the names of
 * dat/bogusmon.txt are entries of context "monster" too.
 */

staticfn boolean monnoun(struct monst *, const char *, char *, size_t,
                         struct i18n_noun *);
staticfn void bogusnoun(const char *, char, char *, size_t,
                        struct i18n_noun *);
staticfn boolean monframe(char *, size_t, const char *,
                          const struct i18n_noun *, const char *,
                          const char *, boolean);
staticfn boolean monwrap(char *, size_t, const char *,
                         const struct i18n_noun *, boolean);
staticfn boolean monadjs(char *, size_t, const struct i18n_noun *,
                         const char *, boolean, boolean, boolean);
staticfn boolean monarticle(char *, size_t, const char *,
                            const struct i18n_noun *, const char *,
                            boolean);
staticfn boolean pminion(struct monst *, int, unsigned, char *, size_t);

/* the translated noun for a monster of kind name 'pm_name' and sex
   (female or not); without a monster the first form of the noun */
staticfn boolean
monnoun(
    struct monst *mtmp,
    const char *pm_name,
    char *out,
    size_t siz,
    struct i18n_noun *m)
{
    int g;

    if (!i18n_mnoun("monster", pm_name,
                    (mtmp && Mgender(mtmp) == FEMALE), 1L, out, siz, &g))
        return FALSE;
    m->gender = g;
    m->number = 0;
    m->artlen = 0;
    m->fixed = 0;
    return TRUE;
}

/* an invented monster that the catalog does not know keeps its name, and
   the prefix it has in dat/bogusmon.txt says whether it is a female */
staticfn void
bogusnoun(
    const char *name,
    char code,
    char *out,
    size_t siz,
    struct i18n_noun *m)
{
    m->gender = (code == '-' || code == '_') ? 1 : 0;
    m->number = 0;
    m->artlen = 0;
    m->fixed = 0;
    Snprintf(out, siz, "%s", name);
}

DISABLE_WARNING_FORMAT_NONLITERAL

/* the template 'msgid', which has one %s or two, with 'a' and 'b' in it;
   FALSE if it has no translation, unless a random number was 'drawn' for
   the name: then the English words will do */
staticfn boolean
monframe(
    char *out,
    size_t siz,
    const char *msgid,
    const struct i18n_noun *m,
    const char *a,
    const char *b,
    boolean drawn)
{
    if (i18n_xformat(out, siz, "monnam", msgid, m, a, b) >= 0)
        return TRUE;
    if (drawn)
        Snprintf(out, siz, msgid, a, b);
    return drawn;
}

RESTORE_WARNING_FORMAT_NONLITERAL

/* np = template msgid (one %s, the noun phrase) applied to np */
staticfn boolean
monwrap(
    char *np,
    size_t siz,
    const char *msgid,
    const struct i18n_noun *m,
    boolean drawn)
{
    char tmp[BUFSZ];

    if (!monframe(tmp, sizeof tmp, msgid, m, np, "", drawn))
        return FALSE;
    Snprintf(np, siz, "%s", tmp);
    return TRUE;
}

/* the adjectives of x_monnam() around np, the nearest to the noun first */
staticfn boolean
monadjs(
    char *np,
    size_t siz,
    const struct i18n_noun *m,
    const char *adjective,
    boolean invis,
    boolean saddled,
    boolean drawn)
{
    char msgid[QBUFSZ];

    if (saddled && !monwrap(np, siz, "saddled %s", m, drawn))
        return FALSE;
    if (invis && !monwrap(np, siz, "invisible %s", m, drawn))
        return FALSE;
    if (adjective) {
        Snprintf(msgid, sizeof msgid, "%s %%s", adjective);
        if (!monwrap(np, siz, msgid, m, drawn))
            return FALSE;
    }
    return TRUE;
}

/* np with its article: "the", "a" or "your" */
staticfn boolean
monarticle(
    char *out,
    size_t siz,
    const char *np,
    const struct i18n_noun *m,
    const char *kind,
    boolean drawn)
{
    if (i18n_kind(out, siz, np, m, kind))
        return TRUE;
    if (drawn)
        Snprintf(out, siz, "%s %s", kind, np);
    return drawn;
}

/* a priest or a minion, as priestname() makes the name: [article]
   [invisible] [renegade] [high or guardian] noun [of god].  The words
   around the noun are templates of context "monnam", the god follows
   as "%s of %s" */
staticfn boolean
pminion(
    struct monst *mtmp,
    int article,
    unsigned fl,
    char *out,
    size_t siz)
{
    struct permonst *mdat = mtmp->data;
    boolean aligned_priest = (mdat == &mons[PM_ALIGNED_CLERIC]),
            high_priest = (mdat == &mons[PM_HIGH_CLERIC]),
            priest = (mtmp->ispriest || aligned_priest || high_priest),
            hallu = (fl & I18N_MN_HALLU) != 0;
    struct i18n_noun m;
    char np[BUFSZ], tmp[BUFSZ], code = '\0';
    const char *kind, *god, *what = hallu ? rndmonnam(&code)
                                          : mon_pmname(mtmp);

    /* a temple priest polymorphed into something else is named by what
       it is now, as priestname() does */
    if (hallu && priest)
        what = "poohbah";
    else if (aligned_priest || high_priest)
        what = mtmp->female ? "priestess" : "priest";
    if (!monnoun(hallu ? (struct monst *) 0 : mtmp, what, np, sizeof np,
                 &m)) {
        if (!hallu)
            return FALSE;
        /* the random name has nothing to say about a poohbah */
        bogusnoun(what, priest ? '\0' : code, np, sizeof np, &m);
    }
    if ((mtmp->ispriest || aligned_priest)
            ? high_priest : (mtmp->mtame && !strcmpi(what, "Angel"))) {
        if (!monwrap(np, sizeof np, !high_priest ? "guardian %s"
                                    : hallu ? "grand %s" : "high %s",
                     &m, hallu))
            return FALSE;
    }
    if (mtmp->isminion && EMIN(mtmp)->renegade
        && !monwrap(np, sizeof np, "renegade %s", &m, hallu))
        return FALSE;
    if (mtmp->minvis && (fl & I18N_MN_INVIS)
        && !monwrap(np, sizeof np, "invisible %s", &m, hallu))
        return FALSE;
    /* the god, except for the High Priest of the Astral Plane at a
       distance */
    if (hallu || !high_priest || (fl & I18N_MN_EXACT)
        || !Is_astralevel(&u.uz) || m_next2u(mtmp)
        || program_state.gameover) {
        god = hallu ? halu_gname(mon_aligntyp(mtmp))
                    : align_gname(mon_aligntyp(mtmp));
        if (!monframe(tmp, sizeof tmp, "%s of %s", &m, np, god, hallu))
            return FALSE;
        Snprintf(np, sizeof np, "%s", tmp);
    }
    if (article == ARTICLE_NONE || bogon_is_pname(code)) {
        kind = (const char *) 0;
    } else if (article == ARTICLE_YOUR || article == ARTICLE_THE
               || (article == ARTICLE_A && high_priest)) {
        kind = "the";
    } else {
        kind = "a";
    }
    if (kind) {
        i18n_note_ex(np, &m, what, (const char *) 0);
        if (!monarticle(tmp, sizeof tmp, np, &m, kind, hallu))
            return FALSE;
        Snprintf(out, siz, "%s", tmp);
    } else {
        Snprintf(out, siz, "%s", np);
        i18n_note_ex(out, &m, what, (const char *) 0);
    }
    return TRUE;
}

/* x_monnam() in the language; 'fl' are the I18N_MN_ flags for what
   x_monnam() worked out about the monster and the request */
boolean
i18n_monnam(
    struct monst *mtmp,
    int article,
    const char *adjective,
    boolean called,
    unsigned fl,
    char *out,
    size_t siz)
{
    struct permonst *mdat = mtmp->data;
    struct i18n_noun m;
    char np[BUFSZ], tmp[BUFSZ], given[BUFSZ], key[BUFSZ], code = '\0', *p;
    const char *pm_name, *kind, *name = (const char *) 0,
               *frame = (const char *) 0;
    boolean hallu = (fl & I18N_MN_HALLU) != 0,
            mappear = (fl & I18N_MN_MAPPEAR) != 0,
            shk = (mtmp->isshk && !hallu && !mappear),
            /* shkname() doesn't care whether the caller wants no
               hallucination */
            drawn = (hallu || (shk && Hallucination
                               && !program_state.gameover)),
            invis = (fl & I18N_MN_INVIS) != 0,
            saddled = ((fl & I18N_MN_SADDLE)
                       && (mtmp->misc_worn_check & W_SADDLE) && !Blind
                       && !Hallucination),
            ranked = FALSE, name_at_start, has_adjectives;

    if (adjective && (strchr(adjective, '%') || strlen(adjective) > 40))
        return FALSE;

    /* unseen monsters: it, someone, something; never FALSE, or the caller
       would draw a random number once more */
    if (fl & I18N_MN_IT) {
        const char *it = "it";

        if (fl & I18N_MN_AUGMENT) {
            boolean s_one = humanoid(mdat) && !is_animal(mdat)
                            && !mindless(mdat);

            it = (!hallu ? s_one : !rn2(2)) ? "someone" : "something";
        }
        if (!i18n_pronoun(it, out, siz))
            Snprintf(out, siz, "%s", it);
        return TRUE;
    }
    if ((mtmp->ispriest || mtmp->isminion) && !mappear)
        return pminion(mtmp, article, fl, out, siz);

    /* the name the monster goes by; 'frame' is the template for a name
       with a noun next to it */
    if (hallu) {
        ; /* it has none */
    } else if (shk) {
        name = given; /* from shkname(), when nothing makes us give up */
        saddled = FALSE;
        if (adjective && article == ARTICLE_THE) {
            invis = FALSE;
        } else {
            adjective = (const char *) 0;
            if (mdat != &mons[PM_SHOPKEEPER] || invis)
                frame = "%s the %s";
        }
    } else if ((fl & I18N_MN_NAME) && has_mgivenname(mtmp)) {
        name = strcpy(given, MGIVENNAME(mtmp));
        /* another adventurer, "Olga the Stripling": np is the rank */
        if (is_mplayer(mdat) && (p = strstri(given, " the ")) != 0
            && i18n_mnoun("rank", p + 5, (Mgender(mtmp) == FEMALE), 1L, np,
                          sizeof np, &m.gender)) {
            m.number = 0, m.artlen = 0, m.fixed = 0;
            ranked = TRUE;
        }
        if (mdat == &mons[PM_GHOST]) {
            frame = "%s's %s";
        } else if (called) {
            frame = "%s called %s";
            if (ranked) { /* the noun is still to come */
                i18n_note_ex(np, &m, p + 5, (const char *) 0);
                *p = '\0';
                if (monframe(tmp, sizeof tmp, "%s the %s",
                             (const struct i18n_noun *) 0, given, np, FALSE))
                    name = strcpy(given, tmp);
                else
                    *p = ' ';
                ranked = FALSE;
            }
        } else if (ranked) {
            *p = '\0';
            frame = "%s the %s";
        }
    }

    /* the noun: what the monster is, or looks like */
    if (hallu)
        pm_name = rndmonnam(&code);
    else if (mappear)
        pm_name = pmname(&mons[mtmp->mappearance], Mgender(mtmp));
    else if (!name && is_mplayer(mdat) && !In_endgame(&u.uz))
        pm_name = lcase(strcpy(given, rank_of((int) mtmp->m_lev,
                                              monsndx(mdat),
                                              (boolean) mtmp->female)));
    else
        pm_name = mon_pmname(mtmp);
    if (!ranked && !monnoun(hallu ? (struct monst *) 0 : mtmp, pm_name, np,
                            sizeof np, &m)) {
        if (!hallu)
            return FALSE;
        bogusnoun(pm_name, code, np, sizeof np, &m);
    }
    if (shk)
        Strcpy(given, shkname(mtmp));
    if (name && !frame) /* the name replaces the noun */
        Snprintf(np, sizeof np, "%s", name);

    has_adjectives = (adjective != 0 || invis || saddled);
    if (!monadjs(np, sizeof np, &m, adjective, invis, saddled, drawn))
        return FALSE;

    if (frame && !strcmp(frame, "%s called %s")) {
        if (!monframe(tmp, sizeof tmp, frame, &m, np, name, drawn))
            return FALSE;
        Snprintf(np, sizeof np, "%s", tmp);
    } else if (frame) {
        /* the template has the article too, if the language wants one */
        i18n_note_ex(np, &m, pm_name, (const char *) 0);
        if (!monframe(tmp, sizeof tmp, frame, (const struct i18n_noun *) 0,
                      name, np, drawn))
            return FALSE;
        m.artlen = i18n_artlen(tmp, &m);
        m.fixed = !m.artlen;
        Snprintf(out, siz, "%s", tmp);
        i18n_note_ex(out, &m, pm_name, (const char *) 0);
        return TRUE;
    }

    /* the article, as x_monnam() chooses it */
    name_at_start = hallu ? bogon_is_pname(code)
                    : (name && !frame) ? TRUE : (boolean) type_is_pname(mdat);
    if (name_at_start && (article == ARTICLE_YOUR || !has_adjectives)) {
        if (mdat == &mons[PM_WIZARD_OF_YENDOR])
            article = ARTICLE_THE;
        else
            article = ARTICLE_NONE;
    } else if ((mdat->geno & G_UNIQ) != 0 && article == ARTICLE_A) {
        article = ARTICLE_THE;
    }
    switch (article) {
    case ARTICLE_YOUR:
        kind = "your";
        break;
    case ARTICLE_THE:
        kind = "the";
        break;
    case ARTICLE_A:
        kind = "a";
        break;
    case ARTICLE_NONE:
    default:
        kind = (const char *) 0;
        break;
    }
    if (kind) {
        i18n_note_ex(np, &m, pm_name, (const char *) 0);
        if (!monarticle(tmp, sizeof tmp, np, &m, kind, drawn))
            return FALSE;
        Snprintf(out, siz, "%s", tmp);
    } else {
        /* a bare noun has its other number to give makeplural() */
        key[0] = '\0';
        if (!has_adjectives && !name) {
            int g2;

            if (!i18n_mnoun("monster", pm_name,
                            (!hallu && Mgender(mtmp) == FEMALE), 2L, key,
                            sizeof key, &g2) || g2 != m.gender)
                key[0] = '\0';
        }
        m.fixed = name_at_start ? 1 : 0;
        Snprintf(out, siz, "%s", np);
        i18n_note_ex(out, &m, pm_name, key[0] ? key : (const char *) 0);
    }
    return TRUE;
}

/* remember a shopkeeper's name, as shkname() gives it, as a name: it takes
   no article, so a translation can put a preposition before it and drop
   the 's that s_suffix() glues on.  The gender is the shopkeeper's sex's
   form of the monster noun, for the words that agree with it */
void
i18n_shkname(struct monst *mtmp, const char *name)
{
    struct i18n_noun m;
    char tmp[BUFSZ];
    int g = -1;

    if (!i18n_names())
        return;
    (void) i18n_mnoun("monster", "shopkeeper", (Mgender(mtmp) == FEMALE), 1L,
                      tmp, sizeof tmp, &g);
    m.gender = g, m.number = 0, m.artlen = 0, m.fixed = 1;
    i18n_note(name, &m);
}

/* remember a god's name, as align_gname() gives it, as a name: it takes no
   article, so a translation can put a preposition before it and drop the 's
   that s_suffix() glues on ("la voce di Anhur").  A name that the role
   tables mark with a leading underscore is a goddess */
void
i18n_godname(const char *name, boolean female)
{
    struct i18n_noun m;

    if (!i18n_names())
        return;
    m.gender = female ? 1 : 0, m.number = 0, m.artlen = 0, m.fixed = 1;
    i18n_note(name, &m);
}

/* "himself", "herself", "itself" or "themselves" in the language, in
   place; FALSE (and unchanged) if the catalog has no word for it */
boolean
i18n_reflexive(char *buf, size_t siz)
{
    char tmp[BUFSZ];

    if (!i18n_pronoun(buf, tmp, sizeof tmp) || strlen(tmp) >= siz)
        return FALSE;
    Strcpy(buf, tmp);
    return TRUE;
}

#endif /* I18N */

/*i18n_mon.c*/
