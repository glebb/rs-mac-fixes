#include <assert.h>
#include "../src/practice.h"

int main(void) {
    for (unsigned phase = 0; phase <= 5; ++phase) {
        for (unsigned state = 0; state <= 5; ++state) {
            int active = (phase == 2 || phase == 3) && (state == 2 || state == 3);
            assert(intro_action(phase, state, 9) == (active ? WAIT : PLAY));
            assert(intro_action(phase, state, 10) == (!active ? PLAY : phase == 2 ? WAIT : FINISH));
        }
    }

    uint8_t code[16] = {0xe8, 11, 0, 0, 0, 0xe9, 6, 0, 0, 0, 0, 0xe8, 0, 0, 0, 0};
    uintptr_t sites[2], target = (uintptr_t)(code + sizeof code);
    assert(branches(code, sizeof code, 0xe8, target, sites, 2) == 2);
    assert(sites[0] == (uintptr_t)code && sites[1] == (uintptr_t)(code + 11));
    assert(branches(code, sizeof code, 0xe9, target, sites, 1) == 1);
    assert(branches(code, 15, 0xe8, target, sites, 1) == 1);
    assert(branches(code, 4, 0xe8, target, sites, 1) == 0);
    uint64_t a[5] = {0}, b[5] = {0};
    assert(tables_empty(a, b));
    a[4] = 4;
    assert(!tables_empty(a, b) && !tables_empty(b, a) && !tables_empty(NULL, b));

    struct startup retry = {0};
    for (int i = 0; i < 8; ++i) assert(advance(&retry, "TitleScreen", i * 1.25) == ENTER);
    assert(advance(&retry, "TitleScreen", 20) == NONE);
    struct startup s = {0};
    assert(advance(&s, "Unknown", 0) == NONE);
    assert(advance(&s, "TitleScreen", 1) == ENTER);
    assert(advance(&s, "TitleScreen", 2) == NONE);
    assert(advance(&s, "ProfileSelect", 3) == ENTER);
    assert(advance(&s, "ProfileSelect", 4) == NONE);
    assert(advance(&s, "SelectionListDialog", 5) == NONE);
    assert(advance(&s, "UplayLoginDialog", 6) == ESCAPE);
    assert(advance(&s, "UplayLoginDialog", 7) == NONE);
    assert(advance(&s, "SelectionListDialog", 8) == ESCAPE);
    assert(advance(&s, "SelectionListDialog", 9) == NONE);
    assert(advance(&s, "MainMenu", 10) == STOP);
    assert(advance(&s, "TextEntryDialog", 11) == STOP);
    assert(advance(&s, "TitleScreen", 12) == STOP);
    s = (struct startup){0};
    assert(advance(&s, "UplayLoginDialog", 0) == ESCAPE);
    assert(advance(&s, "SelectionListDialog", 6) == NONE);
}
