#pragma once
#include <stdint.h>

typedef enum {
    CTRL_BUTTON,
    CTRL_SLIDER,
    CTRL_ENCODER,
} control_type_t;

typedef void (*usb_dj_callback_t)(uint8_t control_id, control_type_t type,
                                   uint8_t old_value, uint8_t new_value);

int  usb_dj_init(usb_dj_callback_t cb);
int  usb_dj_poll(void);
int  usb_dj_send(const uint8_t *data, int len);
void usb_dj_close(void);
