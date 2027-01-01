// Included by rsmacfixes.c after the existing image and code checks.
#import <AppKit/AppKit.h>
#include "practice.h"

static int skip_intro, auto_start, quick_exit;
static int enabled(const char *dir, const char *option) {
    char path[1100];
    snprintf(path, sizeof path, "%s/%s", dir, option);
    return access(path, F_OK) == 0;
}

#define INTRO_UPDATE 0x1002b10b0ULL
static _Bool intro_update(uint8_t *boot) {
    enum intro_action a = intro_action(*(uint32_t *)(boot + 0x58), *(uint32_t *)(boot + 0x78),
                                       *(uint32_t *)(boot + 0x34));
    if (a == WAIT) return 0;
    if (a == FINISH) {
        *(uint32_t *)(boot + 0x78) = 4;
        boot[0x39] = 0;
        logline("practice: ending intro");
    }
    return ((_Bool (*)(void *))(INTRO_UPDATE + g_slide))(boot);
}

static int redirect(uintptr_t at, uintptr_t dest) {
    intptr_t delta = (intptr_t)dest - (intptr_t)(at + 5);
    if (delta != (int32_t)delta) return 0;
    int32_t rel = (int32_t)delta;
    return write_code(at + 1, (uint8_t *)&rel, sizeof rel) == 0;
}

static void install_intro(void) {
    // The dispatcher ticks the same movie from multiple phases.
    uintptr_t calls[4];
    size_t n = branches((uint8_t *)(0x1002ae483ULL + g_slide), 0x1002af72aULL - 0x1002ae483ULL,
                        0xe8, INTRO_UPDATE + g_slide, calls, 4);
    if (!n || n > 4) {
        logline("practice: unexpected intro call count %zu", n);
        return;
    }
    for (size_t i = 0; i < n; ++i)
        logline("practice: intro call at %#lx %s", calls[i] - g_slide,
                redirect(calls[i], (uintptr_t)intro_update) ? "installed" : "failed");
}

#define FREE_JSON 0x1000f51f0ULL
// Only at final MainService teardown. The original frees both tables and
// deliberately faults at 0x1000f8c4d or 0x1000f5212 if references remain.
// Keep both tables and locks alive for any late releases until process exit.
static void finish_json(void) {
    const uint64_t *numbers = *(const uint64_t **)(TABLE_PTR + g_slide);
    const uint64_t *keys = *(const uint64_t **)(0x1018e4238ULL + g_slide);
    if (tables_empty(numbers, keys)) {
        ((void (*)(void))(FREE_JSON + g_slide))();
        return;
    }
    logline("practice: retaining JSON tables at exit (%llu numbers, %llu keys)",
            numbers ? numbers[4] : 0, keys ? keys[4] : 0);
}

static int install_quit_guard(void) {
    uintptr_t jump, call;
    // Confirm the destructor tail jump and the nested free call seen in the crash report.
    if (branches((uint8_t *)(FREE_JSON + g_slide + 10), 5, 0xe8,
                 0x1000f8c30ULL + g_slide, &call, 1) != 1 ||
        branches((uint8_t *)(0x1002a98f0ULL + g_slide), 0x400, 0xe9,
                 FREE_JSON + g_slide, &jump, 1) != 1) return 0;
    return redirect(jump, (uintptr_t)finish_json);
}

// Copy through Mach so an unavailable menu during a transition just yields no input.
static int read_game(uintptr_t address, void *out, size_t size) {
    mach_vm_size_t n = 0;
    return address && mach_vm_read_overwrite(mach_task_self(), address, size,
        (mach_vm_address_t)out, &n) == KERN_SUCCESS && n == size;
}

static uintptr_t game_ptr(uintptr_t address) {
    uintptr_t p;
    return read_game(address, &p, sizeof p) ? p : 0;
}

static int current_menu(char name[64]) {
    uintptr_t manager = game_ptr(0x1018ef7c8ULL + g_slide);
    uintptr_t menu = manager ? game_ptr(manager + 0x48) : 0;
    if (!menu) return 0;
    uintptr_t str = menu + 0xe0;
    uintptr_t p = game_ptr(str + 0x18) == str + 0x10 ? str : game_ptr(str);
    return read_game(p, name, 64) && memchr(name, 0, 64) && name[0];
}

static void startup_tick(void) {
    static struct startup state;
    static char last[64];
    static double changed;
    double now = elapsed();
    char name[64];
    if (now >= 120) {
        logline("practice: startup timed out");
        return;
    }
    if (!current_menu(name)) {
        last[0] = 0;
    } else if (!strcmp(name, "MainMenu")) {
        logline("practice: reached MainMenu");
        return;
    } else if (!NSApp.active || !NSApp.keyWindow || NSApp.modalWindow) {
        last[0] = 0;
    } else if (strcmp(last, name)) {
        strcpy(last, name);
        changed = now;
        logline("practice: screen %s", name);
    } else if (now - changed >= (!strcmp(name, "ProfileSelect") ? 1.2 : 0.6)) {
        enum action key = advance(&state, name, now);
        if (key == STOP) return;
        if (key != NONE) {
            logline("practice: %s on %s", key == ENTER ? "Return" : "Escape", name);
            void (*input)(int, int, int) = (void *)(0x100ba1190ULL + g_slide);
            int code = key == ENTER ? 0x24 : 0x35, ch = key == ENTER ? 13 : 27;
            input(1, code, ch);
            input(2, code, ch);
        }
    }
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 150 * NSEC_PER_MSEC),
                   dispatch_get_main_queue(), ^{ startup_tick(); });
}

static void practice_start(void) {
    if (skip_intro) install_intro();
    if (quick_exit) {
        quick_exit = install_quit_guard();
        logline("practice: %s", quick_exit ? "quit guard installed" : "quit guard unavailable, shortcut disabled");
    }
    if (!quick_exit && !auto_start) return;
    dispatch_async(dispatch_get_main_queue(), ^{
        if (quick_exit) {
            [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown handler:^NSEvent *(NSEvent *e) {
                char name[64];
                if (e.keyCode != 0x0e || e.isARepeat || !NSApp.active || NSApp.modalWindow ||
                    (e.modifierFlags & (NSEventModifierFlagCommand | NSEventModifierFlagOption |
                     NSEventModifierFlagControl | NSEventModifierFlagShift)) !=
                    (NSEventModifierFlagCommand | NSEventModifierFlagOption) ||
                    !current_menu(name) || strcmp(name, "MainMenu")) return e;
                // Same shutdown request as the engine's Exit Game action. Keep the
                // frame loop running for save, service teardown and Steam cleanup.
                uintptr_t holder = game_ptr(0x1018e3538ULL + g_slide);
                uintptr_t sm = holder ? game_ptr(holder + 8) : 0;
                uint8_t flag;
                if (!sm || !read_game(sm + 0x144, &flag, 1) || flag) return e;
                flag = 1;
                kern_return_t r = mach_vm_write(mach_task_self(), sm + 0x144, (vm_offset_t)&flag, 1);
                logline("practice: main menu quit request %s", r ? "failed" : "sent");
                return r ? e : nil;
            }];
        }
        if (auto_start) startup_tick();
    });
}
