#pragma once

#include <stdint.h>

/*
 * LED control for Hercules DJ Console MP3 e2.
 *
 * Protocol: USB bulk OUT, 3-byte MIDI packets:
 *   {0x90, note, 0x7F} = on,  {0x90, note, 0x00} = off
 *   note + 48 = blinking version
 *   {0xB0, 0x7F, 0x7F} = reset LED controller
 *
 * Note map from Mixxx source (Hercules DJ Control MP3 e2-scripts.js)
 */

/* Deck A */
#define LED_K1_A            1   /* Loop In */
#define LED_K2_A            2   /* Loop Out */
#define LED_K5_A            5   /* Hotcue 1 */
#define LED_K6_A            6   /* Hotcue 2 */
#define LED_K7_A            7   /* Hotcue 3 */
#define LED_K8_A            8   /* Hotcue 4 */
#define LED_PITCHDOWN_A    10
#define LED_PITCHUP_A      11
#define LED_CUE_A          14
#define LED_PLAY_A         15
#define LED_LISTEN_A       16   /* PFL / Headphones */
#define LED_SYNC_A         18
#define LED_SYNCFIXED_A    19   /* Master Tempo */

/* Deck B */
#define LED_K1_B           21   /* Loop In */
#define LED_K2_B           22   /* Loop Out */
#define LED_K3_B           23   /* Pad 3 */
#define LED_K4_B           24   /* Pad 4 */
#define LED_K5_B           25   /* Hotcue 1 */
#define LED_K6_B           26   /* Hotcue 2 */
#define LED_K7_B           27   /* Hotcue 3 */
#define LED_K8_B           28   /* Hotcue 4 */
#define LED_PITCHDOWN_B    30
#define LED_PITCHUP_B      31
#define LED_CUE_B          34
#define LED_PLAY_B         35
#define LED_LISTEN_B       36   /* PFL / Headphones */
#define LED_SYNC_B         38
#define LED_SYNCFIXED_B    39   /* Master Tempo */

/* Global */
#define LED_FOLDER_B       43
#define LED_FOLDER_A       44
#define LED_SCRATCH        45
#define LED_AUTOMIX        46

#define LED_NOTE_MAX       46
#define LED_BLINK_OFFSET   48

void dj_led_init(void);
void dj_led_set(uint8_t note, int on);
void dj_led_all_off(void);
void dj_led_test(void);
void dj_led_scan(void);
