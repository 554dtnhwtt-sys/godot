// Sexhörningsrutnät med "odd-r"-koordinater (spetsig topp, udda rader
// förskjutna ett halvt steg åt höger).
#pragma once
#include <cstdlib>

namespace vg {

struct HexDir { int dx, dy; };

// Grannar beroende på radens paritet.
static const HexDir HEX_EVEN[6] = { {+1, 0}, {0, -1}, {-1, -1}, {-1, 0}, {-1, +1}, {0, +1} };
static const HexDir HEX_ODD[6]  = { {+1, 0}, {+1, -1}, {0, -1}, {-1, 0}, {0, +1}, {+1, +1} };

inline void hexNeighbor(int x, int y, int dir, int& nx, int& ny) {
    const HexDir& d = (y & 1) ? HEX_ODD[dir] : HEX_EVEN[dir];
    nx = x + d.dx;
    ny = y + d.dy;
}

inline int hexDistance(int x1, int y1, int x2, int y2) {
    int q1 = x1 - (y1 - (y1 & 1)) / 2, r1 = y1;
    int q2 = x2 - (y2 - (y2 & 1)) / 2, r2 = y2;
    int dq = q1 - q2, dr = r1 - r2;
    return (std::abs(dq) + std::abs(dr) + std::abs(dq + dr)) / 2;
}

} // namespace vg
