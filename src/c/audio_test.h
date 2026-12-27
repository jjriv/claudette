#pragma once
#include <pebble.h>

// Plays a clip while it is still arriving from the phone, and measures how well that went.

typedef void (*AudioTestDone)(const char *report);

// Call when a new clip starts. Returns false if there is no room or no speaker.
bool audio_test_start(uint32_t total_bytes, AudioTestDone done);

// Call with each piece of the clip.
void audio_test_receive(uint32_t offset, const uint8_t *data, uint32_t length);

// Stops the sound and frees the memory. Safe to call at any time.
void audio_test_stop(void);
