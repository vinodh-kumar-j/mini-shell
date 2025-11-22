/* ============================================================================
 *  Mini Shell (msh) - Emertxe Linux Internals Project
 *  ---------------------------------------------------
 *  Author   : Vinodh Kumar J
 *  Purpose  : Implement a minimal Unix shell supporting
 *              - Custom prompt (PS1)
 *              - Command execution & pipes
 *              - Redirection (<, >, >>)
 *              - Built-in commands (cd, pwd, echo, exit)
 *              - Background jobs (&), fg/bg/jobs
 *              - Signal handling (Ctrl+C, Ctrl+Z)
 *              - Special vars ($?, $$, $SHELL)
 * ============================================================================ */

#include "msh.h"

// ============================= GLOBALS ======================================
char prompt[64] = "msh$ ";
char shell_path[128];
pid_t shell_pid;
int last_status;
pid_t fg_pgid = -1;
t_job *job_list_head = NULL;
char current_cmdline[128] = "";

// ========================== FUNCTION DECLARATIONS ============================
static int parseJobIdArg(char *arg, int *is_pid, int *val);
static int isBuiltin(char **argv);
static int runBuiltinWithRedir(char **argv, char *infile, char *outfile, int append);

// ============================== INITIALIZATION ===============================
void init(void)
{
    shell_pid = getpid();
    ssize_t n = readlink("/proc/self/exe", shell_path, sizeof(shell_path) - 1);
    shell_path[n > 0 ? n : 0] = '\0';

    // Ignore job-control signals so shell isn't stopped
    signal(SIGTTOU, SIG_IGN);
    signal(SIGTTIN, SIG_IGN);
    signal(SIGTSTP, SIG_IGN);
    signal(SIGINT,  SIG_IGN);
    signal(SIGCHLD, signalHandler);

    job_list_head = NULL;
    last_status = 0;
}

void shellPrompt(void)
{
    printf("%s", prompt);
    fflush(stdout);
}

