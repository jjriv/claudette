#include "audio_test.h"

#define BYTES_PER_SECOND 8000     // 8,000 samples a second, one byte each
#define HEAD_START_BYTES 8000     // Collect one second of sound before playing
#define FEED_INTERVAL_MS 20
#define MAX_WRITE_BYTES 1024      // Pebble crashes the app if one write is too big
#define VOLUME 90

static uint8_t *s_clip;           // The whole clip, filled in as it arrives
static uint32_t s_total;          // Size of the finished clip
static uint32_t s_received;       // How much has arrived from the phone
static uint32_t s_played;         // How much has been given to the speaker
static uint32_t s_chunk_size;
static bool s_is_playing;
static AppTimer *s_feed_timer;
static AudioTestDone s_done;

// Measurements, in milliseconds
static uint32_t s_first_chunk_ms;
static uint32_t s_last_chunk_ms;
static uint32_t s_sound_ends_ms;  // When the speaker will run out of sound
static uint32_t s_gap_count;
static uint32_t s_gap_total_ms;

// The seconds and milliseconds from time_ms() can roll over at different moments,
// which makes the time jump. So add up the milliseconds alone. This works as long as
// it is called at least once a second, and the feed timer below does that.
static uint32_t prv_now_ms(void) {
  static uint32_t s_clock_ms;
  static uint16_t s_last_ms;
  const uint16_t ms = time_ms(NULL, NULL);
  s_clock_ms += (ms + 1000 - s_last_ms) % 1000;
  s_last_ms = ms;
  return s_clock_ms;
}

static void prv_finished(SpeakerFinishReason reason, void *context) {
  if (!s_is_playing) {
    return;
  }
  // The first chunk starts the clock, so it is not counted in the speed.
  const uint32_t ms = s_last_chunk_ms - s_first_chunk_ms;
  const uint32_t bytes = s_received - s_chunk_size;
  const uint32_t tenths = ms ? bytes / 100 * 1000 / ms : 0;  // Tenths of a KB/s

  static char report[128];
  snprintf(report, sizeof(report),
           "%lu.%lu KB/s\nNeeds 8.0\nGaps: %lu (%lu ms)\nPiece: %lu\nEnd: %d",
           (unsigned long)(tenths / 10), (unsigned long)(tenths % 10),
           (unsigned long)s_gap_count, (unsigned long)s_gap_total_ms,
           (unsigned long)s_chunk_size, (int)reason);
  APP_LOG(APP_LOG_LEVEL_INFO, "Audio test: %s", report);

  const AudioTestDone done = s_done;
  audio_test_stop();
  done(report);
}

// Runs every 20 ms, handing over whatever sound the speaker has room for.
static void prv_feed_speaker(void *context) {
  s_feed_timer = NULL;
  const uint32_t now = prv_now_ms();

  if (s_is_playing && s_received > s_played) {
    const int32_t silence = (int32_t)(now - s_sound_ends_ms);
    uint32_t length = s_received - s_played;
    if (length > MAX_WRITE_BYTES) {
      length = MAX_WRITE_BYTES;
    }
    const uint32_t written = speaker_stream_write(s_clip + s_played, length);
    if (written > 0) {
      if (silence > 0) {
        // The speaker ran dry before this sound arrived. The start does not count.
        if (s_played > 0) {
          s_gap_count++;
          s_gap_total_ms += silence;
        }
        s_sound_ends_ms = now;
      }
      s_played += written;
      s_sound_ends_ms += written * 1000 / BYTES_PER_SECOND;
    }
  }

  if (s_played == s_total) {
    speaker_stream_close();  // Plays what is left, then calls prv_finished()
  } else {
    s_feed_timer = app_timer_register(FEED_INTERVAL_MS, prv_feed_speaker, NULL);
  }
}

bool audio_test_start(uint32_t total_bytes, AudioTestDone done) {
  audio_test_stop();
  s_clip = malloc(total_bytes);
  if (!s_clip) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "No room for %lu bytes, %lu free",
            (unsigned long)total_bytes, (unsigned long)heap_bytes_free());
    return false;
  }
  s_total = total_bytes;
  s_received = s_played = s_chunk_size = 0;
  s_gap_count = s_gap_total_ms = 0;
  s_done = done;
  // Ask Bluetooth to be quick. This uses more battery, so audio_test_stop() undoes it.
  app_comm_set_sniff_interval(SNIFF_INTERVAL_REDUCED);
  prv_feed_speaker(NULL);
  return true;
}

void audio_test_receive(uint32_t offset, const uint8_t *data, uint32_t length) {
  // A resent piece may arrive twice, so only accept the one that comes next.
  if (!s_clip || offset != s_received || length > s_total - s_received) {
    return;
  }
  memcpy(s_clip + s_received, data, length);
  s_received += length;
  s_last_chunk_ms = prv_now_ms();
  if (offset == 0) {
    s_first_chunk_ms = s_last_chunk_ms;
    s_chunk_size = length;
  }

  if (!s_is_playing && (s_received >= HEAD_START_BYTES || s_received == s_total)) {
    speaker_set_finish_callback(prv_finished, NULL);
    s_is_playing = true;
    if (!speaker_stream_open(SpeakerPcmFormat_8kHz_8bit, VOLUME)) {
      prv_finished(SpeakerFinishReasonError, NULL);
      return;
    }
    s_sound_ends_ms = prv_now_ms();
  }
}

void audio_test_stop(void) {
  if (s_feed_timer) {
    app_timer_cancel(s_feed_timer);
    s_feed_timer = NULL;
  }
  if (s_is_playing) {
    s_is_playing = false;  // Before stopping, so that prv_finished() ignores it
    speaker_stop();
  }
  if (s_clip) {
    free(s_clip);
    s_clip = NULL;
    app_comm_set_sniff_interval(SNIFF_INTERVAL_NORMAL);
  }
}
