#ifndef MSH_H
#define MSH_H

#include <sys/types.h>     // pid_t
#include <sys/wait.h>      // waitpid, WIF*, WEXITSTATUS
#include <signal.h>        // signal, kill
#include <unistd.h>        // fork, execvp, getpid, readlink, chdir, setpgid, dup2
#include <fcntl.h>         // open, O_*
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

// -------- Job states ----------
#define RUNNING   'R'
#define STOPPED   'S'

// -------- Limits -------------
#define MAX_ARGS     64
#define MAX_CMDS     16
#define MAX_CMDLINE  256

// -------- Job node -----------
typedef struct job {
    pid_t pgid;                // process group id for the job (== leader pid)
    pid_t pid_leader;          // leader pid (same as pgid)
    char  command[128];        // full command line
    char  state;               // RUNNING / STOPPED
    struct job *next;
} t_job;

// -------- Globals ------------
extern char  prompt[64];
extern char  shell_path[128];
extern pid_t shell_pid;
extern int   last_status;           // raw wait status
extern pid_t fg_pgid;               // foreground job's process group id, -1 if none
extern t_job *job_list_head;
extern char  current_cmdline[128];  // FG command line for SIGTSTP

// -------- Core shell ----------
void init(void);
void shellPrompt(void);
void handleUserCommand(void);
int  checkBuiltInCommands(char **args);

// Execution (single / pipeline)
void executeCommand(char **args, int background, const char *cmdline);
void executePipeline(char *stages[], int nstages, int background, const char *cmdline);

// Built-ins
void changeDirectory(char **args);
void handleEcho(char **args);

// -------- Jobs control --------
void   insertJob(pid_t pgid, pid_t leader, const char *cmd, char state);
void   delJob(pid_t pgid);
t_job* getJobByIndex(int index);
t_job* getJobByPGID(pid_t pgid);
void   printJobs(void);
void   fgCommand(char **args);
void   bgCommand(char **args);

// -------- Signals ------------
void signalHandler(int sig);

// -------- Helpers ------------
char *trim(char *s);
int   parse_simple(char *s, char *argv[], char **infile, char **outfile, int *append);

// -------- Cleanup ------------
void destroyCommand(void);

#endif
