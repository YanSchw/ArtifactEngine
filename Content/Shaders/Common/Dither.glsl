#pragma once

// 8x8 ordered dither threshold in (0, 1)
float DitherThreshold(vec2 InFragCoord) {
    uvec2 pixel = uvec2(InFragCoord) & 7u;
    uint v = pixel.x ^ pixel.y;
    uint rank = ((v & 1u) << 5) | ((pixel.y & 1u) << 4)
              | ((v & 2u) << 2) | ((pixel.y & 2u) << 1)
              | ((v & 4u) >> 1) | ((pixel.y & 4u) >> 2);
    return (float(rank) + 0.5) / 64.0;
}
