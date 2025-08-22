#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>

#define MAX_INPUT 1024
#define MAX_ARGS 100
#define MAX_HISTORY 100

char *history[MAX_HISTORY];
int history_count = 0;

// Save command to history
void add_to_history(char *input) {
    if (history_count < MAX_HISTORY) {
        history[history_count++] = strdup(input);
    }
}

// Display command history
void show_history() {
    for (int i = 0; i < history_count; i++) {
        printf("%d: %s\n", i + 1, history[i]);
    }
}

// Help message
void show_help() {
    printf("SASKEN Shell - Supported Built-ins:\n");
    printf("cd [dir]       Change directory\n");
    printf("pwd            Print working directory\n");
    printf("exit           Exit the shell\n");
    printf("help           Show help info\n");
    printf("clear          Clear terminal\n");
    printf("history        Show command history\n");
    printf("Supports I/O redirection (<, >, >>, 2>, &>) and pipes (|)\n");
}

// Parse input into arguments
void parse_input(char *input, char **args) {
    char *token = strtok(input, " ");
    int i = 0;
    while (token && i < MAX_ARGS - 1) {
        args[i++] = token;
        token = strtok(NULL, " ");
    }
    args[i] = NULL;
}

// Check for pipe
int has_pipe(char **args) {
    for (int i = 0; args[i]; i++) {
        if (strcmp(args[i], "|") == 0) return 1;
    }
    return 0;
}

// Redirection handling
void handle_redirection(char **args) {
    for (int i = 0; args[i]; i++) {
        if (strcmp(args[i], ">") == 0) {
            int fd = open(args[i + 1], O_WRONLY | O_CREAT | O_TRUNC, 0644);
            dup2(fd, STDOUT_FILENO);
            close(fd);
            args[i] = NULL;
        } else if (strcmp(args[i], ">>") == 0) {
            int fd = open(args[i + 1], O_WRONLY | O_CREAT | O_APPEND, 0644);
            dup2(fd, STDOUT_FILENO);
            close(fd);
            args[i] = NULL;
        } else if (strcmp(args[i], "<") == 0) {
            int fd = open(args[i + 1], O_RDONLY);
            dup2(fd, STDIN_FILENO);
            close(fd);
            args[i] = NULL;
        } else if (strcmp(args[i], "2>") == 0) {
            int fd = open(args[i + 1], O_WRONLY | O_CREAT | O_TRUNC, 0644);
            dup2(fd, STDERR_FILENO);
            close(fd);
            args[i] = NULL;
        } else if (strcmp(args[i], "&>") == 0) {
            int fd = open(args[i + 1], O_WRONLY | O_CREAT | O_TRUNC, 0644);
            dup2(fd, STDOUT_FILENO);
            dup2(fd, STDERR_FILENO);
            close(fd);
            args[i] = NULL;
        }
    }
}

// Execute command (non-piped)
void execute_command(char **args) {
    pid_t pid = fork();
    if (pid == 0) {
        handle_redirection(args);
        execvp(args[0], args);
        perror("exec failed");
        exit(EXIT_FAILURE);
    } else if (pid > 0) {
        wait(NULL);
    } else {
        perror("fork");
    }
}

// Execute multiple piped commands
void execute_multiple_pipes(char **args) {
    int num_pipes = 0;
    for (int i = 0; args[i]; i++) {
        if (strcmp(args[i], "|") == 0) num_pipes++;
    }

    char *commands[num_pipes + 1][MAX_ARGS];
    int cmd_index = 0, arg_index = 0;

    for (int i = 0; args[i]; i++) {
        if (strcmp(args[i], "|") == 0) {
            commands[cmd_index][arg_index] = NULL;
            cmd_index++;
            arg_index = 0;
        } else {
            commands[cmd_index][arg_index++] = args[i];
        }
    }
    commands[cmd_index][arg_index] = NULL;

    int pipefd[2 * num_pipes];
    for (int i = 0; i < num_pipes; i++) {
        if (pipe(pipefd + 2 * i) < 0) {
            perror("pipe");
            exit(EXIT_FAILURE);
        }
    }

    for (int i = 0; i <= num_pipes; i++) {
        pid_t pid = fork();
        if (pid == 0) {
            if (i > 0) dup2(pipefd[(i - 1) * 2], STDIN_FILENO);
            if (i < num_pipes) dup2(pipefd[i * 2 + 1], STDOUT_FILENO);

            for (int j = 0; j < 2 * num_pipes; j++) close(pipefd[j]);

            handle_redirection(commands[i]);
            execvp(commands[i][0], commands[i]);
            perror("execvp");
            exit(EXIT_FAILURE);
        }
    }

    for (int i = 0; i < 2 * num_pipes; i++) close(pipefd[i]);
    for (int i = 0; i <= num_pipes; i++) wait(NULL);
}

// Shell main loop
int main() {
    char input[MAX_INPUT];
    char *args[MAX_ARGS];

    while (1) {
        printf("SASKEN$ ");
        fflush(stdout);

        if (!fgets(input, MAX_INPUT, stdin)) break;
        input[strcspn(input, "\n")] = 0;
        if (strlen(input) == 0) continue;

        add_to_history(input);
        parse_input(input, args);

        // Built-in commands
        if (strcmp(args[0], "exit") == 0) {
            break;
        } else if (strcmp(args[0], "cd") == 0) {
            if (!args[1]) fprintf(stderr, "cd: missing argument\n");
            else if (chdir(args[1]) != 0) perror("cd");
        } else if (strcmp(args[0], "pwd") == 0) {
            char cwd[1024];
            if (getcwd(cwd, sizeof(cwd))) printf("%s\n", cwd);
            else perror("pwd");
        } else if (strcmp(args[0], "help") == 0) {
            show_help();
        } else if (strcmp(args[0], "clear") == 0) {
            system("clear");
        } else if (strcmp(args[0], "history") == 0) {
            show_history();
        } else if (has_pipe(args)) {
            execute_multiple_pipes(args);
        } else {
            execute_command(args);
        }
    }

    for (int i = 0; i < history_count; i++) free(history[i]);
    return 0;
}

