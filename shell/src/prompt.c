#include "shell.h"

void init_prompt() {
    if (getcwd(HOME, sizeof(HOME)) == NULL) {
        perror("getcwd");
        exit(1);
    }
    strcpy(PREV, HOME);
}

void print_prompt() {
    char cwd[PATH_MAX];
    if (getcwd(cwd, sizeof(cwd)) == NULL) {
        perror("getcwd");
        return;
    }
    
    struct passwd *pw = getpwuid(getuid());
    if (pw == NULL) {
        perror("getpwuid");
        return;
    }
    char *user = pw->pw_name;
    
    char hostname[HOST_NAME_MAX + 1];
    if (gethostname(hostname, sizeof(hostname)) != 0) {
        perror("gethostname");
        strcpy(hostname, "unknown");
    }
    
    char display[PATH_MAX];
    size_t home_len = strlen(HOME);
    
    // Q13/Q51: Proper home directory replacement
    if (strncmp(cwd, HOME, home_len) == 0) {
        if (cwd[home_len] == '\0') {
            strcpy(display, "~");
        } else if (cwd[home_len] == '/') {
            snprintf(display, sizeof(display), "~%s", cwd + home_len);
        } else {
            strcpy(display, cwd);
        }
    } else {
        strcpy(display, cwd);
    }
    
    printf("<%s@%s:%s> ", user, hostname, display);
    fflush(stdout);
}