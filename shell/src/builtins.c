#include "shell.h"

void builtin_hop(char **args, int count) {
    char cwd[PATH_MAX];
    if (getcwd(cwd, sizeof(cwd)) == NULL) {
        perror("getcwd");
        return;
    }
    
    if (count == 1) {
        // No arguments, go to home
        strcpy(PREV, cwd);
        if (chdir(HOME) != 0) {
            perror("hop");
        }
        return;
    }
    
    for (int i = 1; i < count; i++) {
        char *path = args[i];
        
        if (strcmp(path, "~") == 0) {
            strcpy(PREV, cwd);
            if (chdir(HOME) != 0) {
                printf("No such directory!\n");
            }
        } else if (strcmp(path, ".") == 0) {
            // Do nothing - stay in current directory
        } else if (strcmp(path, "..") == 0) {
            strcpy(PREV, cwd);
            if (chdir("..") != 0) {
                printf("No such directory!\n");
            }
        } else if (strcmp(path, "-") == 0) {
            char tmp[PATH_MAX];
            strcpy(tmp, cwd);
            if (chdir(PREV) != 0) {
                printf("No such directory!\n");
            } else {
                strcpy(PREV, tmp);
            }
        } else {
            strcpy(PREV, cwd);
            if (chdir(path) != 0) {
                printf("No such directory!\n");
            }
        }
        
        // Update current working directory for next iteration
        if (getcwd(cwd, sizeof(cwd)) == NULL) {
            perror("getcwd");
            return;
        }
    }
}

void builtin_reveal(char **args, int count) {
    int show_all = 0;
    int line_by_line = 0;
    char *target = NULL;
    
    // Parse flags and target
    for (int i = 1; i < count; i++) {
        if (args[i][0] == '-') {
            for (int j = 1; args[i][j]; j++) {
                if (args[i][j] == 'a') show_all = 1;
                if (args[i][j] == 'l') line_by_line = 1;
            }
        } else {
            target = args[i];
        }
    }
    
    char dir[PATH_MAX];
    if (!target) {
        if (getcwd(dir, sizeof(dir)) == NULL) {
            perror("getcwd");
            return;
        }
    } else if (strcmp(target, "~") == 0) {
        strcpy(dir, HOME);
    } else if (strcmp(target, ".") == 0) {
        if (getcwd(dir, sizeof(dir)) == NULL) {
            perror("getcwd");
            return;
        }
    } else if (strcmp(target, "..") == 0) {
        if (getcwd(dir, sizeof(dir)) == NULL) {
            perror("getcwd");
            return;
        }
        strcat(dir, "/..");
    } else if (strcmp(target, "-") == 0) {
        strcpy(dir, PREV);
    } else {
        strcpy(dir, target);
    }
    
    DIR *d = opendir(dir);
    if (!d) {
        printf("No such directory!\n");
        return;
    }
    
    // Collect entries for sorting
    char **entries = malloc(1000 * sizeof(char *));
    int entry_count = 0;
    
    struct dirent *entry;
    while ((entry = readdir(d)) != NULL && entry_count < 1000) {
        if (!show_all && entry->d_name[0] == '.') continue;
        entries[entry_count] = strdup(entry->d_name);
        entry_count++;
    }
    closedir(d);
    
    // Sort lexicographically
    for (int i = 0; i < entry_count - 1; i++) {
        for (int j = i + 1; j < entry_count; j++) {
            if (strcmp(entries[i], entries[j]) > 0) {
                char *temp = entries[i];
                entries[i] = entries[j];
                entries[j] = temp;
            }
        }
    }
    
    // Print entries
    for (int i = 0; i < entry_count; i++) {
        if (line_by_line) {
            printf("%s\n", entries[i]);
        } else {
            printf("%s", entries[i]);
            if (i < entry_count - 1) printf(" ");
        }
        free(entries[i]);
    }
    if (!line_by_line && entry_count > 0) printf("\n");
    
    free(entries);
}

void builtin_log(char **args, int count) {
    if (count == 1) {
        print_log();
    } else if (strcmp(args[1], "purge") == 0) {
        clear_log();
    } else if (strcmp(args[1], "execute") == 0 && count == 3) {
        int index = atoi(args[2]);
        execute_from_log(index);
    }
}

