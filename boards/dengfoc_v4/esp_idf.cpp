#include "foc/idf_board.hpp"

namespace foc {
// Sources: docs/hardware/v4-schematic.pdf and original InlineCurrent.cpp.
// Current gain is the course's 50 V/V setting; verify fitted INA240 suffix.
const Board& board() {
    static const Board value {
        "DengFOC V4", "esp32", 12, true,
        {{
            {{32, 33, 25}, 0, 19, 18, 22, {39, 36}},
            {{26, 27, 14}, 1, 23, 5, 21, {35, 34}}
        }},
        13, 8.5f, 0.010f, 50.0f,
        2, 1, 3
    };
    return value;
}
}
