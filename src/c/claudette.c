#include <pebble.h>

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

// Step 2 only: stands in for Claude until the phone code exists.
#define DEMO_DELAY_MS 2000
#define DEMO_ANSWER "The Moon is about 239,000 miles from Earth on average. " \
                    "That is roughly 30 Earths lined up side by side. " \
                    "It drifts about an inch and a half farther away each year."

static Window *s_window;
static StatusBarLayer *s_status_bar;
static GBitmap *s_logo_bitmap;      // The logo image, loaded from resources/
static BitmapLayer *s_logo_layer;   // Draws the logo on the ready screen
static TextLayer *s_title_layer;    // Large centered text
static TextLayer *s_hint_layer;     // Small text at the bottom: what Select does
static ScrollLayer *s_scroll_layer; // Lets a long answer move up and down
static TextLayer *s_answer_layer;   // The answer itself, inside the scroll layer

static AppState s_state;
static AppTimer *s_demo_timer;

// ---- Screens ---------------------------------------------------------------

static void prv_show_message(const char *title, const char *hint) {
  text_layer_set_text(s_title_layer, title);
  text_layer_set_text(s_hint_layer, hint);

  // Center the title between the status bar (or the logo, if shown) and the hint.
  GRect bounds = layer_get_bounds(window_get_root_layer(s_window));
  const bool has_logo = !layer_get_hidden(bitmap_layer_get_layer(s_logo_layer));
  const int16_t top = STATUS_BAR_LAYER_HEIGHT + (has_logo ? MARGIN + LOGO_SIZE : 0);
  const int16_t space = bounds.size.h - top - HINT_HEIGHT - MARGIN;
  const int16_t width = bounds.size.w - 2 * MARGIN;
  GSize text = graphics_text_layout_get_content_size(
      title, fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD),
      GRect(0, 0, width, space), GTextOverflowModeWordWrap, GTextAlignmentCenter);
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
      prv_show_message("Claudette", "Select to ask");
      break;
    case STATE_THINKING:
      prv_show_message("Thinking...", "Back to cancel");
      break;
    case STATE_ANSWER:
      prv_show_answer(DEMO_ANSWER);
      break;
    case STATE_ERROR:
      prv_show_message("Something went wrong", "Select to retry");
      break;
  }
}

// ---- Asking (faked until step 4) -------------------------------------------

static void prv_demo_timer_callback(void *context) {
  s_demo_timer = NULL;  // A timer is gone once it has fired
  prv_set_state(STATE_ANSWER);
  vibes_short_pulse();
}

static void prv_cancel_demo(void) {
  if (s_demo_timer) {
    app_timer_cancel(s_demo_timer);
    s_demo_timer = NULL;
  }
}

static void prv_ask(void) {
  prv_set_state(STATE_THINKING);
  s_demo_timer = app_timer_register(DEMO_DELAY_MS, prv_demo_timer_callback, NULL);
}

// ---- Buttons ---------------------------------------------------------------

static void prv_select_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_state != STATE_THINKING) {
    prv_ask();
  }
}

// Step 2 only: hold Select to see the error screen.
static void prv_select_long_click_handler(ClickRecognizerRef recognizer, void *context) {
  prv_cancel_demo();
  prv_set_state(STATE_ERROR);
}

static void prv_back_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_state == STATE_READY) {
    window_stack_pop(true);  // Closing the only window exits the app
  } else {
    prv_cancel_demo();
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
  text_layer_set_font(s_title_layer, fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD));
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
  prv_cancel_demo();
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
}

static void prv_deinit(void) {
  window_destroy(s_window);
}

int main(void) {
  prv_init();
  app_event_loop();  // Waits for button presses and timers until the app closes
  prv_deinit();
}
