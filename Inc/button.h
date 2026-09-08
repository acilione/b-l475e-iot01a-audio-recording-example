#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef struct {
    uint32_t changed_at, pressed_at;
    bool raw, stable, fired, armed;
} Button;
/* One event per press; require release after power-up and every event. */
void button_init(Button *b, bool pressed, uint32_t now);
bool button_poll(Button *b, bool pressed, uint32_t now, uint32_t hold_ms);
