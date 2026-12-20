#include "platform/windows/hold.h"

int main() {
    ptd::windows::Hold hold;
    if (hold.press(false) || !hold.press(true) || hold.press(true))
        return 1;
    if (hold.releaseIfUp(true) || !hold.releaseIfUp(false) || hold.releaseIfUp(false))
        return 2;
    if (!hold.press(true))
        return 3;
    hold.cancel();
    if (hold.releaseIfUp(false) || !hold.press(true))
        return 4;
}
