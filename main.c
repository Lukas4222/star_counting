#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdint.h>
#include <sys/types.h>
#include "shm.c"
#include "bmp.c"
#include "prozessing.c"
#include "msqueue.c"
#include <sys/wait.h>

static void working(int nr, shm_buffers_t *buf, msqueue_t *q)
{
    printf("Worker %d: %d gestartet\n", nr, (int)getpid());
    fflush(stdout);

    task_t task;
    while (msq_pop(q, &task) == 1) {
        if (task.type == TASK_GRAYSCALE) {
            gray_range(buf, task.y_start, task.y_end);
        }
    }

    _exit(0);
}

int main(void)
{
    int kerne = sysconf(_SC_NPROCESSORS_ONLN)*0.75;
    if (kerne < 1)
        kerne = 1;

    const char *in_path = "heic1509a.bmp";
    const char *out_path = "out.bmp";
    const char *out_gray = "out_grey.bmp";

    bmp_min_t bmp = {0};
    if (bmp_read_header(in_path, &bmp) != 0) {
        perror("bmp-header read failed");
        exit(1);
    }

    shm_buffers_t buf = {0};
    if (shm_init_buffers(&buf, (size_t)bmp.width, (size_t)bmp.height, bmp.pixel_bytes) != 0) {
        perror("shm_inits faild");
        exit(1);
    }

    if (bmp_read_pixels(in_path, &bmp, buf.rgb.data) != 0) {
        shm_destroy_buffers(&buf);
        perror("bmp-pixel read failed");
        exit(1);
    }

    msqueue_t *q = msq_create();
    if (!q) {
        shm_destroy_buffers(&buf);
        exit(1);
    }

    pid_t workers[kerne];
    for (int worker = 0; worker < kerne; worker++)
    {
        workers[worker] = fork();
        if (workers[worker] < 0)
        {
            msq_finish(q, worker);
            for (int prev = 0; prev < worker; prev++) {
                waitpid(workers[prev], NULL, 0);
            }
            msq_destroy(q);
            shm_destroy_buffers(&buf);
            perror("fork failed");
            exit(1);
        }
        else if (workers[worker] == 0)
        {
            working(worker, &buf, q);
        }
    }

    const size_t chunk_height = 32;
    for (size_t y = 0; y < buf.height; y += chunk_height) {
        size_t y_end = y + chunk_height;
        if (y_end > buf.height) {
            y_end = buf.height;
        }
        task_t t = { .type = TASK_GRAYSCALE, .y_start = y, .y_end = y_end };
        if (msq_push(q, t) != 0) {
            perror("msq_push failed");
            break;
        }
    }

    msq_finish(q, kerne);

    for (int worker = 0; worker < kerne; worker++)
    {
        if (waitpid(workers[worker], NULL, 0) < 0)
        {
            perror("waitpid failed");
        }
    }

    for (int worker = 0; worker < kerne; worker++)
    {
        printf("Parent sieht rgb[%d]=%u, gray[%d]=%u\n",
               worker, (unsigned)buf.rgb.data[worker],
               worker, (unsigned)buf.gray.data[worker]);
    }

    if (bmp_write_file(out_path, &bmp, &buf.rgb, 3) != 0) {
        perror("bmp-write failed");
    }

    if (bmp_write_file(out_gray, &bmp, &buf.gray, 1) != 0) {
        perror("bmp-write gray failed");
    }

    msq_destroy(q);
    shm_destroy_buffers(&buf);
    return 0;
}
