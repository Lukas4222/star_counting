#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>


typedef struct
{
    size_t size_bytes;
    uint8_t *data;
} shm_image_t;

typedef struct {
    size_t width;
    size_t height;
    shm_image_t rgb;
    shm_image_t gray;
    shm_image_t gauss;
    shm_image_t highpass;
    shm_image_t red;
} shm_buffers_t;


static int shm_image_init(shm_image_t *img, size_t size_bytes) {
    img->size_bytes = 0;
    img->data = NULL;

    if (size_bytes == 0) {
        return -1;
    }

    void *ptr = mmap(NULL, size_bytes,
                     PROT_READ | PROT_WRITE,
                     MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (ptr == MAP_FAILED) {
        perror("mmap failed");
        return -1;
    }

    img->data = (uint8_t *)ptr;
    img->size_bytes = size_bytes;
    return 0;
}

static void shm_image_destroy(shm_image_t *img) {
    if (img == NULL) {
        return;
    }
    if (img->data != NULL && img->size_bytes > 0) {
        munmap(img->data, img->size_bytes);
    }
    img->data = NULL;
    img->size_bytes = 0;
}


static int shm_init_buffers(shm_buffers_t *buf, size_t width, size_t height, size_t pixel_bytes) {
    // pixel_bytes = gesamtsize der Roh-Pixeldaten in bytes (inkl. 4-byte-BMP-padding)
    buf->width = width;
    buf->height = height;

    if (shm_image_init(&buf->rgb, pixel_bytes) != 0) {
        return -1;
    }

    size_t gray_stride = width;
    if (gray_stride % 4u != 0) gray_stride += 4u - (gray_stride % 4u);
    size_t gray_bytes = gray_stride * height;

    if (shm_image_init(&buf->gray, gray_bytes) != 0) {
        shm_image_destroy(&buf->rgb);
        return -1;
    }

    if (shm_image_init(&buf->gauss, gray_bytes) != 0) {
        shm_image_destroy(&buf->gray);
        shm_image_destroy(&buf->rgb);
        return -1;
    }

    if (shm_image_init(&buf->highpass, gray_bytes) != 0) {
        shm_image_destroy(&buf->gauss);
        shm_image_destroy(&buf->gray);
        shm_image_destroy(&buf->rgb);
        return -1;
    }

    if (shm_image_init(&buf->red, pixel_bytes) != 0) {
        shm_image_destroy(&buf->highpass);
        shm_image_destroy(&buf->gauss);
        shm_image_destroy(&buf->gray);
        shm_image_destroy(&buf->rgb);
        return -1;
    }

    return 0;
}

static void shm_destroy_buffers(shm_buffers_t *buf) {
    if (buf == NULL) {
        return;
    }
    shm_image_destroy(&buf->red);
    shm_image_destroy(&buf->highpass);
    shm_image_destroy(&buf->gauss);
    shm_image_destroy(&buf->gray);
    shm_image_destroy(&buf->rgb);
    buf->width = 0;
    buf->height = 0;
}