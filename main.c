#define _POSIX_C_SOURCE 200809L
#include <semaphore.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include "shm.c"
#include "bmp.c"
#include "prozessing.c"
#include "msqueue.c"

enum {
    STAGE_GRAY = 1,
    STAGE_BLUR_H = 2,
    STAGE_BLUR_V = 3,
    STAGE_SUB = 4,
    STAGE_RED = 5
};

typedef struct {
    sem_t done_sem;
} stage_sync_t;

static void working(int nr, shm_buffers_t *buf, msqueue_t *q, stage_sync_t *sync) {
    printf("Worker %d: %d gestartet\n", nr, (int)getpid());
    fflush(stdout);

    task_t task;
    while (msq_pop(q, &task) == 1) {
        if (task.type == (task_type_t)STAGE_GRAY) {
            gray_range(buf, task.y_start, task.y_end);
        } else if (task.type == (task_type_t)STAGE_BLUR_H) {
            blur_horiz_range(buf, task.y_start, task.y_end, BLUR_RADIUS);
        } else if (task.type == (task_type_t)STAGE_BLUR_V) {
            blur_vert_range(buf, task.y_start, task.y_end, BLUR_RADIUS);
        } else if (task.type == (task_type_t)STAGE_SUB) {
            sub_gray_gauss_range(buf, task.y_start, task.y_end);
        } else if (task.type == (task_type_t)STAGE_RED) {
            threshold_red_range(buf, task.y_start, task.y_end, STAR_THRESHOLD);
        }
        sem_post(&sync->done_sem);
    }

    _exit(0);
}

static int run_stage_barrier(msqueue_t *q, stage_sync_t *sync, size_t height, size_t chunk_height, int stage_type) {
    int chunks = 0;
    for (size_t y = 0; y < height; y += chunk_height) {
        size_t y_end = y + chunk_height;
        if (y_end > height) y_end = height;

        task_t t = { .type = (task_type_t)stage_type, .y_start = y, .y_end = y_end };
        if (msq_push(q, t) != 0) {
            perror("msq_push failed");
            return -1;
        }
        chunks++;
    }

    for (int i = 0; i < chunks; i++) {
        while (sem_wait(&sync->done_sem) != 0) {}
    }
    return 0;
}

int main(void) {
    int kerne = (int)(sysconf(_SC_NPROCESSORS_ONLN) * 0.75);
    if (kerne < 1) kerne = 1;

    const char *in_path = "heic1509a.bmp";

    bmp_min_t bmp = {0};
    if (bmp_read_header(in_path, &bmp) != 0) {
        perror("bmp-header read failed");
        return 1;
    }

    shm_buffers_t buf = {0};
    if (shm_init_buffers(&buf, (size_t)bmp.width, (size_t)bmp.height, bmp.pixel_bytes) != 0) {
        perror("shm_inits failed");
        return 1;
    }

    if (bmp_read_pixels(in_path, &bmp, buf.rgb.data) != 0) {
        shm_destroy_buffers(&buf);
        perror("bmp-pixel read failed");
        return 1;
    }

    msqueue_t *q = msq_create();
    if (!q) {
        shm_destroy_buffers(&buf);
        return 1;
    }

    stage_sync_t *sync = mmap(NULL, sizeof(*sync), PROT_READ | PROT_WRITE,
                              MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (sync == MAP_FAILED || sem_init(&sync->done_sem, 1, 0) != 0) {
        perror("sync init failed");
        msq_destroy(q);
        shm_destroy_buffers(&buf);
        return 1;
    }

    pid_t workers[kerne];
    for (int worker = 0; worker < kerne; worker++) {
        workers[worker] = fork();
        if (workers[worker] < 0) {
            msq_finish(q, worker);
            for (int prev = 0; prev < worker; prev++) 
            {
                waitpid(workers[prev], NULL, 0);
            }
            
            sem_destroy(&sync->done_sem);
            munmap(sync, sizeof(*sync));
            msq_destroy(q);
            shm_destroy_buffers(&buf);
            perror("fork failed");
            return 1;
        }
        if (workers[worker] == 0) {
            working(worker, &buf, q, sync);
        }
    }

    const size_t chunk_height = 32;
    run_stage_barrier(q, sync, buf.height, chunk_height, STAGE_GRAY);
    run_stage_barrier(q, sync, buf.height, chunk_height, STAGE_BLUR_H);
    run_stage_barrier(q, sync, buf.height, chunk_height, STAGE_BLUR_V);
    run_stage_barrier(q, sync, buf.height, chunk_height, STAGE_SUB);
    run_stage_barrier(q, sync, buf.height, chunk_height, STAGE_RED);

    msq_finish(q, kerne);
    for (int worker = 0; worker < kerne; worker++) {
        waitpid(workers[worker], NULL, 0);
    }

    //const char *out_path = "out.bmp";
    //bmp_write_file(out_path, &bmp, &buf.rgb, 3);
    
    //const char *out_gray = "out_grey.bmp";
    //bmp_write_file(out_gray, &bmp, &buf.gray, 1);
    
    //const char *out_gauss = "out_gauss.bmp";
    //bmp_write_file(out_gauss, &bmp, &buf.gauss, 1);
    
    //const char *out_highpass = "out_highpass.bmp";
    //bmp_write_file(out_highpass, &bmp, &buf.highpass, 1);
    
    const char *out_red = "out_highpass_red.bmp";
    bmp_write_file(out_red, &bmp, &buf.red, 3);

    sem_destroy(&sync->done_sem);
    munmap(sync, sizeof(*sync));
    msq_destroy(q);
    shm_destroy_buffers(&buf);
    return 0;
}
