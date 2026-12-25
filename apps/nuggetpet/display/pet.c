#include "pet.h"

static void add(uint8_t *v, int by, int top) {
    int n = *v + by;
    *v = (uint8_t)(n < 0 ? 0 : n > top ? top : n);
}

/* Food and fun stop falling when there is little left; life_minute() takes it from there. */
#define LITTLE 10
static void need(uint8_t *v) { if (*v > LITTLE) (*v)--; }

void pet_new(pet_t *p) {
    *p = (pet_t){ .full = 60, .fun = 70, .rest = 90, .love = 0, .volume = 3 };
}

bool pet_valid(const pet_t *p) {
    return p->full <= 100 && p->fun <= 100 && p->rest <= 100 && p->love <= PET_LOVE_FULL &&
           p->next_note < PET_NOTES && p->asleep <= 1 && p->volume <= 10 && p->light <= 4 && p->spare == 0;
}

void pet_second(pet_t *p, uint32_t s) {
    if (p->asleep) {
        if (s % 3u == 0) add(&p->rest, 1, 100);
        if (s % 600u == 0) need(&p->full);
        if (p->rest >= 100) p->asleep = 0;                /* wakes up by itself */
        return;
    }
    /* From full to hungry in about five hours, to bored in four, to sleepy in nine. */
    if (s % 240u == 0) need(&p->full);
    if (s % 200u == 0) need(&p->fun);
    if (s % 400u == 0) add(&p->rest, -1, 100);
    if (s % 300u == 0 && pet_mood(p) == MOOD_HAPPY) add(&p->love, 1, PET_LOVE_FULL);
    if (p->rest == 0) p->asleep = 1;
}

static uint8_t fell(uint8_t v, uint32_t by) { return v <= PET_AWAY_LEAST ? v : by >= (uint32_t)(v - PET_AWAY_LEAST) ? PET_AWAY_LEAST : (uint8_t)(v - by); }

bool pet_away(pet_t *p, uint32_t minutes) {
    p->full = fell(p->full, minutes / 8u);
    p->fun = fell(p->fun, minutes / 8u);
    add(&p->rest, minutes >= 600u ? 100 : (int)(minutes / 6u), 100);        /* it slept */
    if (minutes >= 60u) p->asleep = 0;
    return minutes >= PET_MISSED;
}

mood_t pet_mood(const pet_t *p) {
    if (p->asleep)     return MOOD_ASLEEP;
    if (p->rest < 20)  return MOOD_SLEEPY;
    if (p->full < 30)  return MOOD_HUNGRY;
    if (p->fun < 30)   return MOOD_SULKY;
    return MOOD_HAPPY;
}

result_t pet_do(pet_t *p, action_t a) {
    if (p->asleep) {                                      /* any care wakes it */
        p->asleep = 0;
        return DID_WAKE;
    }
    switch (a) {
    case DO_FEED:
        if (p->full >= 90) return NOT_HUNGRY;
        add(&p->full, 25, 100);
        add(&p->love, 6, PET_LOVE_FULL);
        return DID_EAT;
    case DO_HUG:
        add(&p->love, p->fun < 95 ? 4 : 1, PET_LOVE_FULL); /* less for endless hugs */
        add(&p->fun, 12, 100);
        return DID_HUG;
    case DO_PLAY:
        if (p->rest < 15) return TOO_TIRED;
        add(&p->fun, 25, 100);
        add(&p->rest, -8, 100);
        add(&p->full, -5, 100);
        add(&p->love, 5, PET_LOVE_FULL);
        return DID_PLAY;
    case DO_SLEEP:
        p->asleep = 1;
        return DID_SLEEP;
    }
    return DID_NOTHING;
}

bool pet_shake(pet_t *p) {
    const bool woke = p->asleep;
    p->asleep = 0;
    add(&p->fun, 6, 100);
    add(&p->rest, -2, 100);
    return woke;
}

void pet_talk(pet_t *p, bool again) {
    add(&p->fun, again ? 3 : 10, 100);
    add(&p->love, again ? 1 : 6, PET_LOVE_FULL);
}

int pet_take_note(pet_t *p) {
    if (p->love < PET_LOVE_FULL) return -1;
    const int note = p->next_note;
    p->next_note = (uint8_t)((note + 1) % PET_NOTES);
    p->love = 0;
    return note;
}

bool life_valid(const life_t *l) {
    return l->sick <= 1 && l->dead <= 1 && l->empty <= LIFE_EMPTY && l->ill <= LIFE_ILL && l->wear < OUTFITS;
}

static void fall_ill(life_t *l) { l->sick = 1; l->empty = l->ill = 0; l->cared = 0; }

