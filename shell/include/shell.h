#ifndef SHELL_H
#define SHELL_H

#define _POSIX_C_SOURCE 200809L
#define _XOPEN_SOURCE 700

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pwd.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <errno.h>
#include <signal.h>
#include <termios.h>

#define MAX_JOBS 100
#define MAX_LOG_SIZE 15
#define SHELL_MAX_INPUT 4096

#ifndef HOST_NAME_MAX
#define HOST_NAME_MAX 256
#endif

// Job structure
typedef struct {
    int job_id;
    pid_t pid;
    char command[256];
    char state[16]; // "Running" / "Stopped"
} Job;

// Parsed command structure for redirection handling
typedef struct {
    char **args; // Command arguments (NULL-terminated)
    char *input_file; // Input redirection file
    char *output_file; // Output redirection file
    int append_output; // 1 for >>, 0 for >
} parsed_command_t;

// Global variables
extern char HOME[PATH_MAX];
extern char PREV[PATH_MAX];
extern Job jobs[MAX_JOBS];
extern int job_count;
extern pid_t fg_pid;
extern char log_history[MAX_LOG_SIZE][SHELL_MAX_INPUT];
extern int log_count;
extern int log_start;
extern int hop_count;
extern volatile sig_atomic_t signal_received;

// Function declarations
void init_prompt(void);
void print_prompt(void);
char **tokenize_input(char *line, int *count);
int validate_syntax(char **tokens, int count);
int parse_and_execute(char **tokens, int count);
void execute_cmd_group(char **tokens, int start, int end, int background);

// Utility functions
int is_builtin(char *cmd);
int execute_builtin_with_redirections(parsed_command_t *cmd);

// Builtin commands
void builtin_hop(char **args, int count);
void builtin_reveal(char **args, int count);
void builtin_log(char **args, int count);
void builtin_activities(void);
void builtin_ping(char **args, int count);
void builtin_fg(char **args, int count);
void builtin_bg(char **args, int count);

// Command parsing and redirection
parsed_command_t parse_command_with_redirections(char **tokens, int start, int end);
int setup_redirections(parsed_command_t *cmd);

// Execution functions - original versions (for backward compatibility)
void execute_simple_command(char **tokens, int count);
void handle_input_redirection(char *filename);
void handle_output_redirection(char *filename, int append);
void execute_pipeline(char ***commands, int n);
void execute_pipeline_background(char ***commands, int n);
void sequential_execution(char **commands, int count);
void background_execution(char **tokens, int count);

// New execution functions with proper redirection support
void execute_simple_foreground_new(parsed_command_t *cmd);
void execute_simple_background_new(parsed_command_t *cmd);
void execute_pipeline_new(parsed_command_t *commands, int n);
void execute_pipeline_background_new(parsed_command_t *commands, int n);

// Job management
void add_job(pid_t pid, const char *cmd, const char *state);
void remove_job(pid_t pid);
Job* find_job(int job_id);
void update_jobs(void);

// Signal handling
void setup_signal_handlers(void);
void sigint_handler(int sig);
void sigtstp_handler(int sig);
void handle_eof(void);

// Command history/log
void add_to_log(const char *command);
void print_log(void);
void clear_log(void);
void execute_from_log(int index);
void load_log_from_file(void);
void save_log_to_file(void);

#endif