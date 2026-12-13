#ifndef LUNOK_HAL_ESP32_BOARD_NAME_H
#define LUNOK_HAL_ESP32_BOARD_NAME_H

#include <cstddef>

namespace hal {

// **The name of this board** (0.190.197, the owner: *«the name of the machine, use lunokOS-XXYY (the last two digits of the mac) if
// "lunokXXYY" does not fit»*, and 0.190.215: *«change the name of the machine lunokOS-XXYY, as with the bluetooth»*): `lunokOS-XXYY` with the last two bytes of
// the radio's address read from the eFuse, and the short one when it does not fit where it goes.
//
// **One single place and not three** (0.190.215): the Bluetooth keyboard, the mDNS and whatever comes later say the same name with the
// same address, because a board with two names in two lists is a board nobody recognises. The Bluetooth one is the one in charge —the name was
// born here and it is what a phone has already seen— and the others ask it.
//
// **`cap` is what fits where it goes**: if the whole name does not fit, the short one is written (`lunokXXYY`), and if that does not fit either, an empty
// string. There is no cut in the middle: a cut name is a name that is not this board's (docs/50).
void the_board_name(char* out, size_t cap);

}  // namespace hal

#endif  // LUNOK_HAL_ESP32_BOARD_NAME_H
