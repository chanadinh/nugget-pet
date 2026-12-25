/* The nugget's feelings. Plain C with no hardware, so it can be tested on a computer. */
#ifndef PET_H
#define PET_H
#include <stdbool.h>
#include <stdint.h>

#define PET_HEARTS 5
#define PET_LOVE_PER_HEART 20
#define PET_LOVE_FULL (PET_HEARTS * PET_LOVE_PER_HEART)
#define PET_NOTES 4

typedef struct {            /* everything that is remembered when switched off */
    uint8_t full, fun, rest;     /* 0..100 */
    uint8_t love;                /* 0..PET_LOVE_FULL, fills the hearts */
    uint8_t next_note;           /* which love note comes next */
    uint8_t asleep;
    uint8_t volume;
    uint8_t muted : 1;           /* the first bit, so progress saved by older versions still loads */
    uint8_t nugget : 1;          /* which character is on screen */
    uint8_t english : 1;
    uint8_t light : 3;           /* colour of the lights, an index in LIGHTS (note_link.h); 0 follows the mood */
    uint8_t old : 1;             /* was a setting until 0.10; a saved pet may still have it */
    uint8_t spare : 1;
} pet_t;

typedef enum { MOOD_HAPPY, MOOD_HUNGRY, MOOD_SULKY, MOOD_SLEEPY, MOOD_ASLEEP } mood_t;
typedef enum { DO_FEED, DO_HUG, DO_PLAY, DO_SLEEP } action_t;
typedef enum { DID_NOTHING, DID_EAT, DID_HUG, DID_PLAY, DID_SLEEP, DID_WAKE, NOT_HUNGRY, TOO_TIRED } result_t;

void pet_new(pet_t *p);
bool pet_valid(const pet_t *p);
void pet_second(pet_t *p, uint32_t seconds);     /* call once a second with a running count */
#define PET_AWAY_LEAST 25        /* a bit hungry, however long it was */
#define PET_MISSED (20u * 60u)
bool pet_away(pet_t *p, uint32_t minutes);       /* it was switched off for so long; true when that was about a day */
result_t pet_do(pet_t *p, action_t a);
mood_t pet_mood(const pet_t *p);
bool pet_shake(pet_t *p);                        /* a bit of fun; true when that woke it up */
void pet_talk(pet_t *p, bool again);             /* `again`: so soon after the last time that it earns little */
/* Living and dying. Only time spent switched on and awake counts towards dying. */
/* Clothes, in the order they unlock. */
typedef enum { OUTFIT_NONE, OUTFIT_SANTA, OUTFIT_EARS, OUTFIT_SATIN, OUTFIT_SHADES, OUTFIT_BROCADE, OUTFIT_MINT, OUTFIT_FLOWERS,
               OUTFIT_FLORAL, OUTFIT_PHONES, OUTFIT_AODAI, OUTFIT_NONLA, OUTFIT_BEACH, OUTFIT_HANFU, OUTFIT_WIZARD, OUTFIT_SHANGHAI,
               OUTFIT_WINGS, OUTFIT_LACE, OUTFIT_CROWN,
               OUTFIT_BEAR, OUTFIT_BUNNY, OUTFIT_RUFFLE, OUTFIT_PALM, OUTFIT_BRONZE, OUTFIT_ROSE, OUTFIT_NOIR,
               OUTFIT_ORCHID, OUTFIT_CAT, OUTFIT_COZY, OUTFIT_NAVY, OUTFIT_TET, OUTFIT_JADE, OUTFIT_DOTS, OUTFIT_GRAD, OUTFIT_CRUISE, OUTFIT_NHATBINH,
               OUTFIT_SCHOOL, OUTFIT_PAJAMA, OUTFIT_CHOIR, OUTFIT_PURPLE, OUTFIT_NIGHT,
               OUTFIT_QIPAO, OUTFIT_TRENCH, OUTFIT_RED, OUTFIT_PARADE, OUTFIT_SHELL, OUTFIT_BERET, OUTFIT_DINO, OUTFIT_OFFICE, OUTFIT_CALL,
               OUTFIT_BDAY, OUTFIT_GALLERY, OUTFIT_PILATES, OUTFIT_LEATHER,
               OUTFIT_PIANO, OUTFIT_SWAN, OUTFIT_DEER, OUTFIT_BLONDE, OUTFIT_LEOPARD, OUTFIT_BUTTERFLY, OUTFIT_ROBE, OUTFIT_SPICY, OUTFIT_REDHAIR, OUTFIT_JEWEL, OUTFIT_SHAWL,
               OUTFIT_VARSITY, OUTFIT_KITTY, OUTFIT_MARKET, OUTFIT_SCARF, OUTFIT_KHANRAN, OUTFIT_PALO, OUTFIT_CREAM, OUTFIT_RAINBOW, OUTFIT_PLAID, OUTFIT_COCO, OUTFIT_STRIPES, OUTFIT_SHORTHAIR, OUTFIT_UMBRELLA, OUTFIT_STRAW, OUTFIT_SILK,
               OUTFIT_TEADRESS, OUTFIT_CHURCH, OUTFIT_FURSCARF, OUTFIT_GREY, OUTFIT_COCOA, OUTFIT_NEWSBOY, OUTFIT_EARMUFFS, OUTFIT_BOWS, OUTFIT_WHARF,
               OUTFIT_DAISY, OUTFIT_CITY, OUTFIT_CORAL, OUTFIT_EMBROID, OUTFIT_TEAL,
               OUTFIT_PINSTRIPE, OUTFIT_GARDEN, OUTFIT_THAI, OUTFIT_LIGHTS, OUTFIT_DENIM, OUTFIT_PICNIC, OUTFIT_SWEATER, OUTFIT_OCEAN, OUTFIT_KNIT, OUTFIT_SIAM, OUTFIT_CROCHET,
               OUTFIT_SILKPJ, OUTFIT_STORE, OUTFIT_HEARTS, OUTFIT_BOAT, OUTFIT_LILY, OUTFIT_RIBBON, OUTFIT_SUNHAT, OUTFIT_SNOWY,      /* new ones at the end: the number is saved */
               OUTFITS } outfit_t;
