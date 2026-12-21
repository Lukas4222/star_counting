#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>

static void working(int nr)
{
    printf("Worker %d: %d gestartet\n",nr,getpid());
    fflush(stdout);
    _exit(0);
}

int main(void)
{
    int kerne = sysconf(_SC_NPROCESSORS_ONLN)*0.75;
    if (kerne < 1)
        kerne = 1;

    pid_t workers[kerne];
    for (int worker = 0; worker < kerne; worker++)
    {
        workers[worker] = fork();
        if (workers[worker] <0)
        {
            perror("fork failed");
            exit(1);
        }
        else if (workers[worker] == 0)
        {
            working(worker);
        }
    }


    for (int worker = 0; worker < kerne; worker++)
    {
        if (waitpid(workers[worker], NULL, 0) < 0)
        {
            perror("waitpid failed");
        }
    }
}
