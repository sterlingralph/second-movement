/*
 * MIT License
 *
 * Copyright (c) 2022 Mikhail Svarichevsky
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include <stdlib.h>
#include <string.h>
#include "databank_face.h"
#include "watch.h"
#include "watch_common_display.h"

// The data lives in databank_private.h, which git ignores. Without it, the dummy example is used.
#if __has_include("databank_private.h")
#include "databank_private.h"
#else
#include "databank_private.example.h"
#endif
//we show 6 characters per screen

// Catches a missing comma or a label without data, either of which shifts every later entry.
_Static_assert(sizeof(pi_data) / sizeof(pi_data[0]) % 2 == 0,
               "pi_data needs label/data pairs: check for a missing comma");

const int databank_num_pages = (sizeof(pi_data) / sizeof(char*) / 2);

struct {
    uint8_t current_word;
    uint8_t databank_page;
    bool animating;
} databank_state;

void databank_face_setup(uint8_t watch_face_index, void ** context_ptr) {
    // These next two lines just silence the compiler warnings associated with unused parameters.
    // We have no use for the settings or the watch_face_index, so we make that explicit here.
    (void) context_ptr;
    (void) watch_face_index;
    // At boot, context_ptr will be NULL indicating that we don't have anyplace to store our context.
}

void databank_face_activate(void *context) {
    // same as above: silence the warning, we don't need to check the settings.
    (void) context;
    // we do however need to set some things in our context. Here we cast it to the correct type...
    databank_state.current_word = 0;
    databank_state.animating = true;
}

static void display(void)
{
    const char *label = pi_data[databank_state.databank_page * 2 + 0];
    const char *data = pi_data[databank_state.databank_page * 2 + 1];
    int page = databank_state.current_word;
    char buf[7];

    watch_display_text(WATCH_POSITION_TOP_LEFT, label);
    snprintf(buf, sizeof(buf), "%2d", page);
    watch_display_text(WATCH_POSITION_TOP_RIGHT, buf);
    // only 6 characters per page; pad short words with spaces to clear old digits
    snprintf(buf, sizeof(buf), "%-6.6s", data + page * 6);
    watch_display_text(WATCH_POSITION_BOTTOM, buf);
}

bool databank_face_loop(movement_event_t event, void *context) {
    (void) context;
    size_t data_length = strlen(pi_data[databank_state.databank_page * 2 + 1]);
    // an empty entry still has one (blank) word
    int max_words = data_length ? (data_length - 1) / 6 + 1 : 1;

    switch (event.event_type) {
        case EVENT_ACTIVATE:
             display();
             break;
        case EVENT_TICK:
            break;
        case EVENT_LIGHT_BUTTON_UP:
            databank_state.current_word = (databank_state.current_word + max_words - 1) % max_words;
            display();
            break;
        case EVENT_LIGHT_LONG_PRESS:
            databank_state.databank_page = (databank_state.databank_page + databank_num_pages - 1) % databank_num_pages;
            databank_state.current_word = 0;
            display();
            break;
        case EVENT_ALARM_LONG_PRESS:
            databank_state.databank_page = (databank_state.databank_page + 1) % databank_num_pages;
            databank_state.current_word = 0;
            display();
            break;
        case EVENT_ALARM_BUTTON_UP:
            databank_state.current_word = (databank_state.current_word + 1) % max_words;
            display();
            break;
        case EVENT_LOW_ENERGY_UPDATE:
            // This low energy mode update occurs once a minute, if the watch face is in the
            // foreground when Movement enters low energy mode. We have the option of supporting
            // this mode, but since our watch face animates once a second, the "Hello there" face
            // isn't very useful in this mode. So we choose not to support it. (continued below)
            break;
        case EVENT_TIMEOUT:
            // ... Instead, we respond to the timeout event. This event happens after a configurable
            // interval on screen (1-30 minutes). The watch will give us this event as a chance to
            // resign control if we want to, and in this case, we do.
            // This function will return the watch to the first screen (usually a simple clock),
            // and it will do it long before the watch enters low energy mode. This ensures we
            // won't be on screen, and thus opts us out of getting the EVENT_LOW_ENERGY_UPDATE above.
            movement_move_to_face(0);
            break;
        case EVENT_LIGHT_BUTTON_DOWN:
            // don't light up every time light is hit
            break;
        default:
            movement_default_loop_handler(event);
            break;
    }

    return true;
}

void databank_face_resign(void *context) {
    // our watch face, like most watch faces, has nothing special to do when resigning.
    // watch faces that enable a peripheral or interact with a sensor may want to turn it off here.
    (void) context;
}