life_event_t life_minute(life_t *l, pet_t *p) {
    if (l->dead || p->asleep) return LIFE_SAME;
    if (l->sick) {
        if (++l->ill < LIFE_ILL) return LIFE_SAME;
        l->dead = 1;
        l->sick = 0;
        l->ill = 0;
        return LIFE_DIED;
    }
    if (p->full > LITTLE && p->fun > LITTLE) { l->empty = 0; return LIFE_SAME; }
    if (++l->empty < LIFE_EMPTY) return LIFE_SAME;
    fall_ill(l);
    return LIFE_SICK;
}

void life_away(life_t *l, uint32_t minutes) {
    if (!l->dead && !l->sick && minutes >= LIFE_AWAY) fall_ill(l);
}

bool life_care(life_t *l, const pet_t *p, result_t did) {
    if (did == DID_EAT || did == DID_HUG || did == DID_PLAY) l->empty = 0;
    if (!l->sick || (did != DID_EAT && did != DID_HUG)) return false;
    if (l->cared < LIFE_CARE) l->cared++;
    if (l->cared < LIFE_CARE || p->full < 30 || p->fun < 30) return false;
    l->sick = 0;
    l->ill = 0;
    return true;
}

void life_again(life_t *l, pet_t *p, uint32_t born) {
    const pet_t was = *p;
    pet_new(p);
    p->volume = was.volume;
    p->muted = was.muted;
    p->nugget = was.nugget;
    p->english = was.english;
    p->light = was.light;
    p->headphones = was.headphones;
    p->next_note = was.next_note;
    *l = (life_t){ .born = born };
}

bool grow_day(grow_t *g, uint16_t day) {
    if (g->days && g->last == day) return false;
    g->last = day;
    if (g->days < 9999u) g->days++;
    return true;
}

/* The everyday things first, then the special ones; the crown is the last. None at 5 and 15: it grows up then. */
int outfit_level(int outfit) {
    static const uint8_t at[OUTFITS] = {
        [OUTFIT_NONE] = 1,
        [OUTFIT_SANTA] = 2, [OUTFIT_EARS] = 3, [OUTFIT_SHADES] = 4, [OUTFIT_PHONES] = 6, [OUTFIT_SATIN] = 7, [OUTFIT_COZY] = 8,
        [OUTFIT_PAJAMA] = 9, [OUTFIT_PALO] = 10, [OUTFIT_MARKET] = 11, [OUTFIT_CREAM] = 12, [OUTFIT_GREY] = 13,
        [OUTFIT_RAINBOW] = 14, [OUTFIT_COCO] = 16, [OUTFIT_STRIPES] = 17, [OUTFIT_CORAL] = 18, [OUTFIT_CALL] = 19,
        [OUTFIT_OFFICE] = 20, [OUTFIT_PILATES] = 21, [OUTFIT_BERET] = 22, [OUTFIT_BEAR] = 23, [OUTFIT_FLORAL] = 24,
        [OUTFIT_EMBROID] = 25, [OUTFIT_DOTS] = 26, [OUTFIT_PALM] = 27, [OUTFIT_KITTY] = 28, [OUTFIT_SPICY] = 29,
        [OUTFIT_SHORTHAIR] = 30, [OUTFIT_TRENCH] = 31, [OUTFIT_VARSITY] = 32, [OUTFIT_ROBE] = 33, [OUTFIT_DINO] = 34,
        [OUTFIT_WHARF] = 35, [OUTFIT_PICNIC] = 36, [OUTFIT_SWEATER] = 37, [OUTFIT_KNIT] = 38, [OUTFIT_SILKPJ] = 39,
        [OUTFIT_STORE] = 40, [OUTFIT_HEARTS] = 41,
        [OUTFIT_MINT] = 42, [OUTFIT_ROSE] = 43, [OUTFIT_RUFFLE] = 44, [OUTFIT_FLOWERS] = 45, [OUTFIT_TEADRESS] = 46,
        [OUTFIT_NAVY] = 47, [OUTFIT_BRONZE] = 48, [OUTFIT_COCOA] = 49, [OUTFIT_BEACH] = 50, [OUTFIT_CROCHET] = 51,
        [OUTFIT_CRUISE] = 52, [OUTFIT_SHELL] = 53, [OUTFIT_UMBRELLA] = 54, [OUTFIT_ORCHID] = 55, [OUTFIT_BUNNY] = 56,
        [OUTFIT_LEOPARD] = 57, [OUTFIT_PIANO] = 58, [OUTFIT_STRAW] = 59, [OUTFIT_PARADE] = 60, [OUTFIT_DAISY] = 61,
        [OUTFIT_KHANRAN] = 62, [OUTFIT_SCARF] = 63, [OUTFIT_EARMUFFS] = 64, [OUTFIT_PLAID] = 65, [OUTFIT_SCHOOL] = 66,
        [OUTFIT_CHOIR] = 67, [OUTFIT_CHURCH] = 68, [OUTFIT_JEWEL] = 69, [OUTFIT_BUTTERFLY] = 70, [OUTFIT_SWAN] = 71,
        [OUTFIT_PINSTRIPE] = 72, [OUTFIT_DENIM] = 73, [OUTFIT_GARDEN] = 74, [OUTFIT_OCEAN] = 75, [OUTFIT_BOAT] = 76,
        [OUTFIT_LILY] = 77, [OUTFIT_RIBBON] = 78,
        [OUTFIT_BROCADE] = 79, [OUTFIT_NOIR] = 80, [OUTFIT_GALLERY] = 81, [OUTFIT_CITY] = 82, [OUTFIT_RED] = 83,
        [OUTFIT_LEATHER] = 84, [OUTFIT_CAT] = 85, [OUTFIT_BLONDE] = 86, [OUTFIT_REDHAIR] = 87, [OUTFIT_TEAL] = 88,
        [OUTFIT_PURPLE] = 89, [OUTFIT_NONLA] = 90, [OUTFIT_SHAWL] = 91, [OUTFIT_SILK] = 92, [OUTFIT_NEWSBOY] = 93,
        [OUTFIT_FURSCARF] = 94, [OUTFIT_BDAY] = 95, [OUTFIT_DEER] = 96, [OUTFIT_GRAD] = 97, [OUTFIT_WIZARD] = 98,
        [OUTFIT_SHANGHAI] = 99, [OUTFIT_LIGHTS] = 100, [OUTFIT_SUNHAT] = 101, [OUTFIT_SNOWY] = 102,
        [OUTFIT_AODAI] = 103, [OUTFIT_TET] = 104, [OUTFIT_BOWS] = 105, [OUTFIT_JADE] = 106, [OUTFIT_QIPAO] = 107,
        [OUTFIT_HANFU] = 108, [OUTFIT_NHATBINH] = 109, [OUTFIT_THAI] = 110, [OUTFIT_SIAM] = 111, [OUTFIT_LACE] = 112,
        [OUTFIT_NIGHT] = 113, [OUTFIT_WINGS] = 114, [OUTFIT_CROWN] = 115 };
    return outfit >= 0 && outfit < OUTFITS ? at[outfit] : LEVEL_MOST + 1;
}

