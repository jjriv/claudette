#include <pebble.h>
#include "audio_test.h"

// Claudette has one window that is always in exactly one of these states.
// To change what is on screen, call prv_set_state().
typedef enum {
  STATE_READY,     // Waiting for the user to ask something
  STATE_THINKING,  // Waiting for an answer
  STATE_ANSWER,    // Showing an answer, which can be scrolled
  STATE_ERROR,     // Something went wrong
} AppState;

#define MARGIN 6
#define HINT_HEIGHT 24
#define LOGO_SIZE 84
#define MAX_TEXT_HEIGHT 2000
#define MAX_QUESTION_BYTES 256
#define MAX_ANSWER_BYTES 1280  // Room for MAX_ANSWER_CHARS in src/pkjs/claude.js
#define ANSWER_TIMEOUT_MS 30000
#define MAX_AUDIO_BYTES 4000  // Largest piece of sound in one message

static Window *s_window;
static StatusBarLayer *s_status_bar;
static GBitmap *s_logo_bitmap;      // The logo image, loaded from resources/
static BitmapLayer *s_logo_layer;   // Draws the logo on the ready screen
static TextLayer *s_title_layer;    // Large centered text
static TextLayer *s_hint_layer;     // Small text at the bottom: what Select does
static ScrollLayer *s_scroll_layer; // Lets a long answer move up and down
static TextLayer *s_answer_layer;   // The answer itself, inside the scroll layer

static AppState s_state;
static DictationSession *s_dictation;         // Pebble's voice input
static char s_question[MAX_QUESTION_BYTES];   // What the user said
static char s_answer[MAX_ANSWER_BYTES];       // What the phone replied
static const char *s_error_message;           // Shown on the error screen
static bool s_phone_ready;                    // The phone code has said it is running
static int32_t s_request_id;                  // Goes up by one with each question
static AppTimer *s_timeout_timer;             // Gives up if no answer comes

// ---- Screens ---------------------------------------------------------------

static void prv_show_message(const char *title, const char *font_key, const char *hint) {
  const GFont font = fonts_get_system_font(font_key);
  text_layer_set_font(s_title_layer, font);
  text_layer_set_text(s_title_layer, title);
  text_layer_set_text(s_hint_layer, hint);

  // Center the title between the status bar (or the logo, if shown) and the hint.
  GRect bounds = layer_get_bounds(window_get_root_layer(s_window));
  const bool has_logo = !layer_get_hidden(bitmap_layer_get_layer(s_logo_layer));
  const int16_t top = STATUS_BAR_LAYER_HEIGHT + (has_logo ? MARGIN + LOGO_SIZE : 0);
  const int16_t space = bounds.size.h - top - HINT_HEIGHT - MARGIN;
  const int16_t width = bounds.size.w - 2 * MARGIN;
  GSize text = graphics_text_layout_get_content_size(
      title, font, GRect(0, 0, width, space), GTextOverflowModeTrailingEllipsis,
      GTextAlignmentCenter);
  layer_set_frame(text_layer_get_layer(s_title_layer),
                  GRect(MARGIN, top + (space - text.h) / 2, width, text.h + MARGIN));
}

static void prv_show_answer(const char *answer) {
  const int16_t width = layer_get_bounds(scroll_layer_get_layer(s_scroll_layer)).size.w;

  // Give the text plenty of room, then shrink the scroll area to what it used.
  text_layer_set_size(s_answer_layer, GSize(width - 2 * MARGIN, MAX_TEXT_HEIGHT));
  text_layer_set_text(s_answer_layer, answer);
  const int16_t height = text_layer_get_content_size(s_answer_layer).h + 2 * MARGIN;
  text_layer_set_size(s_answer_layer, GSize(width - 2 * MARGIN, height));
  scroll_layer_set_content_size(s_scroll_layer, GSize(width, height));
  scroll_layer_set_content_offset(s_scroll_layer, GPointZero, false);
}

