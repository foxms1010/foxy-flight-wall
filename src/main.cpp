#include <lvgl.h>
#include <chrono>
#include <thread>

// LVGL needs a millisecond clock. On the CYD this will be Adruino's millis().
static uint32_t tick_ms() {
    using namespace std::chrono;
    static const auto start = steady_clock::now();
    return (uint32_t)duration_cast<milliseconds>(steady_clock::now() - start).count();
}

static int taps = 0;

static void on_tap(lv_event_t* e) {
    auto* label = static_cast<lv_obj_t*>(lv_event_get_user_data(e));
    lv_label_set_text_fmt(label, "Tapped %d times!", ++taps);
}

int main() {
    lv_init();
    lv_tick_set_cb(tick_ms);

    lv_sdl_window_create(320, 240);
    lv_sdl_mouse_create();          // the mouse stands in for the touchscreen

    lv_obj_t* title = lv_label_create(lv_screen_active());
    lv_label_set_text(title, "Hello, Foxy Flight Wall!");
    lv_obj_align(title, LV_ALIGN_CENTER, 0, -30);

    lv_obj_t* button = lv_button_create(lv_screen_active());
    lv_obj_align(button, LV_ALIGN_CENTER, 0, 30);
    lv_obj_t* button_label = lv_label_create(button);
    lv_label_set_text(button_label, "Tap me!");
    lv_obj_add_event_cb(button, on_tap, LV_EVENT_CLICKED, button_label);

    while (true) {
        lv_timer_handler();  // LVGL redraws and handles input here
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}