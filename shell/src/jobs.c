#include "shell.h"

void add_job(pid_t pid, const char *cmd, const char *state) {
    if (job_count < MAX_JOBS) {
        jobs[job_count].job_id = job_count + 1;
        jobs[job_count].pid = pid;
        strncpy(jobs[job_count].command, cmd, sizeof(jobs[job_count].command) - 1);
        jobs[job_count].command[sizeof(jobs[job_count].command) - 1] = '\0';
        strncpy(jobs[job_count].state, state, sizeof(jobs[job_count].state) - 1);
        jobs[job_count].state[sizeof(jobs[job_count].state) - 1] = '\0';
        job_count++;
    }
}

void remove_job(pid_t pid) {
    for (int i = 0; i < job_count; i++) {
        if (jobs[i].pid == pid) {
            // Shift remaining jobs down
            for (int j = i; j < job_count - 1; j++) {
                jobs[j] = jobs[j + 1];
                jobs[j].job_id = j + 1; // Reassign job numbers
            }
            job_count--;
            break;
        }
    }
}

Job* find_job(int job_id) {
    for (int i = 0; i < job_count; i++) {
        if (jobs[i].job_id == job_id) {
            return &jobs[i];
        }
    }
    return NULL;
}

void update_jobs(void) {
    for (int i = 0; i < job_count; i++) {
        int status;
        pid_t result = waitpid(jobs[i].pid, &status, WNOHANG | WUNTRACED | WCONTINUED);
        
        if (result > 0) {
            if (WIFEXITED(status)) {
                printf("%s with pid %d exited normally\n", jobs[i].command, jobs[i].pid);
                remove_job(jobs[i].pid);
                i--; // Adjust index after removal
            } else if (WIFSIGNALED(status)) {
                printf("%s with pid %d exited abnormally\n", jobs[i].command, jobs[i].pid);
                remove_job(jobs[i].pid);
                i--; // Adjust index after removal
            } else if (WIFSTOPPED(status)) {
                strcpy(jobs[i].state, "Stopped");
            } else if (WIFCONTINUED(status)) {
                strcpy(jobs[i].state, "Running");
            }
        }
    }
}

int cmpfunc(const void *a, const void *b) {
    Job *jobA = (Job *)a;
    Job *jobB = (Job *)b;
    return strcmp(jobA->command, jobB->command);
}