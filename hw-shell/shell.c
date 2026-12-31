#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#include "tokenizer.h"

static bool interactive;
static pid_t shell_group;
static struct termios shell_modes;
struct job {
  pid_t pid;
  struct job *next;
};
static struct job *stopped_jobs;
static bool exiting;

static void set_signals(void (*action)(int)) {
  int signals[] = {SIGINT, SIGQUIT, SIGTSTP, SIGTTIN, SIGTTOU};
  for (size_t i = 0; i < sizeof(signals) / sizeof(signals[0]); i++)
    signal(signals[i], action);
}

static void init_shell(void) {
  interactive = isatty(STDIN_FILENO) && tcgetpgrp(STDIN_FILENO) >= 0;
  if (!interactive)
    return;
  while (tcgetpgrp(STDIN_FILENO) != getpgrp())
    kill(-getpgrp(), SIGTTIN);
  set_signals(SIG_IGN);
  if (getpgrp() != getpid() && setpgid(0, 0) < 0) {
    perror("setpgid");
    exit(1);
  }
  shell_group = getpgrp();
  if (tcsetpgrp(STDIN_FILENO, shell_group) < 0 ||
      tcgetattr(STDIN_FILENO, &shell_modes) < 0) {
    perror("terminal");
    exit(1);
  }
}

static int wait_foreground(pid_t pid) {
  int status;
  pid_t result;
  do {
    result = waitpid(pid, &status, interactive ? WUNTRACED : 0);
  } while (result < 0 && errno == EINTR);
  if (result < 0)
    perror("waitpid");
  if (interactive) {
    tcsetpgrp(STDIN_FILENO, shell_group);
    tcsetattr(STDIN_FILENO, TCSADRAIN, &shell_modes);
  }
  if (result < 0)
    return 1;
  if (WIFSTOPPED(status)) {
    struct job *job = malloc(sizeof(*job));
    if (!job) {
      perror("malloc");
      kill(-pid, SIGKILL);
      waitpid(pid, NULL, 0);
      return 1;
    }
    job->pid = pid;
    job->next = stopped_jobs;
    stopped_jobs = job;
    fprintf(stderr, "\nStopped %d (use fg to resume)\n", pid);
    return 128 + WSTOPSIG(status);
  }
  if (WIFSIGNALED(status)) {
    if (interactive)
      fputc('\n', stderr);
    return 128 + WTERMSIG(status);
  }
  return WEXITSTATUS(status);
}

/* A slash selects a pathname directly. Empty PATH entries mean cwd. */
static void exec_program(char **argv) {
  if (strchr(argv[0], '/')) {
    execv(argv[0], argv);
  } else if (*argv[0]) {
    const char *path = getenv("PATH");
    char *copy = strdup(path ? path : "/bin:/usr/bin");
    if (!copy) {
      perror("strdup");
      _exit(1);
    }
    char *cursor = copy;
    char *dir;
    int error = ENOENT;
    while ((dir = strsep(&cursor, ":")) != NULL) {
      char *file;
      if (asprintf(&file, "%s/%s", *dir ? dir : ".", argv[0]) < 0) {
        perror("asprintf");
        _exit(1);
      }
      execv(file, argv);
      int reason = errno;
      free(file);
      if (reason == EACCES)
        error = reason;
      else if (reason != ENOENT && reason != ENOTDIR) {
        error = reason;
        break;
      }
    }
    free(copy);
    errno = error;
  } else {
    errno = ENOENT;
  }
  int code = errno == ENOENT ? 127 : 126;
  perror(argv[0]);
  _exit(code);
}

static int run_program(char **argv, int input, int output) {
  pid_t pid = fork();
  if (pid < 0) {
    perror("fork");
    return 1;
  }
  if (pid == 0) {
    if (interactive) {
      if (setpgid(0, 0) < 0 || tcsetpgrp(STDIN_FILENO, getpid()) < 0) {
        perror("foreground");
        _exit(1);
      }
    }
    set_signals(SIG_DFL);
    if (dup2(input, STDIN_FILENO) < 0 || dup2(output, STDOUT_FILENO) < 0) {
      perror("dup2");
      _exit(1);
    }
    exec_program(argv);
  }
  if (interactive) {
    /* Both sides establish the group before either needs the terminal. */
    setpgid(pid, pid);
    tcsetpgrp(STDIN_FILENO, pid);
  }
  return wait_foreground(pid);
}