void builtin_activities(void) {
    update_jobs();
    
    // Sort jobs by command name
    Job temp_jobs[MAX_JOBS];
    memcpy(temp_jobs, jobs, sizeof(jobs));
    
    // Simple bubble sort
    for (int i = 0; i < job_count - 1; i++) {
        for (int j = 0; j < job_count - 1 - i; j++) {
            if (strcmp(temp_jobs[j].command, temp_jobs[j + 1].command) > 0) {
                Job temp = temp_jobs[j];
                temp_jobs[j] = temp_jobs[j + 1];
                temp_jobs[j + 1] = temp;
            }
        }
    }
    
    for (int i = 0; i < job_count; i++) {
        printf("[%d] : %s - %s\n", temp_jobs[i].pid, temp_jobs[i].command, temp_jobs[i].state);
    }
}

void builtin_ping(char **args, int count) {
    if (count != 3) return;
    
    pid_t pid = atoi(args[1]);
    int signal_no = atoi(args[2]);
    int actual_signal = signal_no % 32;
    
    // Check if process exists
    if (kill(pid, 0) == -1) {
        if (errno == ESRCH) {
            printf("No such process found\n");
            return;
        } else if (errno == EPERM) {
            printf("Process %d exists but permission denied\n", pid);
            return;
        } else {
            perror("kill");
            return;
        }
    }
    
    // Send the signal
    if (kill(pid, actual_signal) == -1) {
        perror("kill");
    } else {
        printf("Sent signal %d to process with pid %d\n", actual_signal, pid);
    }
}

void builtin_fg(char **args, int count) {
    Job *job = NULL;
    
    if (count == 1) {
        // No job ID specified, use most recent
        if (job_count > 0) {
            job = &jobs[job_count - 1];
        }
    } else {
        int job_id = atoi(args[1]);
        job = find_job(job_id);
    }
    
    if (!job) {
        printf("No such job\n");
        return;
    }
    
    fg_pid = job->pid;
    
    // Give terminal control to the job only if we have terminal control
    if (isatty(STDIN_FILENO)) {
        if (tcsetpgrp(STDIN_FILENO, job->pid) == -1) {
            // Only print error if it's not expected
            if (errno != EPERM && errno != ENOTTY) {
                perror("tcsetpgrp");
            }
        }
    }
    
    // If job is stopped, continue it
    if (strcmp(job->state, "Stopped") == 0) {
        if (kill(-job->pid, SIGCONT) == -1) {
            perror("kill");
        }
    }
    
    printf("%s\n", job->command);
    
    // Wait for the job
    int status;
    pid_t result = waitpid(job->pid, &status, WUNTRACED);
    
    if (result > 0) {
        if (WIFEXITED(status) || WIFSIGNALED(status)) {
            remove_job(job->pid);
        } else if (WIFSTOPPED(status)) {
            strcpy(job->state, "Stopped");
        }
    }
    
    // Return terminal control to shell only if we have terminal control
    if (isatty(STDIN_FILENO)) {
        if (tcsetpgrp(STDIN_FILENO, getpgrp()) == -1) {
            // Only print error if it's not expected
            if (errno != EPERM && errno != ENOTTY) {
                perror("tcsetpgrp");
            }
        }
    }
    fg_pid = -1;
}

void builtin_bg(char **args, int count) {
    Job *job = NULL;
    
    if (count == 1) {
        // No job ID specified, use most recent
        if (job_count > 0) {
            job = &jobs[job_count - 1];
        }
    } else {
        int job_id = atoi(args[1]);
        job = find_job(job_id);
    }
    
    if (!job) {
        printf("No such job\n");
        return;
    }
    
    if (strcmp(job->state, "Running") == 0) {
        printf("Job already running\n");
        return;
    }
    
    // Continue the stopped job
    if (kill(-job->pid, SIGCONT) == -1) {
        perror("kill");
        return;
    }
    
    strcpy(job->state, "Running");
    printf("[%d] %s &\n", job->job_id, job->command);
}