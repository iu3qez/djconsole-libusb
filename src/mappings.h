#pragma once
#include "usb_dj.h"

void mappings_process_event(uint8_t control_id, control_type_t type,
                            uint8_t old_value, uint8_t new_value);
