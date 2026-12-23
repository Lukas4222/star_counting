#ifndef PROZESSING_C_GUARD
#define PROZESSING_C_GUARD

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define BLUR_RADIUS    25
#define STAR_THRESHOLD 35

static size_t pad4_size(size_t n) {
    if (n % 4u != 0) n += 4u - (n % 4u);
    return n;
}

static int clamp_int(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static void gray_range(const shm_buffers_t *buf, size_t y_start, size_t y_end) {
    size_t width = buf->width;
    size_t rgb_stride  = pad4_size(width * 3u);
    size_t gray_stride = pad4_size(width);

    for (size_t y = y_start; y < y_end; y++) {
        const uint8_t *rgb_row  = buf->rgb.data  + y * rgb_stride;
        uint8_t       *gray_row = buf->gray.data + y * gray_stride;

        for (size_t x = 0; x < width; x++) {
            uint8_t b = rgb_row[x * 3u + 0u];
            uint8_t g = rgb_row[x * 3u + 1u];
            uint8_t r = rgb_row[x * 3u + 2u];

            uint32_t lum = (77u * r + 150u * g + 29u * b) >> 8;
            gray_row[x] = (uint8_t)lum;
        }
    }
}

static void blur_horiz_range(const shm_buffers_t *buf, size_t y_start, size_t y_end, int radius) {
    int w = (int)buf->width;
    if (w <= 0) return;

    int rad = (radius <= 0) ? 1 : radius;
    if (rad >= w) rad = w - 1;
    int win = 2 * rad + 1;

    size_t stride = pad4_size(buf->width);

    for (size_t y = y_start; y < y_end; y++) {
        const uint8_t *src = buf->gray.data  + y * stride;
        uint8_t       *dst = buf->gauss.data + y * stride;

        uint32_t sum = 0;
        for (int dx = -rad; dx <= rad; dx++) {
            sum += src[clamp_int(dx, 0, w - 1)];
        }

        for (int x = 0; x < w; x++) {
            dst[x] = (uint8_t)(sum / (uint32_t)win);
            int out_x = clamp_int(x - rad, 0, w - 1);
            int in_x  = clamp_int(x + rad + 1, 0, w - 1);
            sum = sum - src[out_x] + src[in_x];
        }
    }
}

static void blur_vert_range(const shm_buffers_t *buf, size_t y_start, size_t y_end, int radius) {
    int w = (int)buf->width;
    int h = (int)buf->height;
    if (w <= 0 || h <= 0) return;

    int rad = (radius <= 0) ? 1 : radius;
    if (rad >= h) rad = h - 1;
    int win = 2 * rad + 1;

    size_t stride = pad4_size(buf->width);
    uint32_t *col = calloc((size_t)w, sizeof(uint32_t));
    if (!col) return;

    for (int dy = -rad; dy <= rad; dy++) {
        int sy = clamp_int((int)y_start + dy, 0, h - 1);
        const uint8_t *src = buf->gauss.data + (size_t)sy * stride;
        for (int x = 0; x < w; x++) col[x] += src[x];
    }

    for (size_t y = y_start; y < y_end; y++) {
        uint8_t *dst = buf->gauss.data + y * stride;
        for (int x = 0; x < w; x++) {
            dst[x] = (uint8_t)(col[x] / (uint32_t)win);
        }

        if ((int)y + 1 < (int)y_end) {
            int out_y = clamp_int((int)y - rad, 0, h - 1);
            int in_y  = clamp_int((int)y + rad + 1, 0, h - 1);
            const uint8_t *out_row = buf->gauss.data + (size_t)out_y * stride;
            const uint8_t *in_row  = buf->gauss.data + (size_t)in_y  * stride;
            for (int x = 0; x < w; x++) {
                col[x] = col[x] - out_row[x] + in_row[x];
            }
        }
    }

    free(col);
}


static void sub_gray_gauss_range(const shm_buffers_t *buf, size_t y_start, size_t y_end) {
    size_t width  = buf->width;
    size_t stride = pad4_size(width);

    for (size_t y = y_start; y < y_end; y++) {
        const uint8_t *g_row = buf->gray.data     + y * stride;
        const uint8_t *b_row = buf->gauss.data    + y * stride;
        uint8_t       *o_row = buf->highpass.data + y * stride;

        for (size_t x = 0; x < width; x++) {
            int diff = (int)g_row[x] - (int)b_row[x];
            o_row[x] = (uint8_t)clamp_int(diff, 0, 255);
        }
    }
}



static void threshold_red_range(const shm_buffers_t *buf, size_t y_start, size_t y_end, int threshold) {
    size_t width      = buf->width;
    size_t rgb_stride = pad4_size(width * 3u);
    size_t hp_stride  = pad4_size(width);

    for (size_t y = y_start; y < y_end; y++) {
        const uint8_t *hp_row  = buf->highpass.data + y * hp_stride;
        uint8_t       *red_row = buf->red.data      + y * rgb_stride;

        for (size_t x = 0; x < width; x++) {
            if ((int)hp_row[x] > threshold) {
                red_row[x * 3u + 0u] = 0;
                red_row[x * 3u + 1u] = 0;
                red_row[x * 3u + 2u] = 255;
            } else {
                red_row[x * 3u + 0u] = 0;
                red_row[x * 3u + 1u] = 0;
                red_row[x * 3u + 2u] = 0;
            }
        }
    }
}

#endif