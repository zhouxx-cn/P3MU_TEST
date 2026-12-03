#include <sys/types.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/shm.h>
#include <errno.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/sem.h>

#define SUCCESS (0)
#define FAILURE (-1)
#define SYS_TIMEOUT (-2)
#define MAX_SYSTEM_CMD_NUM (32)

/* system command execute status */
enum system_status_t
{
    SYSTEM_EMPTY,     /* system command not ready */
    SYSTEM_READY,     /* system command ready */
    SYSTEM_EXECUTING, /* system is executing */
    SYSTEM_FINISHED   /* system executed OK or time out */
};

struct system_shminfo_t
{
    int avail;                   /* systemd index available */
    int ret;                     /* systemd return value */
    int timeout;                 /* systemd executing command timeout */
    enum system_status_t status; /* status of system command */
    char cmd[1024];              /* command string */
};

struct system_shareinfo_t
{
    struct system_shminfo_t *shm; /* share memory handle */
    int shmid;                    /* share memory flag id */
    int semid;                    /* semaphore flag id */
};

/**
    *  \brief  Semaphore P OP.
    *  \param  semaphore id
    *  \return 
    */
static int system_p(int semid)
{
    struct sembuf sops = {0, -1, SEM_UNDO};
    return (semop(semid, &sops, 1));
}

/**
    *  \brief Semaphore V OP.
    *  \param semaphore id
    *  \return 
    */
static int system_v(int semid)
{
    struct sembuf sops = {0, +1, SEM_UNDO};
    return (semop(semid, &sops, 1));
}

static int system_sem_in(struct system_shareinfo_t *shareinfo)
{
    key_t key;

    int lcshmid, lcsemid;

    void *lcshm;

    key = ftok("/tmp/app/bin/systemd", 'w');
    lcshmid = shmget(key, MAX_SYSTEM_CMD_NUM * sizeof(struct system_shminfo_t), IPC_CREAT | 0666); /* create memory */
    if (FAILURE == lcshmid)
    {
        printf("create shared momery error.");
        return FAILURE;
    }

    lcshm = shmat(lcshmid, 0, 0); /* attached memory */
    if (FAILURE == (int)lcshm)
    {
        printf("attach shared momery error.");
        return FAILURE;
    }

    key = ftok("/tmp/app/bin/systemd", 'x');
    lcsemid = semget(key, 1, IPC_CREAT | 0666);
    if (FAILURE == lcsemid)
    {
        printf("create semaphore error.");
        return FAILURE;
    }

    system_p(lcsemid); /* semaphore p. op */

    shareinfo->shm = (struct system_shminfo_t *)lcshm;
    shareinfo->shmid = lcshmid;
    shareinfo->semid = lcsemid;

    return SUCCESS;
}

static int system_sem_out(struct system_shareinfo_t shareinfo)
{
    void *shm;
    int semid;

    shm = shareinfo.shm;
    semid = shareinfo.semid;

    system_v(semid);
    shmdt(shm);

    return SUCCESS;
}

int mysystem(const char *cmdstringl)
{
    int ret;
    int index = MAX_SYSTEM_CMD_NUM, i;
    struct system_shareinfo_t shareinfo;
    struct system_shminfo_t *pchldshminfo;

    /* find a  index to execute the command */
    system_sem_in(&shareinfo);

    for (i = 0; i < MAX_SYSTEM_CMD_NUM; i++)
    {
        pchldshminfo = (struct system_shminfo_t *)(shareinfo.shm) + i;
        if (1 == pchldshminfo->avail)
        {
            index = i;
            pchldshminfo->avail = 0;
            pchldshminfo->timeout = 0;
            strncpy(pchldshminfo->cmd, cmdstringl, sizeof(pchldshminfo->cmd) - 1);
            pchldshminfo->cmd[sizeof(pchldshminfo->cmd) - 1] = '\0';
            pchldshminfo->status = SYSTEM_READY;
            break;
        }
    }
    system_sem_out(shareinfo);

    if (index == MAX_SYSTEM_CMD_NUM)
    {
        printf("all cmd process are used \n");
        return -1; //All cmd process are used.
    }

    /**
    * waiting for the command result
    */
    while (1)
    {
        system_sem_in(&shareinfo);
        pchldshminfo = (struct system_shminfo_t *)shareinfo.shm + index;
        if (SYSTEM_FINISHED == pchldshminfo->status)
        {
            pchldshminfo->avail = 1;

            if (1 == pchldshminfo->timeout)
            {
                ret = SYS_TIMEOUT;
            }
            else
            {
                ret = pchldshminfo->ret;
            }

            pchldshminfo->status = SYSTEM_EMPTY;
            system_sem_out(shareinfo);
            break;
        }
        system_sem_out(shareinfo);
        usleep(10000); //10ms
    }

    return ret;
}
