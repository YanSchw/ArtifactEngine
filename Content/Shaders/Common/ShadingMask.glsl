#pragma once

// Bits of the GBuffer's 8-bit shading mask. Games and materials are free to use every bit the engine does not reserve.
//
//   Bit      7       6       5       4       3       2       1       0
//         +-------+-------+-------+-------+-------+-------+-------+-------+
//   Value |  0x80 |  0x40 |  0x20 |  0x10 |  0x08 |  0x04 |  0x02 |  0x01 |
//         +-------+-------+-------+-------+-------+-------+-------+-------+
//   Usage |  free | UNLIT |  free |  free |  free |  free |  free |  free |
//         +-------+-------+-------+-------+-------+-------+-------+-------+
//
//   UNLIT  Reserved by the engine: the pixel receives no lighting and no ambient occlusion.
const uint UnlitShadingMask = 0x40u;
