#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int width;
    int height;
    uint32_t offset;
    size_t pixel_bytes;
} bmp_min_t;

static int bmp_read_header(const char *path, bmp_min_t *out) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        perror("fopen failed");
        return -1;
    }

    uint8_t hdr[54];
    if (fread(hdr, 1, sizeof(hdr), f) != sizeof(hdr)) {
        fclose(f);
        return -1;
    }
    fclose(f);

    if (hdr[0] != 'B' || hdr[1] != 'M') {
        return -1;
    }

    uint32_t offset, comp;
    int32_t width, height;
    uint16_t bpp;

    memcpy(&offset, hdr + 10, 4); // Start-Offset der Pixeldaten (bfOffBits), Range: Bytes 10-13 Bytes (4 Bytes)
    memcpy(&width,  hdr + 18, 4); // Bildbreite in Pixeln (biWidth), Range: Bytes 18-21 Bytes (4 Bytes)
    memcpy(&height, hdr + 22, 4); // Bildhoehe in Pixeln (biHeight), Range: Bytes 22-25 Bytes (4 Bytes)
    memcpy(&bpp,    hdr + 28, 2); // Bits pro Pixel (biBitCount, z. B. 24), Range: Bytes 28-29 Bytes (2 Bytes)
    memcpy(&comp,   hdr + 30, 4); // Kompression (biCompression, 0 = unkomprimiert), Range: Bytes 30-33 Bytes (4 Bytes)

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

static int bmp_write_file(const char *src_path, const char *dst_path, const bmp_min_t *info, const uint8_t *src_pixels) {
    FILE *in = fopen(src_path, "rb");
    if (!in) {
        perror("fopen src failed");
        return -1;
    }

    uint8_t hdr[54];
    if (fread(hdr, 1, sizeof(hdr), in) != sizeof(hdr)) {
        fclose(in);
        return -1;
    }
    fclose(in);

    FILE *out = fopen(dst_path, "wb");
    if (!out) {
        perror("fopen dst failed");
        return -1;
    }

    if (fwrite(hdr, 1, sizeof(hdr), out) != sizeof(hdr)) {
        fclose(out);
        return -1;
    }

    if (info->offset > sizeof(hdr)) {
        long pad = (long)(info->offset - sizeof(hdr));
        if (fseek(out, pad, SEEK_CUR) != 0) {
            fclose(out);
            return -1;
        }
    }

    size_t n = fwrite(src_pixels, 1, info->pixel_bytes, out);
    fclose(out);
    return (n == info->pixel_bytes) ? 0 : -1;
}