int outfit_rarity(int outfit) {
    const int level = outfit_level(outfit);
    return level >= outfit_level(OUTFIT_AODAI) ? 3 : level >= outfit_level(OUTFIT_BROCADE) ? 2 : level >= outfit_level(OUTFIT_MINT) ? 1 : 0;
}

int outfit_new(int before, int now) {
    int last = OUTFIT_NONE;
    for (int i = OUTFIT_NONE + 1; i < OUTFITS; i++)
        if (outfit_level(i) > before && outfit_level(i) <= now && outfit_level(i) > outfit_level(last)) last = i;
    return last;
}

int outfit_next(int outfit, int by) {
    int next = -1, end = OUTFIT_NONE;                        /* end: where it starts again */
    for (int i = 0; i < OUTFITS; i++) {
        const int far = (outfit_level(i) - outfit_level(outfit)) * by;
        if (far > 0 && (next < 0 || far < (outfit_level(next) - outfit_level(outfit)) * by)) next = i;
        if ((outfit_level(i) - outfit_level(end)) * by < 0) end = i;
    }
    return next < 0 ? end : next;
}

int level_now(const level_t *l) {
    const int n = 1 + l->points / (int)LEVEL_POINTS;
    return n > LEVEL_MOST ? LEVEL_MOST : n;
}

unsigned level_part(const level_t *l) { return level_now(l) == LEVEL_MOST ? 100u : l->points % LEVEL_POINTS * 100u / LEVEL_POINTS; }

age_t level_age(const level_t *l) {
    const int n = level_now(l);
    return n >= LEVEL_GROWN ? AGE_GROWN : n >= LEVEL_CHILD ? AGE_CHILD : AGE_BABY;
}

bool level_earn(level_t *l, unsigned points, uint16_t day) {
    if (day && day != l->day) { l->day = day; l->today = 0; }
    const unsigned room = l->today < LEVEL_A_DAY ? LEVEL_A_DAY - l->today : 0u;
    if (points > room) points = room;
    const int was = level_now(l);
    l->today = (uint16_t)(l->today + points);
    if (was < LEVEL_MOST) l->points = (uint16_t)(l->points + points);
    return level_now(l) != was;
}

bool level_full(const level_t *l, uint16_t day) {
    return level_now(l) < LEVEL_MOST && l->today >= LEVEL_A_DAY && (!day || day == l->day);
}

void level_from_days(level_t *l, const grow_t *g) {
    *l = (level_t){ .points = (uint16_t)(LEVEL_POINTS * (g->days >= 10u ? LEVEL_GROWN - 1u : g->days >= 4u ? LEVEL_CHILD - 1u : 0u)) };
}
