#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int width;
    int height;
    uint32_t offset;
    size_t pixel_bytes;
    uint8_t hdr[54];
} bmp_min_t;

static int bmp_read_header(const char *path, bmp_min_t *out) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        perror("fopen failed");
        return -1;
    }

    if (fread(out->hdr, 1, sizeof(out->hdr), f) != sizeof(out->hdr)) {
        fclose(f);
        return -1;
    }
    fclose(f);

    if (out->hdr[0] != 'B' || out->hdr[1] != 'M') {
        return -1;
    }

    uint32_t offset, comp;
    int32_t width, height;
    uint16_t bpp;

    memcpy(&offset, out->hdr + 10, 4); // Start-Offset der Pixeldaten (bfOffBits), Range: Bytes 10-13 Bytes (4 Bytes)
    memcpy(&width,  out->hdr + 18, 4); // Bildbreite in Pixeln (biWidth), Range: Bytes 18-21 Bytes (4 Bytes)
    memcpy(&height, out->hdr + 22, 4); // Bildhoehe in Pixeln (biHeight), Range: Bytes 22-25 Bytes (4 Bytes)
    memcpy(&bpp,    out->hdr + 28, 2); // Bits pro Pixel (biBitCount, z. B. 24), Range: Bytes 28-29 Bytes (2 Bytes)
    memcpy(&comp,   out->hdr + 30, 4); // Kompression (biCompression, 0 = unkomprimiert), Range: Bytes 30-33 Bytes (4 Bytes)

    if (width <= 0 || height <= 0 || bpp != 24 || comp != 0) {
        return -1;
    }

    size_t stride = (((size_t)width * 3u) + 3u) & ~3u;
    out->width = width;
    out->height = height;
    out->offset = offset;
    out->pixel_bytes = stride * (size_t)height;
    return 0;
}

static int bmp_read_pixels(const char *path, const bmp_min_t *info, uint8_t *dst) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        perror("fopen failed");
        return -1;
    }
    if (fseek(f, (long)info->offset, SEEK_SET) != 0) {
        fclose(f);
        return -1;
    }
    size_t n = fread(dst, 1, info->pixel_bytes, f);
    fclose(f);
    return (n == info->pixel_bytes) ? 0 : -1;
}

static int bmp_write_file(const char *dst_path, const bmp_min_t *info, const shm_image_t *img, int channels) {
    if (!info || !img || !img->data || (channels != 1 && channels != 3)) {
        return -1;
    }

    FILE *out = fopen(dst_path, "wb");
    if (!out) {
        perror("fopen dst failed");
        return -1;
    }

    if (fwrite(info->hdr, 1, sizeof(info->hdr), out) != sizeof(info->hdr)) {
        fclose(out);
        return -1;
    }

    if (info->offset > sizeof(info->hdr)) {
        long pad = (long)(info->offset - sizeof(info->hdr));
        if (fseek(out, pad, SEEK_CUR) != 0) {
            fclose(out);
            return -1;
        }
    }

    size_t width = (size_t)info->width;
    size_t height = (size_t)info->height;

    size_t rgb_stride = width * 3u;
    if (rgb_stride % 4u != 0) rgb_stride += 4u - (rgb_stride % 4u);

    int rc = 0;
    if (channels == 3) {
        size_t n = fwrite(img->data, 1, info->pixel_bytes, out);
        rc = (n == info->pixel_bytes) ? 0 : -1;
    } else {
        size_t gray_stride = width;
        if (gray_stride % 4u != 0) gray_stride += 4u - (gray_stride % 4u);

        uint8_t *row_buf = calloc(1, rgb_stride);
        if (!row_buf) {
            perror("calloc failed");
            fclose(out);
            return -1;
        }

        for (size_t y = 0; y < height; y++) {
            const uint8_t *g_row = img->data + y * gray_stride;
            for (size_t x = 0; x < width; x++) {
                uint8_t g = g_row[x];
                row_buf[x * 3u + 0u] = g;
                row_buf[x * 3u + 1u] = g;
                row_buf[x * 3u + 2u] = g;
            }
            if (fwrite(row_buf, 1, rgb_stride, out) != rgb_stride) {
                rc = -1;
                break;
            }
        }
        free(row_buf);
    }

    fclose(out);
    return rc;
}