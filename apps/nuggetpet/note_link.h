/* Messages between the two processors about notes sent from a phone.
 * Same frames as common/link; types 0x20-0x22 are the BSP's own. */
#ifndef NUGGETPET_NOTE_LINK_H
#define NUGGETPET_NOTE_LINK_H
#define NOTE_TEXT      360u     /* bytes of UTF-8 */
#define MSG_NOTE       0x30u    /* main -> display: type, id low, id high, text; repeated until seen */
#define MSG_NOTE_SEEN  0x31u    /* display -> main: type, id low, id high */
#define MSG_ADDRESS    0x32u    /* main -> display: type, four numbers; all 0 when there is no network */
#define MSG_WEATHER    0x33u    /* main -> display: type, tenths of a degree C low, high, humidity, battery low */
/* The phone page's remote control. A press is repeated until the display's state carries its id. */
#define MSG_REMOTE     0x34u    /* main -> display: type, id, REMOTE_*, three values */
#define MSG_PAD        0x35u    /* main -> display: type, game buttons held; repeated while a phone holds any */
#define MSG_STATE      0x36u    /* display -> main: type, last id done, full, fun, rest, love, flags, screen, alarm on, hour, minute, light, the radio's volume with 0x80 for the I2S board */
#define STATE_SIZE     13u
/* The radio. A new id is a new start; samples are numbered from 0. */
#define MSG_MUSIC      0x37u    /* main -> display: type, id, hertz (2 bytes), number of the first sample (4), samples (16 bit, one side) */
#define MSG_WANT       0x38u    /* display -> main: type, id, 0 when it will not play, first sample it has no room for (4) */
enum { REMOTE_PET = 1, REMOTE_BUTTON, REMOTE_GAME, REMOTE_RING, REMOTE_ALARM, REMOTE_LIGHT };
#define LIGHTS         "NAWBX"  /* REMOTE_LIGHT's value: her mood, green, yellow, red, off */
enum { FLAG_ASLEEP = 1, FLAG_GAME = 2, FLAG_SNOOZE = 4, FLAG_NUGGET = 8, FLAG_NO_CLOCK = 16, FLAG_SICK = 32, FLAG_DEAD = 64 };
#define SCREEN_ALARM   9u
#define SCREEN_GAME    10u      /* in MSG_STATE; the others are main.c's screen_t */
#define MSG_SONG       0x39u    /* main -> display: type, last MSG_TUNE done, what the radio does (signed, see RADIO_*), station, length of its name, the name, the song. Every second */
#define MSG_TUNE       0x3Au    /* display -> main: type, id, TUNE_*; repeated until MSG_SONG carries the id */
#define SONGS_STATION  255u     /* the station number of the songs kept on the gift; no name comes with it */
enum { TUNE_OFF, TUNE_ON, TUNE_NEXT, TUNE_PREVIOUS, TUNE_RANDOM };
enum { RADIO_OFF, RADIO_JOINING, RADIO_CALLING, RADIO_PLAYING, RADIO_NO_WIFI = -1, RADIO_NO_STATION = -2, RADIO_NO_HOME = -3 };
#define MSG_STATS      0x3Bu    /* main -> display, every second while its stats page is open: type, busy, most ever busy, MP3 (255: off), Wi-Fi module, weather, all in percent; KB of memory (2 bytes) and of flash (2) in use; 1 when the module runs; phones */
#define STATS_SIZE     12u
#define SCREEN_STATS   12u      /* in MSG_STATE */
#define MSG_BEAT       0x3Cu    /* 25 a second while the radio plays, from the side that plays it to the other: type, loudness */
#define MSG_TIME       0x3Du    /* main -> display: type, year, month, day, hour, minute, second, 1 Monday to 7 Sunday */
#define MSG_SKY        0x3Eu    /* main -> display: type, tenths of a degree C low, high, SKY_*; from the internet, every minute */
enum { SKY_CLEAR = 1, SKY_NIGHT, SKY_CLOUDS, SKY_FOG, SKY_RAIN, SKY_SNOW, SKY_STORM };
#define NAME_TEXT      40u
#define SONG_TEXT      120u
#endif
