#include "scene_serialization.h"

#include "teletype.h"
#include "util.h"

#define STATE_DESC 0
#define STATE_POUND 1
#define STATE_POUND_IGNORE 2
#define STATE_SCRIPT 3
#define STATE_PATTERNS 4
#define STATE_GRID 5

uint8_t grid_state = 0;
uint16_t grid_count = 0;
uint8_t grid_num = 0;

// internal test functions to make sure serializer struct is filled out
bool check_serializer(tt_serializer_t* stream);
bool check_deserializer(tt_deserializer_t* stream);

// internal helper functions for grid data serialization
void serialize_grid(tt_serializer_t* stream, scene_state_t* scene);
void deserialize_grid(tt_deserializer_t* stream, scene_state_t* scene, char c);

static int serialize_pattern_rows(scene_state_t* scene) {
    if (PATTERN_LENGTH <= 64) return PATTERN_LENGTH;

    for (int b = 0; b < PATTERN_COUNT; b++) {
        if (ss_get_pattern_len(scene, b) > 64 || ss_get_pattern_start(scene, b) > 63 ||
            ss_get_pattern_end(scene, b) > 63) {
            return PATTERN_LENGTH;
        }
        for (int l = 64; l < PATTERN_LENGTH; l++) {
            if (ss_get_pattern_val(scene, b, l) != 0) { return PATTERN_LENGTH; }
        }
    }

    return 64;
}

static int16_t parse_script_section_token(const char* token) {
    if (!token || token[0] == '\0') { return NO_SCRIPT; }

    if (token[0] >= '1' && token[0] <= '9' && token[1] == '\0') {
        return token[0] - '1';
    }

    // Numeric aliases for library scripts:
    // #10..#14 are the same scripts as #A..#E.
    if (token[0] == '1' && token[1] >= '0' && token[1] <= '4' &&
        token[2] == '\0') {
        return (token[1] - '0') + 9;
    }

    if (token[0] >= 'A' && token[0] <= 'Z' && token[1] == '\0') {
        return (token[0] - 'A') + 9;
    }

    return NO_SCRIPT;
}


void serialize_scene(tt_serializer_t* stream, scene_state_t* scene,
                     char (*text)[SCENE_TEXT_LINES][SCENE_TEXT_CHARS]) {
    if (!check_serializer(stream)) { return; }

    char blank = 0;
    for (int l = 0; l < SCENE_TEXT_LINES; l++) {
        size_t line_length = strlen((*text)[l]);
        if (line_length > 0) {
            stream->write_buffer(stream->data, (uint8_t*)((*text)[l]),
                                 line_length);
            stream->write_char(stream->data, '\n');
            blank = 0;
        }
        else if (!blank) {
            stream->write_char(stream->data, '\n');
            blank = 1;
        }
    }

    char input[36];
    for (int s = 0; s < EDITABLE_SCRIPT_COUNT; s++) {
        stream->write_char(stream->data, '\n');
        stream->write_char(stream->data, '\n');
        stream->write_char(stream->data, '#');
        if (s == METRO_SCRIPT)
            stream->write_char(stream->data, 'M');
        else if (s == INIT_SCRIPT)
            stream->write_char(stream->data, 'I');
        else if (s < 9) { stream->write_char(stream->data, s + '1'); }
        else { stream->write_char(stream->data, (s - 9) + 'A'); }

        for (int l = 0; l < ss_get_script_len(scene, s); l++) {
            stream->write_char(stream->data, '\n');
            print_command(ss_get_script_command(scene, s, l), input);
            stream->write_buffer(stream->data, (uint8_t*)input, strlen(input));
        }
    }

    stream->write_char(stream->data, '\n');
    stream->write_char(stream->data, '\n');
    stream->write_char(stream->data, '#');
    stream->write_char(stream->data, 'P');
    stream->write_char(stream->data, '\n');

    for (int b = 0; b < PATTERN_COUNT; b++) {
        itoa(ss_get_pattern_len(scene, b), input, 10);
        stream->write_buffer(stream->data, (uint8_t*)input, strlen(input));
        if (b == PATTERN_COUNT - 1)
            stream->write_char(stream->data, '\n');
        else
            stream->write_char(stream->data, '\t');
    }

    for (int b = 0; b < PATTERN_COUNT; b++) {
        itoa(ss_get_pattern_wrap(scene, b), input, 10);
        stream->write_buffer(stream->data, (uint8_t*)input, strlen(input));
        if (b == PATTERN_COUNT - 1)
            stream->write_char(stream->data, '\n');
        else
            stream->write_char(stream->data, '\t');
    }

    for (int b = 0; b < PATTERN_COUNT; b++) {
        itoa(ss_get_pattern_start(scene, b), input, 10);
        stream->write_buffer(stream->data, (uint8_t*)input, strlen(input));
        if (b == PATTERN_COUNT - 1)
            stream->write_char(stream->data, '\n');
        else
            stream->write_char(stream->data, '\t');
    }

    for (int b = 0; b < PATTERN_COUNT; b++) {
        itoa(ss_get_pattern_end(scene, b), input, 10);
        stream->write_buffer(stream->data, (uint8_t*)input, strlen(input));
        if (b == PATTERN_COUNT - 1)
            stream->write_char(stream->data, '\n');
        else
            stream->write_char(stream->data, '\t');
    }

    stream->write_char(stream->data, '\n');

    const int pattern_rows = serialize_pattern_rows(scene);
    for (int l = 0; l < pattern_rows; l++) {
        for (int b = 0; b < PATTERN_COUNT; b++) {
            itoa(ss_get_pattern_val(scene, b, l), input, 10);
            stream->write_buffer(stream->data, (uint8_t*)input, strlen(input));
            if (b == PATTERN_COUNT - 1)
                stream->write_char(stream->data, '\n');
            else
                stream->write_char(stream->data, '\t');
        }
    }

    // serialize grid

    char fvalue[36];

    stream->write_char(stream->data, '\n');
    stream->write_char(stream->data, '#');
    stream->write_char(stream->data, 'G');
    stream->write_char(stream->data, '\n');
    for (uint16_t i = 0; i < GRID_BUTTON_COUNT; i++) {
        stream->write_char(stream->data, '0' + scene->grid.button[i].state);
        if ((i & 15) == 15) stream->write_char(stream->data, '\n');
    }
    stream->write_char(stream->data, '\n');
    for (uint16_t i = 0; i < GRID_FADER_COUNT; i++) {
        itoa(scene->grid.fader[i].value, fvalue, 10);
        stream->write_buffer(stream->data, (uint8_t*)fvalue, strlen(fvalue));
        stream->write_char(stream->data, (i & 15) == 15 ? '\n' : '\t');
    }
}

