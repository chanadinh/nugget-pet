#ifndef BATTERY_H
#define BATTERY_H
/* Estimated charge, 0..100, from the voltage of a resting single lithium cell. */
int battery_percent(int millivolts);
#endif