static void prv_set_state(AppState state) {
  s_state = state;

  // The answer screen uses the scroll layer. Every other screen uses title + hint.
  const bool is_answer = (state == STATE_ANSWER);
  layer_set_hidden(scroll_layer_get_layer(s_scroll_layer), !is_answer);
  layer_set_hidden(bitmap_layer_get_layer(s_logo_layer), state != STATE_READY);

  // The ready screen is white on black to suit the logo. The rest are easier to
  // read as black on white.
  const bool is_dark = (state == STATE_READY);
  const GColor text_color = is_dark ? GColorWhite : GColorBlack;
  window_set_background_color(s_window, is_dark ? GColorBlack : GColorWhite);
  text_layer_set_text_color(s_title_layer, text_color);
  text_layer_set_text_color(s_hint_layer, text_color);

  layer_set_hidden(text_layer_get_layer(s_title_layer), is_answer);
  layer_set_hidden(text_layer_get_layer(s_hint_layer), is_answer);

  switch (state) {
    case STATE_READY:
      prv_show_message("Claudette", FONT_KEY_GOTHIC_28_BOLD, "Select to ask");
      break;
    case STATE_THINKING:
      prv_show_message(s_question, FONT_KEY_GOTHIC_24_BOLD, "Thinking...");
      break;
    case STATE_ANSWER:
      prv_show_answer(s_answer);
      break;
    case STATE_ERROR:
      prv_show_message(s_error_message, FONT_KEY_GOTHIC_28_BOLD, "Select to retry");
      break;
  }
}

static void prv_show_error(const char *message) {
  s_error_message = message;
  prv_set_state(STATE_ERROR);
}

// ---- Messages to and from the phone ----------------------------------------
// The other half of this conversation is in src/pkjs/index.js.

static void prv_timeout_callback(void *context) {
  s_timeout_timer = NULL;  // A timer is gone once it has fired
  audio_test_stop();
  prv_show_error("No answer from phone");
}

static void prv_cancel_timeout(void) {
  if (s_timeout_timer) {
    app_timer_cancel(s_timeout_timer);
    s_timeout_timer = NULL;
  }
}

static void prv_request_failed(const char *message) {
  prv_cancel_timeout();
  prv_show_error(message);
}

// Is this message about the question on screen, not one the user has cancelled?
static bool prv_is_current_request(DictionaryIterator *message) {
  const Tuple *id = dict_find(message, MESSAGE_KEY_RequestId);
  return s_state == STATE_THINKING && id && id->value->int32 == s_request_id;
}

static void prv_transmit_question(void) {
  DictionaryIterator *message;
  AppMessageResult result = app_message_outbox_begin(&message);
  if (result == APP_MSG_OK) {
    dict_write_cstring(message, MESSAGE_KEY_Question, s_question);
    dict_write_int32(message, MESSAGE_KEY_RequestId, s_request_id);
    result = app_message_outbox_send();
  }
  if (result != APP_MSG_OK) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "Could not send question: %d", (int)result);
    prv_request_failed("Couldn't reach phone");
  }
}

static void prv_send_question(void) {
  s_request_id++;
  prv_set_state(STATE_THINKING);
  s_timeout_timer = app_timer_register(ANSWER_TIMEOUT_MS, prv_timeout_callback, NULL);
  // If the phone code is still starting, prv_inbox_received() sends this later.
  if (s_phone_ready) {
    prv_transmit_question();
  }
}

// ---- Audio test (hold Select on the ready screen) --------------------------

static void prv_audio_test_done(const char *report) {
  prv_cancel_timeout();
  snprintf(s_answer, sizeof(s_answer), "%s", report);
  prv_set_state(STATE_ANSWER);
}

static void prv_ask_for_audio_test(void) {
  if (speaker_is_muted()) {
    prv_show_error("Speaker is muted");
    return;
  }
  if (!s_phone_ready) {
    prv_show_error("Phone not ready yet");
    return;
  }
  s_request_id++;
  snprintf(s_question, sizeof(s_question), "Audio test");
  prv_set_state(STATE_THINKING);
  s_timeout_timer = app_timer_register(ANSWER_TIMEOUT_MS, prv_timeout_callback, NULL);

  DictionaryIterator *message;
  if (app_message_outbox_begin(&message) != APP_MSG_OK) {
    prv_request_failed("Couldn't reach phone");
    return;
  }
  dict_write_int32(message, MESSAGE_KEY_AudioTest, 1);
  dict_write_int32(message, MESSAGE_KEY_RequestId, s_request_id);
  app_message_outbox_send();
}

static void prv_audio_received(DictionaryIterator *message, const Tuple *data) {
  const Tuple *offset = dict_find(message, MESSAGE_KEY_AudioOffset);
  const Tuple *total = dict_find(message, MESSAGE_KEY_AudioTotal);
  if (!offset || !total) {
    return;
  }
  if (offset->value->int32 == 0 &&
      !audio_test_start(total->value->int32, prv_audio_test_done)) {
    prv_request_failed("Not enough memory");
    return;
  }
  // Sound is arriving, so give the rest of it a fresh 30 seconds.
  if (s_timeout_timer) {
    app_timer_reschedule(s_timeout_timer, ANSWER_TIMEOUT_MS);
  }
  audio_test_receive(offset->value->int32, data->value->data, data->length);
}

