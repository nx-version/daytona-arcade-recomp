// src/app/gpu/m2.hlsl ps_tiles_front (after tiles_common.glsl).

// The front layers, over the 3D layer: 3 to 0, the last drawn winning; holes
// where none draws.
void main() {
    const int scale = int(tiledata[2]);
    const int x = pixel_div(int(gl_FragCoord.x), scale) - int(tiledata[0]), y = pixel_div(int(gl_FragCoord.y), scale);
    if (x < 0 || x >= kTileW) discard;
    uint pen;
    for (uint l = 1u; l < 8u; l += 2u)
        if (tile_layer(l, false, x, y, pen)) { o_color = pen_color(tiledata[kTilePens + pen]); return; }
    discard;
}
