#pragma once

namespace TessaUI
{

constexpr int logicalKeyForPhysical(int physicalKey)
{
    switch (physicalKey) {
    case 3:
        return 1;
    case 7:
        return 2;
    case 11:
        return 3;
    case 2:
        return 4;
    case 6:
        return 5;
    case 10:
        return 6;
    case 1:
        return 7;
    case 5:
        return 8;
    case 9:
        return 9;
    default:
        return 0;
    }
}

} // namespace TessaUI
