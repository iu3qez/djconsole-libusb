#pragma once
#include "usb_dj.h"
#include <stdint.h>

typedef struct {
    const char *name;
    uint8_t byte_offset;
    uint8_t byte_mask;
    control_type_t type;
} control_mapping_t;

#define NUM_CONTROLS 59

extern const control_mapping_t g_control_table[NUM_CONTROLS];

void mappings_process_event(uint8_t control_id, control_type_t type,
                            uint8_t old_value, uint8_t new_value);
