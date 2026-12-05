/* SPDX-License-Identifier: MIT */
#include "common.h"

#include <dirent.h>

const int VERSION[] = {0, 4, 0};

const unsigned long MARKER_START = 0;
const unsigned long MARKER_END = 1;
const unsigned long MARKER_SUCCESS = 2;
const unsigned long DATA_OFFSET = 3;

const int NO_ERROR = 0;

int compare_versions(const int data_version[], const int parser_version[]) {
    // Assume both versions consist of 3 integers

    if (data_version[0] != parser_version[0]) {
        printf("Major version mismatch\n");
        return EXIT_FAILURE;
    }

    if (data_version[0] == 0) {
        if (data_version[1] != parser_version[1]) {
            printf("Minor version mismatch\n");
            return EXIT_FAILURE;
        }
    } else {
        if (data_version[1] > parser_version[1]) {
            printf("Minor version outdated\n");
            return EXIT_FAILURE;
        }
    }

    if (data_version[1] == parser_version[1]) {
        if (data_version[2] > parser_version[2]) {
            printf("Patch version outdated\n");
            return EXIT_FAILURE;
        }
    }

    return EXIT_SUCCESS;
}

void print_error(const char *func, int ret) {
    int prev_errno = errno;
    fprintf(
        stderr,
        "%s() failed with return code %i and errno %i\n",
        func,
        ret,
        prev_errno
    );
}

void print_error_for_path(const char *filepath, const char *func, int ret) {
    int prev_errno = errno;
    fprintf(
        stderr,
        "%s() failed with return code %i and errno %i for %s\n",
        func,
        ret,
        prev_errno,
        filepath
    );
}

void print_error_no_ret(const char *func) {
    int prev_errno = errno;
    fprintf(
        stderr,
        "%s() failed with errno %i\n",
        func,
        prev_errno
    );
}

void print_error_no_ret_for_path(const char *filepath, const char *func) {
    int prev_errno = errno;
    fprintf(
        stderr,
        "%s() failed with errno %i for %s\n",
        func,
        prev_errno,
        filepath
    );
}

size_t clamp_reclen(size_t d_reclen) {
    const size_t sizeof_d_name = sizeof(((struct dirent *)0)->d_name);
    if (d_reclen < sizeof(struct dirent) - sizeof_d_name) {
        return sizeof(struct dirent) - sizeof_d_name;
    }
    if (d_reclen > sizeof(struct dirent)) {
        return sizeof(struct dirent);
    }
    return d_reclen;
}