// ============================== UTILITY HELPERS ==============================
static inline int is_space(int c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

char *trim(char *s)
{
    if (!s)
        return s;
    while (is_space(*s))
        s++;
    size_t L = strlen(s);
    while (L > 0 && is_space(s[L - 1]))
        s[--L] = '\0';
    return s;
}

// Parse single command with redirection support
int parse_simple(char *s, char *argv[], char **infile, char **outfile, int *append)
{
    *infile = *outfile = NULL;
    *append = 0;
    int argc = 0;
    for (char *tok = strtok(s, " \t"); tok && argc < MAX_ARGS - 1; tok = strtok(NULL, " \t"))
    {
        if (strcmp(tok, "<") == 0)
            *infile = strtok(NULL, " \t");
        else if (strcmp(tok, ">") == 0)
        {
            *outfile = strtok(NULL, " \t");
            *append = 0;
        }
        else if (strcmp(tok, ">>") == 0)
        {
            *outfile = strtok(NULL, " \t");
            *append = 1;
        }
        else
            argv[argc++] = tok;
    }
    argv[argc] = NULL;
    return argc;
}

// ============================== MAIN COMMAND LOOP ============================
void handleUserCommand(void)
{
    char *input = NULL;
    size_t len = 0;
    if (getline(&input, &len, stdin) == -1)
    {
        free(input);
        return;
    }
    input[strcspn(input, "\n")] = '\0';

    if (input[0] == '\0')
    {
        free(input);
        return;
    }

    // ---- Handle PS1 ----
    if (strncmp(input, "PS1=", 4) == 0)
    {
        if (input[4] == ' ' || input[4] == '\0')
            printf("msh: command not found: PS1\n");
        else
        {
            strncpy(prompt, input + 4, sizeof(prompt) - 2);
            prompt[sizeof(prompt) - 2] = '\0';
            strcat(prompt, " ");
        }
        free(input);
        return;
    }

    // ---- Check for background (&) ----
    int background = 0;
    char *p = input + strlen(input) - 1;
    while (p >= input && is_space(*p))
        *p-- = '\0';
    if (p >= input && *p == '&')
    {
        background = 1;
        *p = '\0';
    }

    // ---- Split by pipe ----
    char *stages[MAX_CMDS];
    int nstages = 0;
    for (char *s = input; s && *s && nstages < MAX_CMDS;)
    {
        char *bar = strchr(s, '|');
        if (bar)
        {
            *bar = '\0';
            stages[nstages++] = trim(s);
            s = bar + 1;
        }
        else
        {
            stages[nstages++] = trim(s);
            break;
        }
    }

    if (nstages == 1)
    {
        // --- Parse redirection FIRST for single commands ---
        char buf[MAX_CMDLINE];
        strncpy(buf, stages[0], sizeof(buf) - 1);
        buf[sizeof(buf) - 1] = '\0';

        char *argv[MAX_ARGS], *infile = NULL, *outfile = NULL;
        int append = 0;
        parse_simple(buf, argv, &infile, &outfile, &append);
        if (!argv[0]) { free(input); return; }

        // If builtin, run it with temporary redirection
        if (isBuiltin(argv))
        {
            runBuiltinWithRedir(argv, infile, outfile, append);
        }
        else
        {
            // External command: execute; it will re-parse cmdline too (harmless)
            executeCommand(NULL, background, stages[0]);
        }
    }
    else
    {
        // Multi-stage pipeline (redirection handled in executePipeline)
        executePipeline(stages, nstages, background, input);
    }

    free(input);
}

// ============================= BUILT-IN COMMANDS ============================
int checkBuiltInCommands(char **args)
{
    if (strcmp(args[0], "exit") == 0)
    {
        printf("Exiting minishell...\n");
        destroyCommand();
        exit(0);
    }
    else if (strcmp(args[0], "cd") == 0)
    {
        changeDirectory(args);
        return 1;
    }
    else if (strcmp(args[0], "pwd") == 0)
    {
        char cwd[512];
        if (getcwd(cwd, sizeof(cwd)))
            printf("%s\n", cwd);
        else
            perror("msh");
        return 1;
    }
    else if (strcmp(args[0], "echo") == 0)
    {
        handleEcho(args);
        return 1;
    }
    else if (strcmp(args[0], "jobs") == 0)
    {
        printJobs();
        return 1;
    }
    else if (strcmp(args[0], "fg") == 0)
    {
        fgCommand(args);
        return 1;
    }
    else if (strcmp(args[0], "bg") == 0)
    {
        bgCommand(args);
        return 1;
    }
    return 0;
}

static int isBuiltin(char **argv)
{
    if (!argv || !argv[0]) return 0;
    return (!strcmp(argv[0], "cd") ||
            !strcmp(argv[0], "pwd") ||
            !strcmp(argv[0], "echo") ||
            !strcmp(argv[0], "exit") ||
            !strcmp(argv[0], "jobs") ||
            !strcmp(argv[0], "fg") ||
            !strcmp(argv[0], "bg"));
}

// Run builtin while honoring <, >, >> redirections
static int runBuiltinWithRedir(char **argv, char *infile, char *outfile, int append)
{
    int saved_stdin = -1, saved_stdout = -1;
    int fd_in = -1, fd_out = -1;

    if (infile)
    {
        fd_in = open(infile, O_RDONLY);
        if (fd_in < 0) { perror("<"); return -1; }
        saved_stdin = dup(STDIN_FILENO);
        dup2(fd_in, STDIN_FILENO);
        close(fd_in);
    }
    if (outfile)
    {
        int flags = O_CREAT | O_WRONLY | (append ? O_APPEND : O_TRUNC);
        fd_out = open(outfile, flags, 0644);
        if (fd_out < 0) {
            perror(">");
            if (saved_stdin != -1) { dup2(saved_stdin, STDIN_FILENO); close(saved_stdin); }
            return -1;
        }
        saved_stdout = dup(STDOUT_FILENO);
        dup2(fd_out, STDOUT_FILENO);
        close(fd_out);
    }

    // Execute builtin (checkBuiltInCommands both detects and runs)
    (void)checkBuiltInCommands(argv);

    // Restore stdio
    if (saved_stdin != -1)  { dup2(saved_stdin, STDIN_FILENO);  close(saved_stdin); }
    if (saved_stdout != -1) { dup2(saved_stdout, STDOUT_FILENO); close(saved_stdout); }

    return 0;
}

void changeDirectory(char **args)
{
    if (!args[1])
        fprintf(stderr, "msh: expected argument to \"cd\"\n");
    else if (chdir(args[1]) != 0)
        perror("msh");
}

void handleEcho(char **args)
{
    for (int i = 1; args[i]; ++i)
    {
        if (strcmp(args[i], "$$") == 0)
            printf("%d ", shell_pid);
        else if (strcmp(args[i], "$?") == 0)
            printf("%d ", WEXITSTATUS(last_status));
        else if (strcmp(args[i], "$SHELL") == 0)
            printf("%s ", shell_path);
        else
            printf("%s ", args[i]);
    }
    printf("\n");
}

// ========================== COMMAND EXECUTION ===============================
void executeCommand(char **args_unused, int background, const char *cmdline)
{
    // --- Parse the command line for redirection and arguments ---
    char buf[MAX_CMDLINE];
    strncpy(buf, cmdline, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    char *argv[MAX_ARGS], *infile = NULL, *outfile = NULL;
    int append = 0;
    parse_simple(buf, argv, &infile, &outfile, &append);

    if (!argv[0]) return;

    pid_t pid = fork();
    if (pid == 0)
    {
        setpgid(0, 0);

        // Restore default signal handling
        signal(SIGINT,  SIG_DFL);
        signal(SIGTSTP, SIG_DFL);
        signal(SIGTTIN, SIG_DFL);
        signal(SIGTTOU, SIG_DFL);
        signal(SIGCHLD, SIG_DFL);

        // --- Apply input redirection ---
        if (infile)
        {
            int fd = open(infile, O_RDONLY);
            if (fd < 0) { perror("<"); _exit(127); }
            dup2(fd, STDIN_FILENO);
            close(fd);
        }

        // --- Apply output redirection ---
        if (outfile)
        {
            int flags = O_CREAT | O_WRONLY | (append ? O_APPEND : O_TRUNC);
            int fd = open(outfile, flags, 0644);
            if (fd < 0) { perror(">"); _exit(127); }
            dup2(fd, STDOUT_FILENO);
            close(fd);
        }

        execvp(argv[0], argv);
        printf("msh: command not found: %s\n", argv[0]);
        _exit(127);
    }
    else if (pid > 0)
    {
        setpgid(pid, pid);
        if (background)
        {
            printf("[1] %d\n", pid);
            insertJob(pid, pid, cmdline, RUNNING);
        }
        else
        {
            fg_pgid = pid;
            strncpy(current_cmdline, cmdline, sizeof(current_cmdline) - 1);

            // Give terminal control to job
            tcsetpgrp(STDIN_FILENO, fg_pgid);

            // Wait for exit or stop
            waitpid(-fg_pgid, &last_status, WUNTRACED);

            // Reclaim terminal
            tcsetpgrp(STDIN_FILENO, getpgrp());

            if (WIFSTOPPED(last_status))
            {
                insertJob(fg_pgid, fg_pgid, cmdline, STOPPED);
                printf("\n[1]+  Stopped\t%s\n", cmdline);
            }

            fg_pgid = -1;
            current_cmdline[0] = '\0';
        }
    }
    else
        perror("fork");
}

// =============================== JOB CONTROL ================================
void insertJob(pid_t pgid, pid_t leader, const char *cmd, char state)
{
    t_job *node = malloc(sizeof(t_job));
    node->pgid = pgid;
    node->pid_leader = leader;
    strncpy(node->command, cmd, sizeof(node->command) - 1);
    node->command[sizeof(node->command) - 1] = '\0';
    node->state = state;
    node->next = job_list_head;
    job_list_head = node;
}

void delJob(pid_t pgid)
{
    t_job *c = job_list_head, *p = NULL;
    while (c)
    {
        if (c->pgid == pgid)
        {
            if (p)
                p->next = c->next;
            else
                job_list_head = c->next;
            free(c);
            return;
        }
        p = c;
        c = c->next;
    }
}

t_job *getJobByIndex(int index)
{
    t_job *t = job_list_head;
    int i = 1;
    while (t && i < index)
    {
        t = t->next;
        i++;
    }
    return t;
}

void printJobs(void)
{
    if (!job_list_head)
    {
        printf("No background jobs.\n");
        return;
    }
    int idx = 1;
    for (t_job *t = job_list_head; t; t = t->next, ++idx)
    {
        const char *state = (t->state == RUNNING) ? "Running" : (t->state == STOPPED) ? "Stopped"
                                                                                      : "Unknown";
        printf("[%d]+ %-8s %s & (pgid=%d)\n", idx, state, t->command, t->pgid);
    }
}

// =============================== SIGNALS ====================================
void signalHandler(int sig)
{
    if (sig == SIGCHLD)
    {
        int status;
        pid_t pid;
        while ((pid = waitpid(-1, &status, WNOHANG)) > 0)
        {
            delJob(getpgid(pid));
        }
    }
}

// =========================== FG / BG IMPLEMENTATION =========================
static int parseJobIdArg(char *arg, int *is_pid, int *val)
{
    if (!arg)
        return -1;
    if (arg[0] == '%')
    {
        *is_pid = 0;
        *val = atoi(arg + 1);
        return (*val > 0) ? 0 : -1;
    }
    for (int i = 0; arg[i]; ++i)
        if (arg[i] < '0' || arg[i] > '9')
            return -1;
    *is_pid = 1;
    *val = atoi(arg);
    return (*val > 0) ? 0 : -1;
}

void fgCommand(char **args)
{
    if (!args[1])
    {
        fprintf(stderr, "msh: fg: usage: fg %%<jobid>|<pgid>\n");
        return;
    }
    int is_pid = 0, val = 0;
    if (parseJobIdArg(args[1], &is_pid, &val) != 0)
    {
        fprintf(stderr, "msh: fg: invalid id\n");
        return;
    }
    t_job *job = NULL;
    if (!is_pid)
        job = getJobByIndex(val);
    else
        for (t_job *t = job_list_head; t; t = t->next)
            if (t->pgid == val)
                job = t;
    if (!job)
    {
        fprintf(stderr, "msh: fg: no such job\n");
        return;
    }

    fg_pgid = job->pgid;
    strncpy(current_cmdline, job->command, sizeof(current_cmdline) - 1);
    current_cmdline[sizeof(current_cmdline) - 1] = '\0';

    // Give job the terminal
    tcsetpgrp(STDIN_FILENO, fg_pgid);
    kill(-fg_pgid, SIGCONT);
    job->state = RUNNING;
    delJob(fg_pgid);

    waitpid(-fg_pgid, &last_status, WUNTRACED);

    // Reclaim terminal
    tcsetpgrp(STDIN_FILENO, getpgrp());

    if (WIFSTOPPED(last_status))
    {
        insertJob(fg_pgid, fg_pgid, current_cmdline, STOPPED);
        printf("\n[1]+  Stopped\t%s\n", current_cmdline);
    }

    fg_pgid = -1;
    current_cmdline[0] = '\0';
}

void bgCommand(char **args)
{
    if (!args[1])
    {
        fprintf(stderr, "msh: bg: usage: bg %%<jobid>|<pgid>\n");
        return;
    }
    int is_pid = 0, val = 0;
    if (parseJobIdArg(args[1], &is_pid, &val) != 0)
    {
        fprintf(stderr, "msh: bg: invalid id\n");
        return;
    }
    t_job *job = NULL;
    if (!is_pid)
        job = getJobByIndex(val);
    else
        for (t_job *t = job_list_head; t; t = t->next)
            if (t->pgid == val)
                job = t;
    if (!job)
    {
        fprintf(stderr, "msh: bg: no such job\n");
        return;
    }
    kill(-job->pgid, SIGCONT);
    job->state = RUNNING;
    printf("[%s] %d resumed in background\n", is_pid ? "pgid" : "%job", job->pgid);
}

// =============================== CLEANUP ====================================
void destroyCommand(void)
{
    t_job *t = job_list_head;
    while (t)
    {
        t_job *n = t->next;
        free(t);
        t = n;
    }
}

void executePipeline(char *stages[], int nstages, int background, const char *cmdline)
{
    int pipes[MAX_CMDS - 1][2];
    pid_t pids[MAX_CMDS];
    pid_t pgid = -1;

    for (int i = 0; i < nstages - 1; i++)
        if (pipe(pipes[i]) < 0)
        {
            perror("pipe");
            return;
        }

    for (int i = 0; i < nstages; i++)
    {
        char buf[MAX_CMDLINE];
        strncpy(buf, stages[i], sizeof(buf) - 1);
        buf[sizeof(buf) - 1] = '\0';
        char *argv[MAX_ARGS], *infile = NULL, *outfile = NULL;
        int append = 0;
        parse_simple(buf, argv, &infile, &outfile, &append);

        pid_t pid = fork();
        if (pid == 0)
        {
            // --- Child ---
            if (pgid == -1)
                setpgid(0, 0);
            else
                setpgid(0, pgid);

            // Restore default signal behavior
            signal(SIGINT,  SIG_DFL);
            signal(SIGTSTP, SIG_DFL);
            signal(SIGTTIN, SIG_DFL);
            signal(SIGTTOU, SIG_DFL);
            signal(SIGCHLD, SIG_DFL);

            // Set up pipe redirection
            if (i > 0)
                dup2(pipes[i - 1][0], STDIN_FILENO);
            if (i < nstages - 1)
                dup2(pipes[i][1], STDOUT_FILENO);
            for (int k = 0; k < nstages - 1; k++)
            {
                close(pipes[k][0]);
                close(pipes[k][1]);
            }

            // Handle input/output redirection on ends
            if (i == 0 && infile)
            {
                int fd = open(infile, O_RDONLY);
                if (fd < 0)
                {
                    perror("<");
                    _exit(127);
                }
                dup2(fd, STDIN_FILENO);
                close(fd);
            }
            if (i == nstages - 1 && outfile)
            {
                int flags = O_CREAT | O_WRONLY | (append ? O_APPEND : O_TRUNC);
                int fd = open(outfile, flags, 0644);
                if (fd < 0)
                {
                    perror(">");
                    _exit(127);
                }
                dup2(fd, STDOUT_FILENO);
                close(fd);
            }

            execvp(argv[0], argv);
            printf("msh: command not found: %s\n", argv[0]);
            _exit(127);
        }
        else if (pid > 0)
        {
            // --- Parent ---
            if (pgid == -1)
            {
                pgid = pid;
                setpgid(pid, pgid);
            }
            else
                setpgid(pid, pgid);
            pids[i] = pid;
        }
        else
        {
            perror("fork");
            return;
        }
    }

    for (int k = 0; k < nstages - 1; k++)
    {
        close(pipes[k][0]);
        close(pipes[k][1]);
    }

    if (background)
    {
        printf("[1] %d\n", pgid);
        insertJob(pgid, pids[0], cmdline, RUNNING);
    }
    else
    {
        fg_pgid = pgid;
        strncpy(current_cmdline, cmdline, sizeof(current_cmdline) - 1);
        current_cmdline[sizeof(current_cmdline) - 1] = '\0';

        // Give terminal to pipeline
        tcsetpgrp(STDIN_FILENO, fg_pgid);

        // Wait for all processes in group, including stop
        while (waitpid(-fg_pgid, &last_status, WUNTRACED) > 0)
        {
            if (WIFSTOPPED(last_status))
                break;
        }

        // Reclaim terminal
        tcsetpgrp(STDIN_FILENO, getpgrp());

        if (WIFSTOPPED(last_status))
        {
            insertJob(fg_pgid, pids[0], cmdline, STOPPED);
            printf("\n[1]+  Stopped\t%s\n", cmdline);
        }

        fg_pgid = -1;
        current_cmdline[0] = '\0';
    }
}

// =============================== MAIN =======================================
int main(void)
{
    init();
    while (1)
    {
        shellPrompt();
        handleUserCommand();
    }
    destroyCommand();
    return 0;
}
