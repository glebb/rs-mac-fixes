#pragma once
#include <stdint.h>
#include <string.h>

// The Mac build's boot phases and UI layout are documented in
// bbelgg/rs-rearmed, tools/targets/mac-x64/{symbols,offsets}.map.
enum intro_action { PLAY, WAIT, FINISH };
static enum intro_action intro_action(uint32_t phase, uint32_t state, uint32_t step) {
    if ((phase != 2 && phase != 3) || (state != 2 && state != 3)) return PLAY;
    // Ending before the venue and archive loads finish can leave a blank title screen.
    return phase == 3 && step >= 10 ? FINISH : WAIT;
}

enum action { NONE, ENTER, ESCAPE, STOP };
struct startup {
    int title, profile, login, warning;
    double login_at, title_at;
};

// The title animation can swallow the first Return. Never confirm an arbitrary selection list.
static enum action advance(struct startup *s, const char *menu, double now) {
    if (!strcmp(menu, "MainMenu") || !strcmp(menu, "TextEntryDialog") ||
        !strcmp(menu, "PlayedRS1Select") || !strcmp(menu, "ExperienceSelect") ||
        !strcmp(menu, "PathSelect") || !strcmp(menu, "FE_InputSelect")) return STOP;
    if (!strcmp(menu, "TitleScreen")) {
        if (s->profile || s->login) return STOP;
        if (s->title < 8 && (!s->title || now - s->title_at >= 1.25)) {
            s->title++;
            s->title_at = now;
            return ENTER;
        }
    }
    if (!strcmp(menu, "ProfileSelect") && !s->profile) {
        s->profile = 1;
        return ENTER;
    }
    if (!strcmp(menu, "UplayLoginDialog") && !s->login) {
        s->login = 1;
        s->login_at = now;
        return ESCAPE;
    }
    if (s->login && !s->warning && now - s->login_at < 5 &&
        !strcmp(menu, "SelectionListDialog")) {
        s->warning = 1;
        return ESCAPE;
    }
    return NONE;
}

// Look for direct x86 calls or tail jumps to a single known destination.
// Return the total even when the caller's capacity is exceeded.
static size_t branches(uint8_t *start, size_t length, uint8_t opcode, uintptr_t target,
                       uintptr_t *sites, size_t capacity) {
    size_t count = 0;
    for (size_t i = 0; i + 5 <= length; ++i) {
        if (start[i] != opcode) continue;
        int32_t offset;
        memcpy(&offset, start + i + 1, sizeof offset);
        if ((uintptr_t)(start + i + 5) + offset != target) continue;
        if (count < capacity) sites[count] = (uintptr_t)(start + i);
        ++count;
    }
    return count;
}

static int tables_empty(const uint64_t *numbers, const uint64_t *keys) {
    return numbers && keys && !numbers[4] && !keys[4];
}
