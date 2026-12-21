#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdint.h>
#include <sys/types.h>
#include "shm.c"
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

    const size_t test_width = 640;
    const size_t test_height = 480;
    const size_t test_stride = ((test_width * 3u) + 3u) & ~3u;
    const size_t test_pixel_bytes = test_stride * test_height;

    shm_buffers_t buf = {0};
    if (shm_init_buffers(&buf, test_width, test_height, test_pixel_bytes) != 0) {
        perror("shm_inits faild");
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

    shm_destroy_buffers(&buf);
    return 0;
}
