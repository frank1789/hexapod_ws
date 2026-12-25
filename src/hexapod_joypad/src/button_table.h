#ifndef BUTTON_TABLE_H
#define BUTTON_TABLE_H

#include <unordered_map>

#include "joypad_button.h"

/**
 * @brief Every button of the PS3 controller, named and released, by its index
 * in /joy.
 */
std::unordered_map<int, Button> makeButtons();

#endif  // BUTTON_TABLE_H
