#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdint.h>
#include <sys/types.h>
#include "shm.c"
#include "bmp.c"
#include <sys/wait.h>

static void working(int nr, shm_buffers_t *buf)
{
    (void)buf;
    printf("Worker %d: %d gestartet\n", nr, (int)getpid());
    fflush(stdout);
    _exit(0);
}

int main(void)
{
    int kerne = sysconf(_SC_NPROCESSORS_ONLN)*0.75;
    if (kerne < 1)
        kerne = 1;

    const char *in_path = "heic1509a.bmp";
    const char *out_path = "out.bmp";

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

    pid_t workers[kerne];
    for (int worker = 0; worker < kerne; worker++)
    {
        workers[worker] = fork();
        if (workers[worker] <0)
        {
            shm_destroy_buffers(&buf);
            perror("fork failed");
            exit(1);
        }
        else if (workers[worker] == 0)
        {
            working(worker, &buf);
        }
    }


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

    if (bmp_write_file(in_path, out_path, &bmp, buf.rgb.data) != 0) {
        perror("bmp-write failed");
    }

    shm_destroy_buffers(&buf);
    return 0;
}
