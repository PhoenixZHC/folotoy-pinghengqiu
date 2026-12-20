#pragma once
#include "game.h"

// Pinhole camera looking at the centre pivot. The first two columns of the
// rotation carry the deck axes, the last one its normal (Q8). Positive
// gravity moves an edge away from the viewer. A small initial pitch lets
// the front of the box remain visible at rest.
typedef struct {
    int a, b, d, vx, vy, nz;
} Camera;
enum { EYE = 720, FOCAL = 656, PIVOT_X = 120, PIVOT_Y = 168 };
static inline Camera camera(const Game *g) {
    int x = g->tilt.x * 9, y = g->tilt.y * 9 - 23;
    int z = 256 - (x * x + y * y + 256) / 512;
    int k = 256 + z;
    return (Camera){256 - (x * x + k / 2) / k, -x * y / k, 256 - (y * y + k / 2) / k, x, y, z};
}
typedef struct {
    int x, y;
} Vertex; // sixteenths of a screen pixel
static inline Vertex vertex(Camera v, int x, int y, int height) {
    x -= PIVOT_X;
    y -= PIVOT_Y;
    int depth = EYE * 256 + v.vx * x + v.vy * y - v.nz * height;
    return (Vertex){PIVOT_X * 16 + (v.a * x + v.b * y + v.vx * height) * (16 * FOCAL) / depth,
                    PIVOT_Y * 16 + (v.b * x + v.d * y + v.vy * height) * (16 * FOCAL) / depth};
}
static inline Point project(Camera v, int x, int y, int height) {
    Vertex p = vertex(v, x, y, height);
    return (Point){(p.x + 8) >> 4, (p.y + 8) >> 4};
}
