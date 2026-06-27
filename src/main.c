#include "gui.h"

int main() {
    Gui gui;
    gui_init(&gui);
    gui_run(&gui);
    gui_destroy(&gui);
    return 0;
}
