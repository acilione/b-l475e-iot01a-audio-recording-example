#include "button.h"
void button_init(Button *b, bool pressed, uint32_t now)
{
    *b = (Button){.changed_at = now, .pressed_at = now,
                  .raw = pressed, .stable = pressed, .armed = !pressed};
}
bool button_poll(Button *b, bool pressed, uint32_t now, uint32_t hold_ms)
{
    if (pressed != b->raw) { b->raw = pressed; b->changed_at = now; }
    if (b->stable != b->raw && (uint32_t)(now - b->changed_at) >= 25U) {
        b->stable = b->raw;
        if (b->stable) b->pressed_at = b->changed_at;
        else { b->fired = false; b->armed = true; }
    }
    if (b->armed && b->stable && b->raw && !b->fired &&
        (uint32_t)(now - b->pressed_at) >= hold_ms) {
        b->fired = true;
        return true;
    }
    return false;
}