// ---- Receiving messages ----------------------------------------------------

// Pebble calls this when a message arrives from the phone.
static void prv_inbox_received(DictionaryIterator *message, void *context) {
  if (dict_find(message, MESSAGE_KEY_PhoneReady) && !s_phone_ready) {
    s_phone_ready = true;
    if (s_state == STATE_THINKING) {
      prv_transmit_question();  // This question was waiting for the phone
    }
  }

  const Tuple *answer = dict_find(message, MESSAGE_KEY_Answer);
  if (answer && prv_is_current_request(message)) {
    prv_cancel_timeout();
    // Like the transcription, the message is only valid inside this function.
    snprintf(s_answer, sizeof(s_answer), "%s", answer->value->cstring);
    prv_set_state(STATE_ANSWER);
    vibes_short_pulse();
  }

  const Tuple *error = dict_find(message, MESSAGE_KEY_Error);
  if (error && prv_is_current_request(message)) {
    // There is no answer to show, so keep the phone's explanation in its place.
    snprintf(s_answer, sizeof(s_answer), "%s", error->value->cstring);
    prv_request_failed(s_answer);
  }

  const Tuple *audio = dict_find(message, MESSAGE_KEY_AudioData);
  if (audio && prv_is_current_request(message)) {
    prv_audio_received(message, audio);
  }
}

// Pebble calls this when a message arrived but could not be read, such as one too big.
static void prv_inbox_dropped(AppMessageResult reason, void *context) {
  APP_LOG(APP_LOG_LEVEL_ERROR, "Message from phone dropped: %d", (int)reason);
}

// Pebble calls this when our message did not reach the phone.
static void prv_outbox_failed(DictionaryIterator *message, AppMessageResult reason,
                              void *context) {
  APP_LOG(APP_LOG_LEVEL_ERROR, "Question not delivered: %d", (int)reason);
  if (prv_is_current_request(message)) {
    prv_request_failed("Couldn't reach phone");
  }
}

static void prv_messages_init(void) {
  // Set the callbacks before opening, so that no early message is missed.
  app_message_register_inbox_received(prv_inbox_received);
  app_message_register_inbox_dropped(prv_inbox_dropped);
  app_message_register_outbox_failed(prv_outbox_failed);

  // Make room for the largest message in each direction: a piece of sound with
  // three numbers coming in, and a question with one number going out.
  const AppMessageResult result = app_message_open(
      dict_calc_buffer_size(4, MAX_AUDIO_BYTES, sizeof(int32_t), sizeof(int32_t),
                            sizeof(int32_t)),
      dict_calc_buffer_size(2, sizeof(s_question), sizeof(int32_t)));
  if (result != APP_MSG_OK) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "Could not open messages: %d", (int)result);
  }
}

// ---- Voice input -----------------------------------------------------------

// Pebble calls this when its listening screen closes, for any reason.
static void prv_dictation_callback(DictationSession *session, DictationSessionStatus status,
                                   char *transcription, void *context) {
  switch (status) {
    case DictationSessionStatusSuccess:
      // transcription is only valid inside this function, so keep our own copy.
      snprintf(s_question, sizeof(s_question), "%s", transcription);
      prv_send_question();
      break;
    case DictationSessionStatusFailureTranscriptionRejected:
    case DictationSessionStatusFailureTranscriptionRejectedWithError:
      prv_set_state(STATE_READY);  // The user pressed Back, so this is not an error
      break;
    case DictationSessionStatusFailureNoSpeechDetected:
      prv_show_error("I didn't hear anything");
      break;
    case DictationSessionStatusFailureConnectivityError:
      prv_show_error("No phone or internet");
      break;
    case DictationSessionStatusFailureDisabled:
      prv_show_error("Voice is off in the Pebble app");
      break;
    default:
      APP_LOG(APP_LOG_LEVEL_ERROR, "Dictation failed with status %d", (int)status);
      prv_show_error("Voice input failed");
      break;
  }
}

static void prv_ask(void) {
  // Without this check, Pebble takes several seconds to notice there is no phone.
  if (!connection_service_peek_pebble_app_connection()) {
    prv_show_error("Phone not connected");
    return;
  }
  // Create the session on first use, and keep it for later questions.
  if (!s_dictation) {
    s_dictation = dictation_session_create(sizeof(s_question), prv_dictation_callback, NULL);
    if (!s_dictation) {
      prv_show_error("Voice input failed");
      return;
    }
    // Skip "is this right?", and use our own error screen instead of Pebble's.
    dictation_session_enable_confirmation(s_dictation, false);
    dictation_session_enable_error_dialogs(s_dictation, false);
  }
  dictation_session_start(s_dictation);
}

