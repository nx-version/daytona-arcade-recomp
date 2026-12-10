// src/app/gpu/m2.hlsl ps_tiles_back (after tiles_common.glsl).

// screen_update's back layers: 3 and 2 opaque, then 1 and 0, the last drawn
// winning; pen 0 where none draws.
uint tile_back(int x, int y) {
    uint pen;
    if (tile_layer(0u, false, x, y, pen)) return pen;
    if (tile_layer(2u, false, x, y, pen)) return pen;
    if (tile_layer(4u, true, x, y, pen)) return pen;
    if (tile_layer(6u, true, x, y, pen)) return pen;
    return 0u;
}

// The back layers, behind the 3D layer, filling the target: 496 wide in the
// centre, the widescreen margins as Video::fill_margins fills them.
void main() {
    const int margin = int(tiledata[0]);
    const uint fill = tiledata[1];
    const int scale = int(tiledata[2]);
    const int out_w = kTileW + 2 * margin;
    const int x = pixel_div(int(gl_FragCoord.x), scale) - margin, y = pixel_div(int(gl_FragCoord.y), scale);
    if (margin > 0 && fill == 2u) { // stretched: column (x + 0.5) * W / out - 0.5, blended
        const float u = clamp((float(x + margin) + 0.5) * float(kTileW) / float(out_w) - 0.5, 0.0, float(kTileW - 1));
        const int a = int(u), b = min(a + 1, kTileW - 1);
        const float f = u - float(a);
        const uint ca = tiledata[kTilePens + tile_back(a, y)], cb = tiledata[kTilePens + tile_back(b, y)];
        uint p = 0u;
        for (uint k = 0u; k < 24u; k += 8u) {
            const float c = float((ca >> k) & 0xffu) * (1.0 - f) + float((cb >> k) & 0xffu) * f;
            p |= uint(c + 0.5) << k;
        }
        o_color = pen_color(p);
        return;
    }
    int sx = x, sy = y;
    if (x < 0 || x >= kTileW) {
        if (fill == 1u) { sx = 0; sy = 0; } // the sky: the top-left pixel
        else sx = x < 0 ? 0 : kTileW - 1;
    }
    o_color = pen_color(tiledata[kTilePens + tile_back(sx, sy)]);
}
