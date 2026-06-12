/*
Name:Shyam S Suryavanshi
Project: MiniShell
Date:10/06/2026
*/
#include "main.h"

static char *external_commands[MAX_CMDS];
static volatile sig_atomic_t foreground_pid = 0;
static char current_prompt[MAX_INPUT] = "msh> ";

static const char *builtins[] = {
    "echo", "printf", "read", "cd", "pwd", "pushd", "popd", "dirs", "let",
    "eval", "set", "unset", "export", "declare", "typeset", "readonly",
    "getopts", "source", "exit", "exec", "shopt", "caller", "true", "type",
    "hash", "bind", "help", NULL
};

int main(void)
{
    char prompt[MAX_INPUT] = "msh> ";
    char input_string[MAX_INPUT];

    signal(SIGINT, signal_handler);
    signal(SIGTSTP, signal_handler);
    extract_external_commands(external_commands);
    scan_input(prompt, input_string);
    return 0;
}

void scan_input(char *prompt, char *input_string)
{
    int status = 0;

    while (1)
    {
        strcpy(current_prompt, prompt);
        printf("%s", prompt);
        fflush(stdout);

        if (fgets(input_string, MAX_INPUT, stdin) == NULL)
        {
            putchar('\n');
            exit(status);
        }

        input_string[strcspn(input_string, "\n")] = '\0';
        trim(input_string);

        if (is_blank(input_string))
            continue;

        if (strncmp(input_string, "PS1=", 4) == 0)
        {
            copy_change(prompt, input_string);
            continue;
        }

        if (strncmp(input_string, "echo", 4) == 0 &&
            (input_string[4] == '\0' || isspace((unsigned char)input_string[4])))
        {
            echo(input_string, status);
            status = 0;
            continue;
        }

        char command_copy[MAX_INPUT];
        strncpy(command_copy, input_string, sizeof(command_copy) - 1);
        command_copy[sizeof(command_copy) - 1] = '\0';

        char *command = get_command(command_copy);
        int type = check_command_type(command);

        if (type == NO_COMMAND)
            continue;

        if (type == BUILTIN)
        {
            execute_internal_commands(input_string);
            status = 0;
        }
        else
        {
            status = execute_external_command(input_string);
        }
    }
}

char *get_command(char *input_string)
{
    return strtok(input_string, " \t");
}

void copy_change(char *prompt, char *input_string)
{
    char *new_prompt = input_string + 4;

    if (*new_prompt == '\0')
        strcpy(prompt, "msh> ");
    else
    {
        snprintf(prompt, MAX_INPUT, "%s", new_prompt);
        if (prompt[strlen(prompt) - 1] != ' ')
            strncat(prompt, " ", MAX_INPUT - strlen(prompt) - 1);
    }
}

int check_command_type(char *command)
{
    if (command == NULL || *command == '\0')
        return NO_COMMAND;

    for (int i = 0; builtins[i] != NULL; i++)
    {
        if (strcmp(command, builtins[i]) == 0)
            return BUILTIN;
    }

    for (int i = 0; external_commands[i] != NULL; i++)
    {
        if (strcmp(command, external_commands[i]) == 0)
            return EXTERNAL;
    }

    return EXTERNAL;
}

void echo(char *input_string, int status)
{
    char *arg = input_string + 4;

    while (isspace((unsigned char)*arg))
        arg++;

    if (strcmp(arg, "$?") == 0)
        printf("%d\n", status);
    else if (strcmp(arg, "$$") == 0)
        printf("%ld\n", (long)getpid());
    else if (strcmp(arg, "$SHELL") == 0)
    {
        char path[MAX_INPUT];
        ssize_t len = readlink("/proc/self/exe", path, sizeof(path) - 1);
        if (len != -1)
        {
            path[len] = '\0';
            printf("%s\n", path);
        }
        else
            perror("readlink");
    }
    else
        printf("%s\n", arg);
}

void execute_internal_commands(char *input_string)
{
    char copy[MAX_INPUT];
    char *argv[MAX_ARGS];
    int argc;

    strncpy(copy, input_string, sizeof(copy) - 1);
    copy[sizeof(copy) - 1] = '\0';
    argc = split_words(copy, argv);

    if (argc == 0)
        return;

    if (strcmp(argv[0], "exit") == 0)
        exit(0);
    else if (strcmp(argv[0], "pwd") == 0)
    {
        char cwd[MAX_INPUT];
        if (getcwd(cwd, sizeof(cwd)) != NULL)
            printf("%s\n", cwd);
        else
            perror("pwd");
    }
    else if (strcmp(argv[0], "cd") == 0)
    {
        const char *path = argv[1] != NULL ? argv[1] : getenv("HOME");
        if (path == NULL)
            path = ".";
        if (chdir(path) == -1)
            perror("cd");
    }
    else if (strcmp(argv[0], "true") == 0)
        return;
    else
        execute_external_command(input_string);
}

void signal_handler(int sig_num)
{
    if (foreground_pid > 0)
        kill(foreground_pid, sig_num);
    else
    {
        write(STDOUT_FILENO, "\n", 1);
        write(STDOUT_FILENO, current_prompt, strlen(current_prompt));
    }
}

