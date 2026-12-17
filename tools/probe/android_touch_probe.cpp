// Runs the actual Android input backend on the connected device, no Activity.
#define AINO_IMPLEMENTATION
#include "../../aino.hpp"
#include <cstdio>
#include <cstdlib>

static void check(bool value, const char* message) {
    if (!value) { std::fprintf(stderr,"FAIL %s\n",message); std::exit(1); }
}
int main() {
    aino::Window::Impl owner;
    aino::detail::AndroidState state;
    state.owner = &owner; state.device_scale = owner.scale = 2.5f;
    using namespace aino::detail;
    check(android_display_refresh(nullptr) == 60, "display query failure falls back to 60 Hz");
    android_refresh_changed(8333333, &state);
    check(owner.anim_budget_us == 8333 && owner.move_budget_us == 8333, "120 Hz display notification");
    android_refresh_changed(6944444, &state);
    check(owner.anim_budget_us == 6944 && owner.move_budget_us == 6944, "144 Hz display notification");
    owner.anim_fps_explicit = owner.move_fps_explicit = true;
    owner.anim_budget_us = 20000; owner.move_budget_us = 40000;
    android_refresh_changed(16666667, &state);
    check(owner.anim_budget_us == 20000 && owner.move_budget_us == 40000, "explicit frame limits survive display changes");
    android_refresh_changed(0, &state);
    check(owner.anim_budget_us == 20000, "invalid refresh period ignored");
    for (float hz : {60.f, 90.f, 120.f, 144.f, 240.f}) {
        state.ime_inset = 0; state.ime_inset_position = 0;
        for (int target : {600, 125, 0}) {
            state.ime_inset_target = target;
            for (int i = 0; i < int(hz * 2); ++i) android_advance_inset(&state, 1.f / hz);
            check(state.ime_inset == target && !state.ime_anim_pending,
                  "keyboard inset converges and stops scheduling at every refresh rate");
        }
    }
    android_touch_begin(&state,500,1800);
    android_feed_input(&state);
    auto& in = owner.ui.impl->input;
    check(in.down[0] && in.pressed[0] && in.pointer_hover,"touch down feedback");
    owner.ui.impl->active = 123;
    android_touch_move(&state,510,1200);
    android_feed_input(&state);
    check(in.mouse.x == 204 && in.mouse.y == 480,"finger coordinates follow scroll");
    check(in.touch_scrolling && !in.pointer_hover && !in.down[0],"scroll suppresses press and hover");
    check(!owner.ui.impl->active && in.wheel < 0,"scroll cancels capture and routes wheel");
    check(!owner.ui.hovered({0,0,1200,848}),"no hot card beneath scrolling finger");
    check(owner.ui.pointer_available() && owner.ui.input().wheel < 0,"scroll routing survives hover suppression");
    android_touch_move(&state,500,1790); // returning near the origin must not click
    android_touch_end(&state,false,1790);
    android_feed_input(&state);
    check(!in.released[0] && !in.pointer_hover,"scroll release cannot become click");
    android_feed_input(&state);
    check(!in.pointer_hover,"no sticky mouse hover after touch release");
    check(!owner.ui.hovered({0,0,1200,848}) && !owner.ui.pointer_available(),"lifted touch leaves no hover");
    android_touch_begin(&state,500,1800);
    android_touch_move(&state,510,1200); // DOWN and MOVE may arrive before one UI frame.
    android_feed_input(&state);
    auto hit = interact(owner.ui.impl,456,{0,0,1200,848},true);
    check(!in.pressed[0] && !hit.pressed && !hit.hovered && !owner.ui.impl->active,
          "batched scroll cannot reacquire a control");
    android_touch_end(&state,false,1200);
    android_feed_input(&state);
    android_touch_begin(&state,500,400);
    android_feed_input(&state);
    android_touch_end(&state,false,400);
    android_feed_input(&state);
    check(in.released[0] && in.pointer_hover,"ordinary tap still releases");
    android_feed_input(&state);
    check(!in.pointer_hover && !owner.ui.hovered({0,0,1200,848}),"ordinary tap clears hover on the following frame");
    android_touch_begin(&state,500,400);
    android_touch_move(&state,800,410);
    android_feed_input(&state);
    check(in.down[0] && !in.touch_scrolling && in.mouse.x == 320,"horizontal rail drag remains active");
    android_touch_end(&state,true,410);
    android_feed_input(&state);
    check(!in.down[0] && !in.released[0],"cancel never clicks");
    android_touch_begin(&state,500,400);
    android_touch_end(&state,true,400);
    android_feed_input(&state);
    check(!in.pressed[0] && !in.released[0],"batched cancellation drops pending press");
    std::puts("PASS Android touch coordinates, scroll cancellation, tap, horizontal drag and release");
}
