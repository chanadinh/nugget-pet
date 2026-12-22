#ifndef BOTTLENOSE_H
#define BOTTLENOSE_H
/* The Bottlenose Wi-Fi Orca on the Orca UART. It runs module/gift/main.py, which makes
 * the gift's own network and phone page; this passes notes, the alarm and the remote
 * control on to the display, and starts the module when it does not start by itself. */
void bottlenose_init(void);
void bottlenose_poll(void);
#endif
