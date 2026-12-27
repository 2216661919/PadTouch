#pragma once
#include <stdbool.h>
#include <stdint.h>

// Advisory messages only. There is deliberately no arbitrary payload API.
bool pt_hints_enabled(void);
bool pt_hint_show(void);
bool pt_hint_blur(uint32_t window);
