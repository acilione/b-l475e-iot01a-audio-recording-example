#include "button.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    Button b;
    button_init(&b, false, 0);
    assert(!button_poll(&b, true, 100, 2000));
    assert(!button_poll(&b, false, 110, 2000)); /* contact bounce */
    assert(!button_poll(&b, true, 120, 2000));
    assert(!button_poll(&b, true, 145, 2000));
    assert(!button_poll(&b, true, 2119, 2000));
    assert(button_poll(&b, true, 2120, 2000));
    assert(!button_poll(&b, true, 9000, 1000)); /* same hold must not stop */
    assert(!button_poll(&b, false, 9001, 1000));
    assert(!button_poll(&b, false, 9026, 1000));
    assert(!button_poll(&b, true, 9100, 1000));
    assert(!button_poll(&b, true, 9125, 1000));
    assert(!button_poll(&b, true, 10099, 1000));
    assert(button_poll(&b, true, 10100, 1000));
    button_init(&b, true, 0);
    assert(!button_poll(&b, true, 10000, 2000)); /* held at boot */
    button_poll(&b, false, 10001, 2000);
    button_poll(&b, false, 10026, 2000);
    button_poll(&b, true, 11000, 2000);
    button_poll(&b, true, 11025, 2000);
    assert(button_poll(&b, true, 13000, 2000));
    button_init(&b, false, UINT32_MAX - 500);
    button_poll(&b, true, UINT32_MAX - 400, 1000);
    button_poll(&b, true, UINT32_MAX - 375, 1000);
    assert(!button_poll(&b, true, 598, 1000));
    assert(button_poll(&b, true, 599, 1000));
    puts("Button timing, debounce, release latch and tick wrap: PASS");
}
