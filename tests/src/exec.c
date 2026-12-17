//
// NOTE(wcass77): A signal command must not inherit yabai's other descriptors. If it held
// a client reply socket, that client never saw EOF and `yabai -m query` hung until the
// signal command exited.
//

#define EXEC_TEST_FD 9

static int exec_test_child_status(bool close_inherited_fds)
{
    int pipefd[2];
    if (pipe(pipefd) == -1) return -1;

    // Mimic an accepted client socket: open and not marked close-on-exec.
    dup2(pipefd[1], EXEC_TEST_FD);
    fcntl(EXEC_TEST_FD, F_SETFD, 0);

    // Exits 0 only if descriptor 9 is closed in the executed process.
    char *argv[] = { "/bin/sh", "-c", "if : 2>/dev/null >&9; then exit 1; fi; exit 0", NULL };

    fflush(stdout);
    pid_t pid = fork();
    if (pid == 0) {
        if (close_inherited_fds) {
            exec_without_inherited_fds(argv);
        } else {
            execv(argv[0], argv);
        }
        _exit(127);
    }

    close(EXEC_TEST_FD);
    close(pipefd[0]);
    close(pipefd[1]);

    int status = -1;
    if (pid == -1 || waitpid(pid, &status, 0) != pid) return -1;
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

TEST_FUNC(exec_without_inherited_fds_closes_client_sockets,
{
    // Control: a plain exec keeps the descriptor, so the check can detect a leak.
    TEST_CHECK(exec_test_child_status(false), 1);
    TEST_CHECK(exec_test_child_status(true), 0);
});
