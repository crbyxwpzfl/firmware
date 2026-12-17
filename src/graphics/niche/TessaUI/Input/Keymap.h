#pragma once

namespace TessaUI
{

// RAK14009 is mounted rotated 90 degrees right: printed layout 1 2 3 / 4 5 6 / 7 8 9 = K9 K5 K1 / K10 K6 K2 / K11 K7 K3
constexpr int logicalKeyForPhysical(int physicalKey)
{
    switch (physicalKey) {
    case 9:
        return 1;
    case 5:
        return 2;
    case 1:
        return 3;
    case 10:
        return 4;
    case 6:
        return 5;
    case 2:
        return 6;
    case 11:
        return 7;
    case 7:
        return 8;
    case 3:
        return 9;
    default:
        return 0;
    }
}

} // namespace TessaUI
