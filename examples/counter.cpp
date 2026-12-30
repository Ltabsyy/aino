// 构建：cmake --build build --config Release --target aino_counter
#define AINO_IMPLEMENTATION
#include "../aino.hpp"

#include <string>

int main() {
    aino::WindowConfig config{320, 220, "计数器"};
    config.resizable = false;

    aino::Window window(config);
    if (!window.ok()) {
        return 1;
    }

    aino::Style number_style;
    number_style.font(32);
    number_style.center();

    aino::Style reset_style;
    reset_style.standard();

    unsigned count = 0;
    window.run([&](aino::Ui& ui) {
        const aino::Rect view(0, 0, ui.width(), ui.height());
        const auto card = view.inset(32, 28);
        ui.clear(aino::Color::hex(0xF5F5F7));
        ui.fill_rect(card, ui.theme().control_bg, 12);

        auto column = ui.vbox(card, 24, 24);
        const auto number_box = column.next(56);
        const auto buttons = ui.hbox(column.fill(), 12);

        if (ui.button("+1", buttons.part(0, 2))) {
            ++count;
        }
        if (ui.button("Reset", buttons.part(1, 2), reset_style)) {
            count = 0;
        }

        const auto text = std::to_string(count);
        ui.heading(text, number_box, number_style);
    });
}