// ---- Buttons ---------------------------------------------------------------

static void prv_select_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_state != STATE_THINKING) {
    prv_ask();
  }
}

static void prv_select_long_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_state == STATE_READY) {
    prv_ask_for_audio_test();
  }
}

static void prv_back_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_state == STATE_READY) {
    window_stack_pop(true);  // Closing the only window exits the app
  } else {
    prv_cancel_timeout();
    audio_test_stop();
    prv_set_state(STATE_READY);
  }
}

// The scroll layer handles Up and Down itself, then calls this for the rest.
static void prv_click_config_provider(void *context) {
  window_single_click_subscribe(BUTTON_ID_SELECT, prv_select_click_handler);
  window_long_click_subscribe(BUTTON_ID_SELECT, 0, prv_select_long_click_handler, NULL);
  window_single_click_subscribe(BUTTON_ID_BACK, prv_back_click_handler);
}

// ---- Window setup ----------------------------------------------------------

static void prv_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);

  s_logo_bitmap = gbitmap_create_with_resource(RESOURCE_ID_LOGO);
  s_logo_layer = bitmap_layer_create(
      GRect((bounds.size.w - LOGO_SIZE) / 2, STATUS_BAR_LAYER_HEIGHT + MARGIN,
            LOGO_SIZE, LOGO_SIZE));
  bitmap_layer_set_bitmap(s_logo_layer, s_logo_bitmap);
  layer_add_child(root, bitmap_layer_get_layer(s_logo_layer));

  s_title_layer = text_layer_create(GRectZero);  // Positioned by prv_show_message()
  text_layer_set_background_color(s_title_layer, GColorClear);
  text_layer_set_overflow_mode(s_title_layer, GTextOverflowModeTrailingEllipsis);
  text_layer_set_text_alignment(s_title_layer, GTextAlignmentCenter);
  layer_add_child(root, text_layer_get_layer(s_title_layer));

  s_hint_layer = text_layer_create(
      GRect(0, bounds.size.h - HINT_HEIGHT - MARGIN, bounds.size.w, HINT_HEIGHT));
  text_layer_set_background_color(s_hint_layer, GColorClear);
  text_layer_set_font(s_hint_layer, fonts_get_system_font(FONT_KEY_GOTHIC_18));
  text_layer_set_text_alignment(s_hint_layer, GTextAlignmentCenter);
  layer_add_child(root, text_layer_get_layer(s_hint_layer));

  s_scroll_layer = scroll_layer_create(
      GRect(0, STATUS_BAR_LAYER_HEIGHT, bounds.size.w,
            bounds.size.h - STATUS_BAR_LAYER_HEIGHT));
  scroll_layer_set_callbacks(s_scroll_layer, (ScrollLayerCallbacks) {
    .click_config_provider = prv_click_config_provider,
  });
  scroll_layer_set_click_config_onto_window(s_scroll_layer, window);
  scroll_layer_set_shadow_hidden(s_scroll_layer, true);  // Its shading covers the text
  layer_add_child(root, scroll_layer_get_layer(s_scroll_layer));

  s_answer_layer = text_layer_create(GRect(MARGIN, 0, bounds.size.w - 2 * MARGIN, 0));
  text_layer_set_font(s_answer_layer, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
  scroll_layer_add_child(s_scroll_layer, text_layer_get_layer(s_answer_layer));

  s_status_bar = status_bar_layer_create();  // Shows the time
  layer_add_child(root, status_bar_layer_get_layer(s_status_bar));

  prv_set_state(STATE_READY);
}

static void prv_window_unload(Window *window) {
  prv_cancel_timeout();
  audio_test_stop();
  if (s_dictation) {
    dictation_session_destroy(s_dictation);
    s_dictation = NULL;
  }
  status_bar_layer_destroy(s_status_bar);
  text_layer_destroy(s_answer_layer);
  scroll_layer_destroy(s_scroll_layer);
  text_layer_destroy(s_hint_layer);
  text_layer_destroy(s_title_layer);
  bitmap_layer_destroy(s_logo_layer);
  gbitmap_destroy(s_logo_bitmap);
}

// ---- App start and end -----------------------------------------------------

static void prv_init(void) {
  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load = prv_window_load,
    .unload = prv_window_unload,
  });
  window_stack_push(s_window, true);
  prv_messages_init();  // After the window, because messages change the screen
}

static void prv_deinit(void) {
  window_destroy(s_window);
}

int main(void) {
  prv_init();
  app_event_loop();  // Waits for buttons, speech and messages until the app closes
  prv_deinit();
}
