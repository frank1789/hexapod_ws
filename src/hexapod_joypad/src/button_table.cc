#include "button_table.h"

#include "buttonsmap_ps3joy.h"
#include "buttonsname.h"

std::unordered_map<int, Button> makeButtons() {
  return {
      {PS3_BUTTON_ACTION_CROSS, Button(button::kCross)},
      {PS3_BUTTON_ACTION_CIRCLE, Button(button::kCircle)},
      {PS3_BUTTON_ACTION_TRIANGLE, Button(button::kTriangle)},
      {PS3_BUTTON_ACTION_SQUARE, Button(button::kSquare)},
      {PS3_BUTTON_L1, Button(button::kL1)},
      {PS3_BUTTON_R1, Button(button::KR1)},
      {PS3_BUTTON_CROSS_UP, Button(button::kUp)},
      {PS3_BUTTON_CROSS_DOWN, Button(button::kDown)},
      {PS3_BUTTON_CROSS_RIGHT, Button(button::kRight)},
      {PS3_BUTTON_CROSS_LEFT, Button(button::kLeft)},
      {PS3_BUTTON_SELECT, Button(button::kSelect)},
      {PS3_BUTTON_START, Button(button::kStart)},
      {PS3_BUTTON_PAIRING, Button(button::kPlaystation)},
      {PS3_BUTTON_R3, Button(thumbstick::kR3)},
      {PS3_BUTTON_L3, Button(thumbstick::kL3)},
      {PS3_BUTTON_R2, Button(trigger::kR2)},
      {PS3_BUTTON_L2, Button(trigger::kL2)},
  };
}
