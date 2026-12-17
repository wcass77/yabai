//
// NOTE(wcass77): A signal command must not inherit yabai's other descriptors. If it held
// a client reply socket, that client never saw EOF and `yabai -m query` hung until the
// signal command exited.
//

#define EXEC_TEST_FD 9

static int exec_test_child_status(bool close_inherited_fds, bool stderr_cloexec)
{
    int pipefd[2];
    if (pipe(pipefd) == -1) return -1;

    //
    // Exits 0 if descriptor 9 is closed and stderr is still open, 1 if descriptor 9 leaked,
    // and 3 if stderr was dropped. A subshell keeps a failed redirect from aborting dash.
    //

    char *argv[] = { "/bin/sh", "-c", "if (true >&9) 2>/dev/null; then exit 1; fi; (true >&2) || exit 3; exit 0", NULL };

    fflush(stdout);
    pid_t pid = fork();
    if (pid == 0) {
        // Mimic an accepted client socket: open and not close-on-exec. Done in the child so
        // the test runner's own descriptor table is untouched.
        if (dup2(pipefd[1], EXEC_TEST_FD) == -1) _exit(126);
        fcntl(EXEC_TEST_FD, F_SETFD, 0);
        if (stderr_cloexec) fcntl(STDERR_FILENO, F_SETFD, FD_CLOEXEC);

        if (close_inherited_fds) {
            exec_without_inherited_fds(argv);
        } else {
            execv(argv[0], argv);
        }
        _exit(127);
    }

    close(pipefd[0]);
    close(pipefd[1]);
    if (pid == -1) return -1;

    int status = -1;
    pid_t result;
    while ((result = waitpid(pid, &status, 0)) == -1 && errno == EINTR) {}
    if (result != pid) return -1;
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

TEST_FUNC(exec_without_inherited_fds_closes_client_sockets,
{
    // Control: a plain exec keeps the descriptor, so the check can detect a leak.
    TEST_CHECK(exec_test_child_status(false, false), 1);
    TEST_CHECK(exec_test_child_status(true, false), 0);

    // A standard descriptor that is already close-on-exec must stay closed.
    TEST_CHECK(exec_test_child_status(true, true), 3);
});
