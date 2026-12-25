// Starts programs so that they live on when the launcher ends.
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

// Linux describes its apps in text files, which Blood reads by itself.
uint64_t waffle_app_facts(const uint8_t *of, uint64_t of_len, uint8_t *out, uint64_t room) {
    (void)of; (void)of_len; (void)out; (void)room;
    return 0;
}

// 'what' is the folder to start in, or nothing, and then the program and its arguments, each ending in
// a zero byte. Answers 1 once the program itself runs, 0 when it cannot.
uint32_t waffle_open_app(const uint8_t *what, uint64_t len) {
    if (len < 2 || what[len - 1] != 0) return 0;
    const char *text = (const char *)what;
    uint64_t parts = 0;
    for (uint64_t i = 0; i < len; i++) parts += what[i] == 0;
    if (parts < 2) return 0;
    char **argv = calloc(parts, sizeof *argv); // one fewer argument than parts, and the null at the end
    if (!argv) return 0;
    const char *dir = text, *at = text + strlen(text) + 1;
    for (uint64_t i = 0; i + 1 < parts; i++, at += strlen(at) + 1) argv[i] = (char *)at;

    int report[2];
    if (pipe2(report, O_CLOEXEC) != 0) { free(argv); return 0; }
    pid_t child = fork();
    if (child == 0) {
        // A grandchild in its own session: closing the launcher or its terminal does not end it, and
        // the system collects it, not us.
        setsid();
        pid_t app = fork();
        if (app != 0) _exit(app < 0 ? 1 : 0);
        if (*dir && chdir(dir) != 0) { /* the app still starts, in our folder */ }
        int nowhere = open("/dev/null", O_RDWR);
        if (nowhere >= 0) { dup2(nowhere, 0); dup2(nowhere, 1); dup2(nowhere, 2); if (nowhere > 2) close(nowhere); }
        sigset_t none;
        sigemptyset(&none);
        sigprocmask(SIG_SETMASK, &none, NULL);
        signal(SIGPIPE, SIG_DFL);
        execvp(argv[0], argv);
        int why = errno;
        (void)!write(report[1], &why, sizeof why);
        _exit(127);
    }
    free(argv);
    close(report[1]);
    int status = 1, why = 0;
    if (child > 0) while (waitpid(child, &status, 0) < 0 && errno == EINTR) { }
    // Nothing to read means the pipe closed as the program started.
    ssize_t n;
    while ((n = read(report[0], &why, sizeof why)) < 0 && errno == EINTR) { }
    close(report[0]);
    return child > 0 && status == 0 && n == 0;
}
