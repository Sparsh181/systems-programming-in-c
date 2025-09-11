#include "shell.h"

void setup_signal_handlers(void) {
    struct sigaction sa_int, sa_tstp;
    
    // Set up SIGINT handler (Ctrl-C)
    sa_int.sa_handler = sigint_handler;
    sigemptyset(&sa_int.sa_mask);
    sa_int.sa_flags = SA_RESTART;
    if (sigaction(SIGINT, &sa_int, NULL) == -1) {
        perror("sigaction SIGINT");
        exit(1);
    }
    
    // Set up SIGTSTP handler (Ctrl-Z)
    sa_tstp.sa_handler = sigtstp_handler;
    sigemptyset(&sa_tstp.sa_mask);
    sa_tstp.sa_flags = SA_RESTART;
    if (sigaction(SIGTSTP, &sa_tstp, NULL) == -1) {
        perror("sigaction SIGTSTP");
        exit(1);
    }
    
    // Ignore SIGTTOU to allow tcsetpgrp calls
    signal(SIGTTOU, SIG_IGN);
    signal(SIGCHLD, SIG_DFL);
}

void sigint_handler(int sig) {
    (void)sig;
    if (fg_pid > 0) {
        kill(-fg_pid, SIGINT);
    }
}

void sigtstp_handler(int sig) {
    (void)sig;
    if (fg_pid > 0) {
        if (kill(-fg_pid, SIGTSTP) == 0) {
            // Check if process is already in job list
            int found = 0;
            for (int i = 0; i < job_count; i++) {
                if (jobs[i].pid == fg_pid) {
                    strcpy(jobs[i].state, "Stopped");
                    printf("\n[%d] Stopped %s\n", jobs[i].job_id, jobs[i].command);
                    found = 1;
                    break;
                }
            }
            // If not in job list, add it
            if (!found) {
                char cmd_name[256];
                snprintf(cmd_name, sizeof(cmd_name), "pid_%d", fg_pid);
                add_job(fg_pid, cmd_name, "Stopped");
                printf("\n[%d] Stopped %s\n", job_count, cmd_name);
            }
        }
        fg_pid = -1;
    }
}

void handle_eof(void) {
    printf("\nlogout\n");
    // Q111: Send SIGKILL to all background jobs
    for (int i = 0; i < job_count; i++) {
        if (kill(jobs[i].pid, SIGKILL) == -1 && errno != ESRCH) {
            // Process might already be dead
        }
    }
    save_log_to_file(); // Save log before exit
    exit(0);
}