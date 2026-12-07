/*
 * ex2_srv.c - Operating Systems, Exercise 2
 *
 * Signal + file based client/server calculator - SERVER side.
 *
 * Protocol summary:
 *   - A client creates the shared file "to_srv" (O_CREAT|O_EXCL, so only
 *     one client can "own" it at a time) containing:
 *         <client_pid> <value1> <op_code> <value2>
 *     and then sends SIGUSR1 to the server (identified by its PID, given
 *     to the client on the command line).
 *   - The server, upon SIGUSR1, forks a child. The child:
 *       1. reads to_srv
 *       2. deletes to_srv immediately (so the next client can proceed)
 *       3. performs the requested calculation IN THE CHILD (parallel per
 *          client, as required by the assignment)
 *       4. writes the result into "to_client_<client_pid>"
 *       5. sends SIGUSR2 to the client
 *       6. exits
 *   - The parent never blocks on the child; SIGCHLD is reaped in the same
 *     synchronous loop so no zombies are left behind.
 *
 * Build:  gcc -Wall -Wextra -o ex2_srv.out ex2_srv.c
 * Run:    ./ex2_srv.out            (prints its own PID, then runs until
 *                                    killed with SIGINT/SIGTERM)
 */

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <sys/types.h>

#define TO_SRV_FILE "to_srv"
#define MAX_LINE 256

static volatile sig_atomic_t g_keep_running = 1;

/* op codes, per assignment: 1=add 2=sub 3=mul 4=div */
static int compute(long v1, int op, long v2, double *out, const char **err)
{
    switch (op) {
        case 1: *out = (double)v1 + (double)v2; return 0;
        case 2: *out = (double)v1 - (double)v2; return 0;
        case 3: *out = (double)v1 * (double)v2; return 0;
        case 4:
            if (v2 == 0) {
                *err = "division by zero";
                return -1;
            }
            *out = (double)v1 / (double)v2;
            return 0;
        default:
            *err = "unknown operation code";
            return -1;
    }
}

/* Reads "to_srv" fully, parses "<client_pid> <v1> <op> <v2>", then deletes
 * the file. Returns 0 on success, -1 on failure (nothing usable to do). */
static int read_and_remove_request(pid_t *client_pid, long *v1, int *op, long *v2)
{
    int fd = open(TO_SRV_FILE, O_RDONLY);
    if (fd < 0) {
        perror("[child] open(to_srv) for reading failed");
        return -1;
    }

    char buf[MAX_LINE];
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);

    /* Delete the request file as early as possible - while it exists no
     * other client can create a new one (see assignment section 4.f). */
    if (unlink(TO_SRV_FILE) < 0 && errno != ENOENT) {
        perror("[child] unlink(to_srv) failed");
        /* not fatal for the computation itself, but worth reporting */
    }

    if (n <= 0) {
        fprintf(stderr, "[child] to_srv was empty or unreadable\n");
        return -1;
    }
    buf[n] = '\0';

    long pid_val;
    if (sscanf(buf, "%ld %ld %d %ld", &pid_val, v1, op, v2) != 4) {
        fprintf(stderr, "[child] malformed request: %s\n", buf);
        return -1;
    }
    *client_pid = (pid_t)pid_val;
    return 0;
}

static void handle_client_request(void)
{
    pid_t client_pid;
    long v1, v2;
    int op;

    if (read_and_remove_request(&client_pid, &v1, &op, &v2) < 0) {
        /* nothing we can reply with - no client PID known reliably */
        return;
    }

    double result = 0;
    const char *err = NULL;
    int rc = compute(v1, op, v2, &result, &err);

    char client_file[64];
    snprintf(client_file, sizeof(client_file), "to_client_%ld", (long)client_pid);

    int fd = open(client_file, O_CREAT | O_WRONLY | O_TRUNC, 0644);
    if (fd < 0) {
        perror("[child] open(to_client_xxx) failed");
        return;
    }

    char out[MAX_LINE];
    int len;
    if (rc == 0) {
        len = snprintf(out, sizeof(out), "OK %.10g\n", result);
    } else {
        len = snprintf(out, sizeof(out), "ERR %s\n", err ? err : "error");
    }
    if (write(fd, out, (size_t)len) < 0)
        perror("[child] write(to_client_xxx) failed");
    close(fd);

    if (kill(client_pid, SIGUSR2) < 0)
        perror("[child] kill(client, SIGUSR2) failed");
}

static void reap_children(void)
{
    int status;
    pid_t pid;
    while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
        /* child reaped, nothing else to do */
        (void)status;
    }
}

static void on_term(int signo)
{
    (void)signo;
    g_keep_running = 0;
}

int main(void)
{
    /* Start clean: remove a stale to_srv from a previous crashed run. */
    if (unlink(TO_SRV_FILE) < 0 && errno != ENOENT)
        perror("unlink(to_srv) at startup");

    printf("Server PID = %d\n", getpid());
    printf("Waiting for client requests (Ctrl+C / SIGTERM to stop)...\n");
    fflush(stdout);

    /* Let SIGINT/SIGTERM break the wait loop cleanly. */
    struct sigaction sa_term;
    memset(&sa_term, 0, sizeof(sa_term));
    sa_term.sa_handler = on_term;
    sigaction(SIGINT, &sa_term, NULL);
    sigaction(SIGTERM, &sa_term, NULL);

    /* We handle SIGUSR1 (client->server "new request") and SIGCHLD
     * (child finished) synchronously via sigwaitinfo, so we block both
     * of them for the whole lifetime of the process. This avoids all the
     * classic races of asynchronous signal handlers. */
    sigset_t waitset;
    sigemptyset(&waitset);
    sigaddset(&waitset, SIGUSR1);
    sigaddset(&waitset, SIGCHLD);
    if (sigprocmask(SIG_BLOCK, &waitset, NULL) < 0) {
        perror("sigprocmask");
        exit(1);
    }

    while (g_keep_running) {
        siginfo_t info;
        int signo = sigwaitinfo(&waitset, &info);
        if (signo < 0) {
            if (errno == EINTR)
                continue; /* interrupted by SIGINT/SIGTERM handler */
            perror("sigwaitinfo");
            break;
        }

        if (signo == SIGCHLD) {
            reap_children();
            continue;
        }

        if (signo == SIGUSR1) {
            pid_t child = fork();
            if (child < 0) {
                perror("fork");
                continue;
            }
            if (child == 0) {
                /* child process: handle this one request, then exit */
                handle_client_request();
                _exit(0);
            }
            /* parent: keep looping immediately, SIGCHLD will reap later */
        }
    }

    reap_children();
    unlink(TO_SRV_FILE);
    printf("Server shutting down.\n");
    return 0;
}