int outfit_level(int outfit);                    /* the level it needs */
int outfit_rarity(int outfit);                   /* 0 common, 1 rare, 2 very rare, 3 legendary */
int outfit_next(int outfit, int by);            /* the one before (-1) or after (1) it, in the order of their levels */
int outfit_new(int before, int now);             /* the last one that came with these levels, or OUTFIT_NONE */
typedef struct {
    uint32_t born;               /* seconds since 2000; 0 while the clock was not known */
    uint16_t empty, ill;         /* minutes without care and with no food or fun left; minutes being sick */
    uint8_t  sick, dead, cared;  /* cared: how often since it got sick */
    uint8_t  wear;               /* an outfit_t; a new pet starts without */
} life_t;
#define LIFE_EMPTY (24u * 60u)   /* then it gets sick */
#define LIFE_ILL   (24u * 60u)   /* then it dies */
#define LIFE_AWAY  (3u * 24u * 60u)   /* switched off so long: comes back sick */
#define LIFE_CARE  4u            /* feeding and hugs that make it better, when it is not hungry any more */
typedef enum { LIFE_SAME, LIFE_SICK, LIFE_DIED } life_event_t;
bool life_valid(const life_t *l);
life_event_t life_minute(life_t *l, pet_t *p);   /* once a minute while switched on */
void life_away(life_t *l, uint32_t minutes);
bool life_care(life_t *l, const pet_t *p, result_t did);     /* true when that made it better */
void life_again(life_t *l, pet_t *p, uint32_t born);         /* a new one; settings and the next love note stay */
/* The days spent together: one counts when it was switched on that day. */
typedef struct { uint16_t days, last; } grow_t;      /* last: the day it was, since 2000 */
bool grow_day(grow_t *g, uint16_t day);          /* true on a new day */

/* Levels come from looking after it, and decide when it grows up. */
typedef struct { uint16_t points, today, day; } level_t;     /* today: how many of them were earned on `day` */
typedef enum { AGE_BABY, AGE_CHILD, AGE_GROWN } age_t;
#define LEVEL_POINTS 70u         /* for each level */
#define LEVEL_A_DAY  200u        /* no more than this in a day */
#define LEVEL_MOST   120
#define LEVEL_CHILD  5
#define LEVEL_GROWN  15
enum { EARN_FEED = 8, EARN_HUG = 3, EARN_HUG_AGAIN = 1, EARN_PLAY = 6, EARN_TALK = 8, EARN_TALK_AGAIN = 2, EARN_CURE = 20, EARN_GOAL = 10, EARN_GIFT = 10, EARN_DAY = 15 };
int level_now(const level_t *l);
unsigned level_part(const level_t *l);           /* how much of the next level is there, 0..100 */
age_t level_age(const level_t *l);
bool level_earn(level_t *l, unsigned points, uint16_t day);  /* true when it reached a new level; day 0: not known */
bool level_full(const level_t *l, uint16_t day);   /* nothing more to earn on this day */
void level_from_days(level_t *l, const grow_t *g);           /* a pet from when only the days counted */
int pet_take_note(pet_t *p);                     /* full hearts: note 0..3 and start again; else -1 */
#endif
