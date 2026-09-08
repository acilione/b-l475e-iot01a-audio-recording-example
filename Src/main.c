#include "board.h"
#include "recorder.h"
int main(void)
{
    board_init();
    recorder_init();
    for (;;) recorder_poll();
}
