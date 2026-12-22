#include <stddef.h>
#include <stdint.h>

static void gray_range(const shm_buffers_t *buf, size_t y_start, size_t y_end)
{
    size_t width = buf->width;

    size_t rgb_stride = width * 3u;
    if (rgb_stride % 4u != 0) rgb_stride += 4u - (rgb_stride % 4u);

    size_t gray_stride = width;
    if (gray_stride % 4u != 0) gray_stride += 4u - (gray_stride % 4u);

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