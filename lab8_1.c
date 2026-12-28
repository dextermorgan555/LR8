#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

int main(void)
{
    int fd[2];                      /* fd[0] - читання, fd[1] - запис */

    if (pipe(fd) == -1) {
        perror("pipe");
        return EXIT_FAILURE;
    }

    /* Перший дочірній процес: ls -l */
    pid_t pid1 = fork();
    if (pid1 == -1) {
        perror("fork");
        return EXIT_FAILURE;
    }
    if (pid1 == 0) {
        close(fd[0]);
        if (dup2(fd[1], STDOUT_FILENO) == -1) {
            perror("dup2");
            _exit(EXIT_FAILURE);
        }
        close(fd[1]);
        execlp("ls", "ls", "-l", (char *)NULL);
        perror("execlp ls");
        _exit(127);
    }

    /* Другий дочірній процес: grep "\.c$" */
    pid_t pid2 = fork();
    if (pid2 == -1) {
        perror("fork");
        close(fd[0]);
        close(fd[1]);
        waitpid(pid1, NULL, 0);
        return EXIT_FAILURE;
    }
    if (pid2 == 0) {
        close(fd[1]);
        if (dup2(fd[0], STDIN_FILENO) == -1) {
            perror("dup2");
            _exit(EXIT_FAILURE);
        }
        close(fd[0]);
        execlp("grep", "grep", "\\.c$", (char *)NULL);
        perror("execlp grep");
        _exit(127);
    }

    /* Батьківський процес: закрити обидва кінці каналу */
    close(fd[0]);
    close(fd[1]);

    int st1, st2;
    if (waitpid(pid1, &st1, 0) == -1 || waitpid(pid2, &st2, 0) == -1) {
        perror("waitpid");
        return EXIT_FAILURE;
    }

    /* grep повертає 1, якщо збігів немає - це не помилка конвеєра */
    if (WIFEXITED(st1) && WEXITSTATUS(st1) == 0 &&
        WIFEXITED(st2) && WEXITSTATUS(st2) <= 1) {
        printf("\n[Батьківський процес]: Конвеєр (PID %d | PID %d) успішно виконано.\n",
               (int)pid1, (int)pid2);
        return EXIT_SUCCESS;
    }
    fprintf(stderr, "[Батьківський процес]: конвеєр завершився з помилкою.\n");
    return EXIT_FAILURE;
}