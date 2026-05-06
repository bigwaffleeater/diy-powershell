#define _GNU_SOURCE

#include "swish_funcs.h"

#include <assert.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include "job_list.h"
#include "string_vector.h"

#define MAX_ARGS 10

int tokenize(char *s, strvec_t *tokens) {
    // TODO Task 0: Tokenize string s
    // Assume each token is separated by a single space (" ")
    // Use the strtok() function to accomplish this
    // Add each token to the 'tokens' parameter (a string vector)
    // Return 0 on success, -1 on error
    
    // Check if pointers are null
    if (s == NULL || tokens == NULL) {
        perror("null pointer");
        return -1;
    }
    
    // Split the string (s) into multiple strings with " " marking what splits them all
    // individual_token points to the first string
    char *individual_token = strtok(s, " ");

    // While loop to iterate through 
    while (individual_token != NULL) {
        // Adds individual_token to tokens, with error checking if strvec_add fails
        if (strvec_add(tokens, individual_token) != 0) {
            strvec_clear(tokens);
            return -1;
        }

        // Finds the next empty space from the original string
        individual_token = strtok(NULL, " ");
    }

    return 0;
}

int run_command(strvec_t *tokens) {
    // TODO Task 2: Execute the specified program (token 0) with the
    // specified command-line arguments
    // THIS FUNCTION SHOULD BE CALLED FROM A CHILD OF THE MAIN SHELL PROCESS
    // Hint: Build a string array from the 'tokens' vector and pass this into execvp()
    // Another Hint: You have a guarantee of the longest possible needed array, so you
    // won't have to use malloc.
    
    // Create a string array for arguments of size MAX_ARGS + 1 (plus one for the NULL sentinel)
    char* args[MAX_ARGS + 1];
    int num_of_args = tokens->length;

    // Variables to store file descriptors if the file is opened for input redirection (<, >, >>)
    int input_fd = -1;
    int output_fd = -1;
    int append_fd = -1;

    // Ensure that the number of arguments does not surpass MAX_ARGS
    if (num_of_args > MAX_ARGS) {
        num_of_args = MAX_ARGS;
    }

    // TODO Task 3: Extend this function to perform output redirection before exec()'ing
    // Check for '<' (redirect input), '>' (redirect output), '>>' (redirect and append output)
    // entries inside of 'tokens' (the strvec_find() function will do this for you)
    // Open the necessary file for reading (<), writing (>), or appending (>>)
    // Use dup2() to redirect stdin (<), stdout (> or >>)
    // DO NOT pass redirection operators and file names to exec()'d program
    // E.g., "ls -l > out.txt" should be exec()'d with strings "ls", "-l", NULL

    // Index for args array
    int arg_index = 0;
    for (int i = 0; i < num_of_args; i++) {
        // Grab token at current index i
        char* token = strvec_get(tokens, i);
        // Check if the current token is the input char
        if (strcmp(token, "<") == 0) {
            // Get the file descriptor from the input file
            char* input_file = strvec_get(tokens, i + 1);
            if (input_file == NULL) {
                perror("strvec_get");
                return -1;
            }
            // Open for reading since input, with error handling
            input_fd = open(input_file, O_RDONLY); 
            if (input_fd < 0) {
                perror("Failed to open input file");
                return -1;
            }
            // Iterate by 2 arguments because of the input char and file argument
            i++;
            
        // Check if the current token is the output char
        } else if (strcmp(token, ">") == 0) {
            // Get file descriptor for the output file
            char* output_file = strvec_get(tokens, i + 1);
            if (output_file == NULL) {
                perror("strvec_get");
                return -1;
            }
            // Open for writing since output 
            output_fd = open(output_file, O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (output_fd < 0) {
                perror("Failed to open output file");
                return -1;
            }
            // Iterate by 2 arguments because of the output char and file argument
            i++;

        // Check if the current token is the append char
        } else if (strcmp(token, ">>") == 0) {
            // Get file descriptor of append file
            char* append_file = strvec_get(tokens, i + 1);
            if (append_file == NULL) {
                perror("strvec_get");
                return -1;
            }
            // Open file for appending
            append_fd = open(append_file, O_WRONLY | O_CREAT | O_APPEND, 0644);
            if (append_fd < 0) {
                perror("Failed to open append file");
                return -1;
            }
            // Iterate by 2 arguments because of the append char and file argument
            i++;
        } else {
            // Store the token into the args array, and increment by 1
            args[arg_index++] = token;
        }
    }

    // Ensure that the final entry + 1 is the NULL sentinel
    args[arg_index] = NULL;

    // Redirect for file input using dup2()
    if (input_fd != -1) {
        if (dup2(input_fd, STDIN_FILENO) < 0) {
            perror("dup2");
            close(input_fd);
            return -1;
        }
        close(input_fd);
    }
    
    // Redirect for file output using dup2()
    if (output_fd != -1) {
        if (dup2(output_fd, STDOUT_FILENO) < 0) {
            perror("dup2");
            close(output_fd);
            return -1;
        }
        close(output_fd);
    }

    // Redirect for appending to files using dup2()
    if (append_fd != -1) {
        if (dup2(append_fd, STDOUT_FILENO) < 0) {
            perror("dup2");
            close(append_fd);
            return -1;
        }
        close(append_fd);
    }

    // TODO Task 4: You need to do two items of setup before exec()'ing
    // 1. Restore the signal handlers for SIGTTOU and SIGTTIN to their defaults.
    // The code in main() within swish.c sets these handlers to the SIG_IGN value.
    // Adapt this code to use sigaction() to set the handlers to the SIG_DFL value.
    // 2. Change the process group of this process (a child of the main shell).
    // Call getpid() to get its process ID then call setpgid() and use this process
    // ID as the value for the new process group ID

    // Create a new sigaction
    struct sigaction sa;
    sa.sa_handler = SIG_DFL;
    // Empty the set to ensure nothing is in there
    if (sigemptyset(&sa.sa_mask) == -1) {
        perror("sigemptyset");
        return -1;
    }
    // Ensure there are no flags within our sigaction before 
    sa.sa_flags = 0;

    // Restore SIGTTIN and SIGTTOU to defaults using sigaction()
    if (sigaction(SIGTTIN, &sa, NULL) == -1 || sigaction(SIGTTOU, &sa, NULL) == -1) {
        perror("sigaction");
        return -1;
    }

    // Get the process ID of the child
    pid_t child_pid = getpid();

    // Set this process ID to a new group process ID
    if (setpgid(child_pid, child_pid) == -1) {
        perror("setpgid");
        return -1;
    }

    // Execute the arguments
    execvp(args[0], args);
    
    // If execvp ever returns, it means that execvp failed
    perror("exec");
    return -1;
}

int resume_job(strvec_t *tokens, job_list_t *jobs, int is_foreground) {
    // TODO Task 5: Implement the ability to resume stopped jobs in the foreground
    // 1. Look up the relevant job information (in a job_t) from the jobs list
    //    using the index supplied by the user (in tokens index 1)
    //    Feel free to use sscanf() or atoi() to convert this string to an int
    // 2. Call tcsetpgrp(STDIN_FILENO, <job_pid>) where job_pid is the job's process ID
    // 3. Send the process the SIGCONT signal with the kill() system call
    // 4. Use the same waitpid() logic as in main -- don't forget WUNTRACED
    // 5. If the job has terminated (not stopped), remove it from the 'jobs' list
    // 6. Call tcsetpgrp(STDIN_FILENO, <shell_pid>). shell_pid is the *current*
    //    process's pid, since we call this function from the main shell process

    // Null pointer check
    if ((tokens == NULL) || (jobs == NULL)) {
        perror("null pointer");
        return -1;
    }

    // Convert the second token to an int for an index
    int index = atoi(strvec_get(tokens, 1));

    // Gets the job from the job linked list
    job_t *job = job_list_get(jobs, index);
    if (job == NULL) {
        fprintf(stderr, "Job index out of bounds\n");
        return -1;
    }

    // TODO Task 6: Implement the ability to resume stopped jobs in the background.
    // This really just means omitting some of the steps used to resume a job in the foreground:
    // 1. DO NOT call tcsetpgrp() to manipulate foreground/background terminal process group
    // 2. DO NOT call waitpid() to wait on the job
    // 3. Make sure to modify the 'status' field of the relevant job list entry to BACKGROUND
    //    (as it was STOPPED before this)


    // If the job is in the foreground, we wait
    if (is_foreground) {
        // Set the foreground process group from terminal to the job's process ID
        if (tcsetpgrp(STDIN_FILENO, job->pid) == -1) {
            perror("tcsetpgrp");
            return -1;
        }
        // kill() continues the job using SIGCONT
        if (kill(job->pid, SIGCONT) == -1) {
            perror("kill(SIGCONT)");
            return -1;
        }
        // Wait for the job to complete
        int status;
        if (waitpid(job->pid, &status, WUNTRACED) == -1) {
            perror("waitpid");
            return -1;
        }

        // Check if the job completed successfully via exit or signal
        if (WIFEXITED(status) || WIFSIGNALED(status)) {
            // If so, remove the job from the job linked list.
            if (job_list_remove(jobs, index) == -1) {
                fprintf(stderr, "Error removing job from list\n");
                return -1;
            }
        } else {
            perror("unsuccessful job");
            return -1;
        }

        // Set the foreground process group back to the shell's process group
        if (tcsetpgrp(STDIN_FILENO, getpid()) == -1) {
            perror("tcsetpgrp (restore shell)");
            return -1;
        }
    } else {
        // No need to wait for foreground, so continue job
        if (kill(job->pid, SIGCONT) == -1) {
            perror("kill(SIGCONT)");
            return -1;
        }
        // Update the job's status to BACKGROUND
        job->status = BACKGROUND;
    }

    return 0;
}

int await_background_job(strvec_t *tokens, job_list_t *jobs) {
    // TODO Task 6: Wait for a specific job to stop or terminate
    // 1. Look up the relevant job information (in a job_t) from the jobs list
    //    using the index supplied by the user (in tokens index 1)
    // 2. Make sure the job's status is BACKGROUND (no sense waiting for a stopped job)
    // 3. Use waitpid() to wait for the job to terminate, as you have in resume_job() and main().
    // 4. If the process terminates (is not stopped by a signal) remove it from the jobs list

    // Null pointer check
    if ((tokens == NULL) || (jobs == NULL)) {
        perror("null pointer");
        return -1;
    }

    // Obtain the index from the second token in token list
    int index = atoi(strvec_get(tokens, 1));

    // Obtain the job from the index given
    job_t *job = job_list_get(jobs, index);
    if (job == NULL) {
        fprintf(stderr, "Job index out of bounds\n");
        return -1;
    }

    // Check if the job is in the background
    if (job->status != BACKGROUND) {
        fprintf(stderr, "Job index is for stopped process not background process\n");
        return -1;
    }

    // Wait for job to finish
    int status;
    if (waitpid(job->pid, &status, WUNTRACED) == -1) {
        perror("waitpid");
        return -1;
    }

    // Check if job finished successfully via exit or signal, if so remove from job list
    if (WIFEXITED(status) || WIFSIGNALED(status)) {
        job_list_remove(jobs, index);
    }

    return 0;
}

int await_all_background_jobs(job_list_t *jobs) {
    // TODO Task 6: Wait for all background jobs to stop or terminate
    // 1. Iterate through the jobs list, ignoring any stopped jobs
    // 2. For a background job, call waitpid() with WUNTRACED.
    // 3. If the job has stopped (check with WIFSTOPPED), change its
    //    status to STOPPED. If the job has terminated, do nothing until the
    //    next step (don't attempt to remove it while iterating through the list).
    // 4. Remove all background jobs (which have all just terminated) from jobs list.
    //    Use the job_list_remove_by_status() function.

    // Null pointer check
    if (jobs == NULL) {
        return -1; 
    }

    // Create a pointer node to jobs
    job_t *ptr_node = jobs->head;

    // Iterate through jobs
    while (ptr_node != NULL) {
        // If the current job is in the background, wait and when they have finished, change status to STOPPED
        if (ptr_node->status == BACKGROUND) {
            int status;
            if (waitpid(ptr_node->pid, &status, WUNTRACED) == -1) {
                perror("waitpid");
                return -1;
            }
            if (WIFEXITED(status) || WIFSIGNALED(status) || WIFSTOPPED(status)) {
                ptr_node->status = STOPPED;
            }
        ptr_node = ptr_node->next;
        }
    }

    // Remove all jobs that have the status of STOPPED
    job_list_remove_by_status(jobs, STOPPED);
    return 0;
}
