#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/types.h>

typedef enum {
    TASK_NONE = 0,
    TASK_GRAYSCALE = 1,
    TASK_BLUR_H = 2,
    TASK_BLUR_V = 3,
    TASK_SUB_GAUSS = 4,
    TASK_DONE = 99
} task_type_t;

typedef struct {
    task_type_t type;
    size_t y_start;
    size_t y_end;
} task_t;

typedef struct {
    long mtype;
    task_t task;
} msg_task_t;

typedef struct {
    int msqid;
    int owner;
} msqueue_t;

static msqueue_t *msq_create(void)
{
    key_t key = ftok("main.c", 'Q');
    if (key == (key_t)-1) {
        perror("ftok");
        return NULL;
    }

    int msqid = msgget(key, IPC_CREAT | 0666);
    if (msqid == -1) {
        perror("msgget");
        return NULL;
    }

    msqueue_t *q = calloc(1, sizeof(*q));
    if (!q) {
        perror("calloc");
        msgctl(msqid, IPC_RMID, NULL);
        return NULL;
    }
    q->msqid = msqid;
    q->owner = 1;
    return q;
}

static int msq_push(msqueue_t *q, task_t task)
{
    if (!q || q->msqid < 0) {
        return -1;
    }

    msg_task_t msg;
    msg.mtype = 1;
    msg.task = task;

    while (1) {
        if (msgsnd(q->msqid, &msg, sizeof(msg.task), 0) == 0) {
            return 0;
        }
        if (errno == EINTR) {
            continue;
        }
        perror("msgsnd");
        return -1;
    }
}

static int msq_pop(msqueue_t *q, task_t *out)
{
    if (!q || q->msqid < 0) {
        return -1;
    }

    msg_task_t msg;
    while (1) {
        ssize_t n = msgrcv(q->msqid, &msg, sizeof(msg.task), 0, 0);
        if (n == (ssize_t)sizeof(msg.task)) {
            *out = msg.task;
            if (out->type == TASK_DONE) {
                return 0;
            }
            return 1;
        }
        if (n < 0 && errno == EINTR) {
            continue;
        }
        perror("msgrcv");
        return -1;
    }
}

static void msq_finish(msqueue_t *q, int worker_count)
{
    if (!q || q->msqid < 0) {
        return;
    }

    task_t stop = { .type = TASK_DONE, .y_start = 0, .y_end = 0 };
    for (int i = 0; i < worker_count; i++) {
        msq_push(q, stop);
    }
}

static void msq_destroy(msqueue_t *q)
{
    if (!q) {
        return;
    }
    if (q->owner && q->msqid >= 0) {
        if (msgctl(q->msqid, IPC_RMID, NULL) == -1) {
            perror("msgctl IPC_RMID");
        }
    }
    free(q);
}