void deserialize_scene(tt_deserializer_t* stream, scene_state_t* scene,
                       char (*text)[SCENE_TEXT_LINES][SCENE_TEXT_CHARS]) {
    if (!check_deserializer(stream)) { return; }

    char c = '\n';
    uint8_t prev_cr = 0;
    uint8_t new_line = 0;
    uint8_t l = 0;
    uint8_t p = 0;
    uint8_t s = STATE_DESC, s2 = STATE_DESC;
    uint8_t script = NO_SCRIPT;
    uint8_t b = 0;
    int16_t num = 0;
    int16_t neg = 1;
    uint8_t pattern_has_num = 0;
    int16_t pattern_last_index[PATTERN_COUNT] = { -1, -1, -1, -1 };
    uint8_t pattern_section_seen = 0;
    char section[8];
    uint8_t section_len = 0;

    char input[32];
    memset(input, 0, sizeof(input));

    while (!stream->eof(stream->data)) {
        new_line = c == '\n';
        c = toupper(stream->read_char(stream->data));
        // stream->print_dbg_char(c);

        // deal with line endings
        // DOS: \r\n, *nix: \n, Mac: \r
        if (c == '\r') {
            c = '\n';
            prev_cr = 1;
        }
        else if (c == '\n' && prev_cr) {
            prev_cr = 0;
            continue;
        }
        else { prev_cr = 0; }

        if (c == '#' && new_line) {
            s = STATE_POUND;
            section_len = 0;
            continue;
        }

        // SCENE TEXT
        if (s == STATE_DESC) {
            if (c == '\n') {
                l++;
                p = 0;
            }
            else {
                if (l < SCENE_TEXT_LINES && p < SCENE_TEXT_CHARS) {
                    (*text)[l][p] = c;
                    p++;
                }
            }
            continue;
        }

        if (s == STATE_POUND) {
            if (c == '\n') {
                s = STATE_DESC;
                continue;
            }

            if (c != ' ' && c != '\t' && section_len < sizeof(section) - 1) {
                section[section_len++] = c;
            }
            s = STATE_POUND_IGNORE;
            continue;
        }

        if (s == STATE_POUND_IGNORE) {
            if (c != '\n') {
                if (c != ' ' && c != '\t' && section_len < sizeof(section) - 1) {
                    section[section_len++] = c;
                }
                continue;
            }

            section[section_len] = '\0';
            if (section[0] == 'M' && section[1] == '\0') {
                script = METRO_SCRIPT;
                s2 = STATE_SCRIPT;
            }
            else if (section[0] == 'I' && section[1] == '\0') {
                script = INIT_SCRIPT;
                s2 = STATE_SCRIPT;
            }
            else if (section[0] == 'P' && section[1] == '\0') {
                b = 0;
                num = 0;
                neg = 1;
                pattern_has_num = 0;
                pattern_section_seen = 1;
                for (uint8_t i = 0; i < PATTERN_COUNT; i++) {
                    pattern_last_index[i] = -1;
                }
                s2 = STATE_PATTERNS;
            }
            else if (section[0] == 'G' && section[1] == '\0') {
                grid_state = grid_count = 0;
                s2 = STATE_GRID;
            }
            else {
                script = parse_script_section_token(section);
                if (script >= EDITABLE_SCRIPT_COUNT) {
                    script = NO_SCRIPT;
                }
                s2 = STATE_SCRIPT;
            }

            l = 0;
            p = 0;
            s = s2;
            continue;
        }

        if (s == STATE_SCRIPT) {
            if (script == NO_SCRIPT || script < 0 ||
                script >= EDITABLE_SCRIPT_COUNT)
                continue;

            if (c != '\n') {
                if (p < 32) {
                    input[p] = c;
                    p++;
                }
            }
            else {
                if (p && l < SCRIPT_MAX_COMMANDS) {
                    tele_command_t temp;
                    temp.comment = false;
                    error_t status;
                    char error_msg[TELE_ERROR_MSG_LENGTH];
                    status = parse(input, &temp, error_msg);

                    if (status == E_OK) {
                        status = validate(&temp, error_msg);

                        if (status == E_OK) {
                            ss_overwrite_script_command(scene, script, l,
                                                        &temp);
                            l++;
                        }
                        else {
                            stream->print_dbg("\r\nvalidate: ");
                            stream->print_dbg(tele_error(status));
                            stream->print_dbg(" >> ");
                            stream->print_dbg("\r\nINPUT: ");
                            stream->print_dbg(input);
                        }
                    }
                    else {
                        stream->print_dbg("\r\nERROR: ");
                        stream->print_dbg(tele_error(status));
                        stream->print_dbg(" >> ");
                        stream->print_dbg("\r\nINPUT: ");
                        stream->print_dbg(input);
                    }

                    memset(input, 0, sizeof(input));
                    p = 0;
                }
            }
            continue;
        }

        // PATTERNS
        if (s == STATE_PATTERNS) {
            // tele_patterns[]. l wrap start end v[PATTERN_LENGTH]
            if (c == '-' && !pattern_has_num) {
                neg = -1;
                continue;
            }

            if (c >= '0' && c <= '9') {
                num = num * 10 + (c - '0');
                pattern_has_num = 1;
                continue;
            }

            if (c == '\n' || c == '\t' || c == ' ') {
                if (pattern_has_num) {
                    if (b < PATTERN_COUNT) {
                        if (l > 3) {
                            const int16_t pattern_idx = l - 4;
                            if (pattern_idx >= 0 && pattern_idx < PATTERN_LENGTH) {
                                ss_set_pattern_val(scene, b, pattern_idx, neg * num);
                                if (pattern_idx > pattern_last_index[b]) {
                                    pattern_last_index[b] = pattern_idx;
                                }
                            }
                        }
                        else if (l == 0) { ss_set_pattern_len(scene, b, num); }
                        else if (l == 1) {
                            ss_set_pattern_wrap(scene, b, num);
                        }
                        else if (l == 2) {
                            ss_set_pattern_start(scene, b, num);
                        }
                        else if (l == 3) { ss_set_pattern_end(scene, b, num); }
                    }

                    b++;
                    num = 0;
                    neg = 1;
                    pattern_has_num = 0;
                }

                if (c == '\n') {
                    if (b > 0) l++;
                    if (l > 4 + PATTERN_LENGTH) s = -1;
                    b = 0;
                    p = 0;
                    num = 0;
                    neg = 1;
                    pattern_has_num = 0;
                }
            }
            continue;
        }

        if (s == STATE_GRID) {
            if (grid_state == 0) {
                if (c >= '0' && c <= '9') {
                    scene->grid.button[grid_count].state = c != '0';
                    if (++grid_count >= GRID_BUTTON_COUNT) {
                        grid_count = 0;
                        grid_state = 1;
                    }
                }
            }
            else if (grid_state == 1) {
                if (c >= '0' && c <= '9') {
                    grid_num = c - '0';
                    grid_state = 2;
                }
            }
            else if (grid_state == 2) {
                if (c >= '0' && c <= '9') {
                    grid_num = grid_num * 10 + c - '0';
                }
                else if (c == '\t' || c == '\n') {
                    if (grid_count < GRID_FADER_COUNT) {
                        scene->grid.fader[grid_count].value = grid_num;
                        grid_num = 0;
                        grid_count++;
                    }
                }
            }
            continue;
        }
    }

    if (pattern_section_seen) {
        for (uint8_t pattern_no = 0; pattern_no < PATTERN_COUNT; pattern_no++) {
            const int16_t clear_start = pattern_last_index[pattern_no] + 1;
            for (int16_t idx = clear_start; idx < PATTERN_LENGTH; idx++) {
                ss_set_pattern_val(scene, pattern_no, idx, 0);
            }
        }
    }
}

bool check_serializer(tt_serializer_t* stream) {
    return (stream && stream->write_char && stream->write_buffer &&
            stream->print_dbg);
}

bool check_deserializer(tt_deserializer_t* stream) {
    return (stream && stream->read_char && stream->eof && stream->print_dbg);
}
