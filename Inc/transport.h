#pragma once
#include <stdbool.h>
#include <stdint.h>
enum { PACKET_START = 1, PACKET_AUDIO = 2, PACKET_END = 3 };
void transport_poll(void);
bool transport_ready(void);
void transport_new_recording(void);
bool transport_send(uint32_t kind, const void *payload, uint32_t length);
