/* SPDX-License-Identifier: MPL-2.0 */
#include <afterlight/input.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
#define CHECK(x)                                                                                                       \
    do {                                                                                                               \
        if (!(x)) {                                                                                                    \
            fprintf(stderr, "Input %d: %s\n", __LINE__, #x);                                                           \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)
int main(void) {
    af_input_map m = af_input_map_default(), loaded = {0};
    af_input_sample s = {0};
    s.keys[AF_KEY_W] = true;
    CHECK(af_input_value(&m, &s, "MoveY") == 1);
    s.axes[0] = .1f;
    CHECK(af_input_value(&m, &s, "MoveX") == 0);
    s.axes[0] = .59f;
    CHECK(fabsf(af_input_value(&m, &s, "MoveX") - .5f) < .001f);
    s.buttons[0] = true;
    CHECK(af_input_value(&m, &s, "Jump") == 1);
    af_action_binding b = m.bindings[4];
    b.positive_key = AF_KEY_F;
    CHECK(af_input_bind(&m, b));
    s.buttons[0] = false;
    s.keys[AF_KEY_SPACE] = true;
    CHECK(af_input_value(&m, &s, "Jump") == 0);
    s.keys[AF_KEY_F] = true;
    CHECK(af_input_value(&m, &s, "Jump") == 1);
    af_asset_error e;
    CHECK(af_input_map_save("input-test.json", &m, &e) && af_input_map_load("input-test.json", &loaded, &e));
    CHECK(loaded.count == m.count && af_input_value(&loaded, &s, "Jump") == 1);
    b.deadzone = NAN;
    CHECK(!af_input_bind(&m, b));
    FILE *f = fopen("input-test.json", "wb");
    CHECK(f);
    fputs("[{\"name\":\"bad\"}]", f);
    fclose(f);
    CHECK(!af_input_map_load("input-test.json", &loaded, &e) && loaded.count == m.count);
    remove("input-test.json");

    /* Action pressed & chord detection */
    af_input_sample sp = {0};
    sp.keys[AF_KEY_LEFT_CONTROL] = true;
    sp.pressed[AF_KEY_Z] = true;
    CHECK(af_input_chord_pressed(&sp, AF_KEY_LEFT_CONTROL, AF_KEY_Z));
    CHECK(!af_input_chord_pressed(&sp, AF_KEY_LEFT_SHIFT, AF_KEY_Z));
    sp.pressed[AF_KEY_F] = true;
    CHECK(af_input_action_pressed(&m, &sp, "Jump"));

    /* Input buffer */
    af_input_buffer buf = {0};
    af_input_buffer_record(&buf, "Jump", 0.15f);
    CHECK(af_input_buffer_active(&buf, "Jump"));
    af_input_buffer_update(&buf, 0.10f);
    CHECK(af_input_buffer_active(&buf, "Jump"));
    CHECK(af_input_buffer_consume(&buf, "Jump"));
    CHECK(!af_input_buffer_active(&buf, "Jump"));
    af_input_buffer_record(&buf, "Dash", 0.10f);
    af_input_buffer_update(&buf, 0.12f);
    CHECK(!af_input_buffer_active(&buf, "Dash"));

    /* Coyote timer */
    af_coyote_timer coy = af_coyote_timer_init(0.12f);
    af_coyote_timer_update(&coy, true, 0.016f);
    CHECK(af_coyote_timer_active(&coy));
    af_coyote_timer_update(&coy, false, 0.08f);
    CHECK(af_coyote_timer_active(&coy));
    af_coyote_timer_consume(&coy);
    CHECK(!af_coyote_timer_active(&coy));

    /* Double-tap detector */
    af_double_tap dtap = af_double_tap_init(0.25f);
    CHECK(!af_double_tap_update(&dtap, true, 0.016f));
    CHECK(!af_double_tap_update(&dtap, false, 0.10f));
    CHECK(af_double_tap_update(&dtap, true, 0.05f));
    /* Expired interval does not trigger */
    CHECK(!af_double_tap_update(&dtap, true, 0.016f));
    CHECK(!af_double_tap_update(&dtap, false, 0.30f));
    CHECK(!af_double_tap_update(&dtap, true, 0.016f));

    puts("Input actions: bindings, buffering, coyote timer, double-tap, chords and persistence passed.");
    return 0;
}