void extract_external_commands(char **commands)
{
    FILE *fp = fopen("external_commands.txt", "r");
    char line[MAX_INPUT];
    int count = 0;

    if (fp == NULL)
        return;

    while (count < MAX_CMDS - 1 && fgets(line, sizeof(line), fp) != NULL)
    {
        line[strcspn(line, "\r\n")] = '\0';
        trim(line);
        if (!is_blank(line))
            commands[count++] = strdup(line);
    }

    commands[count] = NULL;
    fclose(fp);
}

int execute_external_command(char *input_string)
{
    int background = is_background_command(input_string);
    return execute_pipeline(input_string, background);
}

int execute_pipeline(char *input_string, int background)
{
    char command_line[MAX_INPUT];
    char *commands[MAX_ARGS];
    pid_t pids[MAX_ARGS];
    int command_count = 0;
    int previous_read = -1;
    int status = 0;

    strncpy(command_line, input_string, sizeof(command_line) - 1);
    command_line[sizeof(command_line) - 1] = '\0';

    for (char *token = strtok(command_line, "|"); token != NULL && command_count < MAX_ARGS;
         token = strtok(NULL, "|"))
    {
        trim(token);
        commands[command_count++] = token;
    }

    if (command_count == 0)
        return 0;

    for (int i = 0; i < command_count; i++)
    {
        int pipe_fd[2] = {-1, -1};
        if (i < command_count - 1 && pipe(pipe_fd) == -1)
        {
            perror("pipe");
            return 1;
        }

        pid_t pid = fork();
        if (pid == -1)
        {
            perror("fork");
            return 1;
        }

        if (pid == 0)
        {
            char *argv[MAX_ARGS];
            int argc = split_words(commands[i], argv);

            signal(SIGINT, SIG_DFL);
            signal(SIGTSTP, SIG_DFL);

            if (previous_read != -1)
            {
                dup2(previous_read, STDIN_FILENO);
                close(previous_read);
            }

            if (i < command_count - 1)
            {
                close(pipe_fd[0]);
                dup2(pipe_fd[1], STDOUT_FILENO);
                close(pipe_fd[1]);
            }

            for (int j = 0; j < argc; j++)
            {
                if (strcmp(argv[j], "<") == 0 || strcmp(argv[j], ">") == 0 || strcmp(argv[j], ">>") == 0)
                {
                    int fd;
                    int flags = 0;

                    if (argv[j + 1] == NULL)
                    {
                        fprintf(stderr, "msh: missing file for redirection\n");
                        exit(1);
                    }

                    if (strcmp(argv[j], "<") == 0)
                        flags = O_RDONLY;
                    else if (strcmp(argv[j], ">") == 0)
                        flags = O_WRONLY | O_CREAT | O_TRUNC;
                    else
                        flags = O_WRONLY | O_CREAT | O_APPEND;

                    fd = open(argv[j + 1], flags, 0644);
                    if (fd == -1)
                    {
                        perror(argv[j + 1]);
                        exit(1);
                    }

                    dup2(fd, strcmp(argv[j], "<") == 0 ? STDIN_FILENO : STDOUT_FILENO);
                    close(fd);
                    argv[j] = NULL;
                    break;
                }
            }

            if (argc == 0 || argv[0] == NULL)
                exit(0);

            execvp(argv[0], argv);
            fprintf(stderr, "msh: %s: command not found\n", argv[0]);
            exit(127);
        }

        pids[i] = pid;

        if (previous_read != -1)
            close(previous_read);
        if (i < command_count - 1)
        {
            close(pipe_fd[1]);
            previous_read = pipe_fd[0];
        }
    }

    if (background)
    {
        printf("[%d] running in background\n", pids[command_count - 1]);
        return 0;
    }

    foreground_pid = pids[command_count - 1];

    for (int i = 0; i < command_count; i++)
    {
        int child_status;
        waitpid(pids[i], &child_status, WUNTRACED);
        if (i == command_count - 1)
        {
            if (WIFEXITED(child_status))
                status = WEXITSTATUS(child_status);
            else if (WIFSIGNALED(child_status))
                status = 128 + WTERMSIG(child_status);
            else if (WIFSTOPPED(child_status))
            {
                printf("\n[%d] stopped\n", pids[i]);
                status = 128 + WSTOPSIG(child_status);
            }
        }
    }

    foreground_pid = 0;
    return status;
}

int split_words(char *line, char **argv)
{
    int argc = 0;
    char *token = strtok(line, " \t");

    while (token != NULL && argc < MAX_ARGS - 1)
    {
        argv[argc++] = token;
        token = strtok(NULL, " \t");
    }

    argv[argc] = NULL;
    return argc;
}

int is_blank(const char *str)
{
    while (*str)
    {
        if (!isspace((unsigned char)*str))
            return 0;
        str++;
    }
    return 1;
}

int is_background_command(char *input_string)
{
    size_t len;

    trim(input_string);
    len = strlen(input_string);
    if (len > 0 && input_string[len - 1] == '&')
    {
        input_string[len - 1] = '\0';
        trim(input_string);
        return 1;
    }
    return 0;
}

void trim(char *str)
{
    char *start = str;
    char *end;

    while (isspace((unsigned char)*start))
        start++;

    if (start != str)
        memmove(str, start, strlen(start) + 1);

    if (*str == '\0')
        return;

    end = str + strlen(str) - 1;
    while (end >= str && isspace((unsigned char)*end))
        *end-- = '\0';
}
