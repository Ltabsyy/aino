// Android fallback icons must produce visible, antialiased masks at each DPI.
#define AINO_IMPLEMENTATION
#include "../../aino.hpp"
#include <cstdio>
int main() {
    for (auto icon : {aino::SystemIcon::Folder, aino::SystemIcon::Star,
         aino::SystemIcon::Chart, aino::SystemIcon::Trash,
         aino::SystemIcon::Warning, aino::SystemIcon::Loader}) {
        for (int size : {16, 24, 36, 48}) {
            auto mask = aino::detail::load_system_icon(icon, size);
            bool visible = false, clear = false;
            for (auto alpha : mask.alpha) { visible |= alpha > 0; clear |= alpha == 0; }
            if (mask.width != size || mask.height != size || !visible || !clear) {
                std::printf("FAIL icon=%d size=%d\n", int(icon), size); return 1;
            }
        }
    }
    return 0;
}