static int dispatch(char **argv, int input, int output) {
  if (!argv[0])
    return 0;
  if (!strcmp(argv[0], "?")) {
    dprintf(output, "? - show this help menu\nexit - exit the command shell\n"
                    "pwd - print working directory\ncd [dir] - change directory\n"
                    "fg - resume the stopped program\n");
  } else if (!strcmp(argv[0], "exit")) {
    exiting = true;
  } else if (!strcmp(argv[0], "pwd")) {
    char *cwd = getcwd(NULL, 0);
    if (!cwd) {
      perror("pwd");
      return 1;
    }
    int written = dprintf(output, "%s\n", cwd);
    free(cwd);
    if (written < 0) {
      perror("pwd");
      return 1;
    }
  } else if (!strcmp(argv[0], "cd")) {
    if (argv[1] && argv[2]) {
      fprintf(stderr, "cd: too many arguments\n");
      return 1;
    }
    const char *dir = argv[1] ? argv[1] : getenv("HOME");
    if (!dir) {
      fprintf(stderr, "cd: HOME not set\n");
      return 1;
    }
    if (chdir(dir) < 0) {
      perror(dir);
      return 1;
    }
    char *cwd = getcwd(NULL, 0);
    if (cwd) {
      setenv("PWD", cwd, 1);
      free(cwd);
    }
  } else if (!strcmp(argv[0], "fg")) {
    if (!stopped_jobs) {
      fprintf(stderr, "fg: no stopped job\n");
      return 1;
    }
    struct job *job = stopped_jobs;
    pid_t pid = job->pid;
    stopped_jobs = job->next;
    free(job);
    tcsetpgrp(STDIN_FILENO, pid);
    kill(-pid, SIGCONT);
    return wait_foreground(pid);
  } else {
    return run_program(argv, input, output);
  }
  return 0;
}

static int execute(struct tokens *tokens) {
  size_t length = tokens_get_length(tokens);
  char **argv = calloc(length + 1, sizeof(*argv));
  if (!argv) {
    perror("calloc");
    return 1;
  }
  size_t argc = 0;
  int input = STDIN_FILENO, output = STDOUT_FILENO;
  int status = 1;
  for (size_t i = 0; i < length; i++) {
    char *word = tokens_get_token(tokens, i);
    if (!tokens_is_redirect(tokens, i)) {
      argv[argc++] = word;
      continue;
    }
    if (++i == length || tokens_is_redirect(tokens, i)) {
      fprintf(stderr, "shell: missing filename after %s\n", word);
      goto cleanup;
    }
    char *name = tokens_get_token(tokens, i);
    bool reading = word[0] == '<';
    int flags = reading ? O_RDONLY : O_WRONLY | O_CREAT | (word[1] ? O_APPEND : O_TRUNC);
    int fd = open(name, flags | O_CLOEXEC, 0666);
    if (fd < 0) {
      perror(name);
      goto cleanup;
    }
    int *target = reading ? &input : &output;
    if (*target > STDOUT_FILENO)
      close(*target);
    *target = fd;
  }
  status = dispatch(argv, input, output);
cleanup:
  if (input != STDIN_FILENO)
    close(input);
  if (output != STDOUT_FILENO)
    close(output);
  free(argv);
  return status;
}

int main(void) {
  init_shell();
  setvbuf(stdin, NULL, _IONBF, 0);
  char *line = NULL;
  size_t capacity = 0;
  int status = 0;
  for (int number = 0; !exiting; number++) {
    if (interactive) {
      printf("%d: ", number);
      fflush(stdout);
    }
    if (getline(&line, &capacity, stdin) < 0)
      break;
    line[strcspn(line, "\n")] = '\0';
    struct tokens *tokens = tokenize(line);
    if (!tokens) {
      perror("shell: invalid command");
      status = 2;
      continue;
    }
    if (tokens_get_length(tokens))
      status = execute(tokens);
    tokens_destroy(tokens);
  }
  free(line);
  while (stopped_jobs) {
    struct job *job = stopped_jobs;
    stopped_jobs = job->next;
    kill(-job->pid, SIGHUP);
    kill(-job->pid, SIGCONT);
    free(job);
  }
  return status;
}
