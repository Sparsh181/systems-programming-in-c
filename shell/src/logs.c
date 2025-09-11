#include "shell.h"

static void get_log_file_path(char *log_file, size_t size) {
    // Copy HOME safely
    strncpy(log_file, HOME, size - 1);
    log_file[size - 1] = '\0';

    // Append "/.shell_history" safely
    strncat(log_file, "/.shell_history", size - strlen(log_file) - 1);
}

void load_log_from_file(void) {
    char log_file[PATH_MAX];
    get_log_file_path(log_file, sizeof(log_file));

    FILE *file = fopen(log_file, "r");
    if (!file) return; // No existing log file

    char line[SHELL_MAX_INPUT];
    log_count = 0;
    log_start = 0;

    while (fgets(line, sizeof(line), file) && log_count < MAX_LOG_SIZE) {
        // Remove newline
        line[strcspn(line, "\n")] = 0;

        strncpy(log_history[log_count], line, SHELL_MAX_INPUT - 1);
        log_history[log_count][SHELL_MAX_INPUT - 1] = '\0';
        log_count++;
    }

    fclose(file);
}

void save_log_to_file(void) {
    char log_file[PATH_MAX];
    get_log_file_path(log_file, sizeof(log_file));

    FILE *file = fopen(log_file, "w");
    if (!file) {
        perror("Failed to save log");
        return;
    }

    for (int i = 0; i < log_count; i++) {
        int idx = (log_start + i) % MAX_LOG_SIZE;
        fprintf(file, "%s\n", log_history[idx]);
    }

    fclose(file);
}

void add_to_log(const char *command) {
    // Don't add if identical to previous command
    if (log_count > 0) {
        int prev_idx = (log_start + log_count - 1) % MAX_LOG_SIZE;
        if (strcmp(log_history[prev_idx], command) == 0) {
            return;
        }
    }

    if (log_count < MAX_LOG_SIZE) {
        strncpy(log_history[log_count], command, SHELL_MAX_INPUT - 1);
        log_history[log_count][SHELL_MAX_INPUT - 1] = '\0';
        log_count++;
    } else {
        strncpy(log_history[log_start], command, SHELL_MAX_INPUT - 1);
        log_history[log_start][SHELL_MAX_INPUT - 1] = '\0';
        log_start = (log_start + 1) % MAX_LOG_SIZE;
    }

    save_log_to_file(); // Persist after each addition
}

void print_log(void) {
    for (int i = 0; i < log_count; i++) {
        int idx = (log_start + i) % MAX_LOG_SIZE;
        printf("%s\n", log_history[idx]);
    }
}

void clear_log(void) {
    log_count = 0;
    log_start = 0;
    save_log_to_file(); // Clear the file too
}

void execute_from_log(int index) {
    if (index < 1 || index > log_count) {
        return;
    }

    // Index is 1-based, newest to oldest
    int actual_idx = (log_start + log_count - index) % MAX_LOG_SIZE;
    char *command = log_history[actual_idx];

    // Parse and execute the command (don't add to log)
    char *line = strdup(command);
    int count;
    char **tokens = tokenize_input(line, &count);

    if (count > 0) {
        if (validate_syntax(tokens, count)) {
            parse_and_execute(tokens, count);
        } else {
            printf("Invalid Syntax!\n");
        }
    }

    // Cleanup
    for (int i = 0; i < count; i++) {
        if (tokens[i]) free(tokens[i]);
    }
    free(tokens);
    free(line);
}
