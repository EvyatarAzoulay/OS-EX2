/*
 * ex2_client.c - Operating Systems, Exercise 2
 *
 * Signal + file based client/server calculator - CLIENT side.
 *
 * Usage:
 *   ex2_client.out P1 P2 P3 P4
 *     P1 - server PID
 *     P2 - first numeric value
 *     P3 - operation code: 1=add 2=sub 3=mul 4=div
 *     P4 - second numeric value
 *
 * The client creates "to_srv" (exclusively - O_CREAT|O_EXCL) with:
 *     <own_pid> P2 P3 P4
 * then signals the server (SIGUSR1) and waits for SIGUSR2, at which point
 * it reads its answer from "to_client_<own_pid>", prints it, deletes the
 * file and exits.
 *
 * If "to_srv" already exists (another client is currently using it) the
 * client sleeps a random 1-5s and retries, up to 10 times total.
 *
 * Build:  gcc -Wall -Wextra -o ex2_client.out ex2_client.c
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <fcntl.h>
#include <time.h>
#include <sys/types.h>

#define TO_SRV_FILE "to_srv"
#define MAX_LINE 256
#define MAX_ATTEMPTS 10

static int parse_long(const char *s, long *out)
{
    char *endptr;
    errno = 0;
    long v = strtol(s, &endptr, 10);
    if (errno != 0 || endptr == s || *endptr != '\0')
        return -1;
    *out = v;
    return 0;
}

/* Tries to atomically create to_srv and write the request into it.
 * Returns 0 on success, -1 if it gave up after MAX_ATTEMPTS. */
static int create_request_file(pid_t own_pid, long v1, long op, long v2)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    srand((unsigned int)(ts.tv_nsec ^ getpid()));

    for (int attempt = 1; attempt <= MAX_ATTEMPTS; attempt++) {
        int fd = open(TO_SRV_FILE, O_CREAT | O_EXCL | O_WRONLY, 0644);
        if (fd >= 0) {
            char buf[MAX_LINE];
            int len = snprintf(buf, sizeof(buf), "%ld %ld %ld %ld\n",
                                (long)own_pid, v1, op, v2);
            if (write(fd, buf, (size_t)len) < 0) {
                perror("write(to_srv) failed");
                close(fd);
                unlink(TO_SRV_FILE);
                return -1;
            }
            close(fd);
            return 0;
        }

        if (errno != EEXIST) {
            perror("open(to_srv) failed");
            return -1;
        }

        /* to_srv is currently owned by another client - wait 1..5s and
         * retry, per assignment section 4.d. */
        int wait_secs = 1 + (rand() % 5);
        fprintf(stderr, "to_srv is busy (attempt %d/%d), retrying in %ds...\n",
                attempt, MAX_ATTEMPTS, wait_secs);
        sleep((unsigned int)wait_secs);
    }

    return -1;
}

int main(int argc, char *argv[])
{
    if (argc != 5) {
        fprintf(stderr, "Usage: %s <server_pid> <value1> <op_code 1-4> <value2>\n", argv[0]);
        return 1;
    }

    long server_pid, v1, op, v2;
    if (parse_long(argv[1], &server_pid) < 0 ||
        parse_long(argv[2], &v1) < 0 ||
        parse_long(argv[3], &op) < 0 ||
        parse_long(argv[4], &v2) < 0) {
        fprintf(stderr, "Error: all 4 parameters must be integers.\n");
        return 1;
    }
    if (op < 1 || op > 4) {
        fprintf(stderr, "Error: operation code must be 1 (add), 2 (sub), 3 (mul) or 4 (div).\n");
        return 1;
    }

    pid_t own_pid = getpid();

    /* Block SIGUSR2 BEFORE announcing ourselves to the server, so we can
     * never miss the reply signal between kill() and the wait below. */
    sigset_t waitset;
    sigemptyset(&waitset);
    sigaddset(&waitset, SIGUSR2);
    if (sigprocmask(SIG_BLOCK, &waitset, NULL) < 0) {
        perror("sigprocmask");
        return 1;
    }

    char client_file[64];
    snprintf(client_file, sizeof(client_file), "to_client_%ld", (long)own_pid);

    if (create_request_file(own_pid, v1, op, v2) < 0) {
        fprintf(stderr, "Error: could not create '%s' after %d attempts, giving up.\n",
                TO_SRV_FILE, MAX_ATTEMPTS);
        /* nothing of ours was created successfully - nothing to clean up */
        return 1;
    }

    if (kill((pid_t)server_pid, SIGUSR1) < 0) {
        perror("kill(server, SIGUSR1) failed - is the server PID correct and running?");
        unlink(TO_SRV_FILE);
        return 1;
    }

    /* Wait for the server (child) to signal us back. */
    siginfo_t info;
    int signo = sigwaitinfo(&waitset, &info);
    if (signo < 0) {
        perror("sigwaitinfo");
        unlink(client_file);
        return 1;
    }

    int fd = open(client_file, O_RDONLY);
    if (fd < 0) {
        perror("open(to_client_xxx) failed");
        return 1;
    }
    char buf[MAX_LINE];
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    unlink(client_file);

    if (n <= 0) {
        fprintf(stderr, "Error: empty/unreadable answer from server.\n");
        return 1;
    }
    buf[n] = '\0';

    double result;
    char errbuf[MAX_LINE];
    if (sscanf(buf, "OK %lf", &result) == 1) {
        /* Print as integer when the result is a whole number, matching
         * the style of the example in the assignment (e.g. "40"). */
        if (result == (long)result)
            printf("%ld\n", (long)result);
        else
            printf("%.10g\n", result);
    } else if (sscanf(buf, "ERR %[^\n]", errbuf) == 1) {
        fprintf(stderr, "Server error: %s\n", errbuf);
        return 1;
    } else {
        fprintf(stderr, "Unrecognized server reply: %s\n", buf);
        return 1;
    }

    return 0;
}
