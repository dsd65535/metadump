/* SPDX-License-Identifier: MIT */
#ifndef METADUMP_COMMON_H
#define METADUMP_COMMON_H

#include "statx-wrapper.h"

#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <linux/fs.h>

#define MD_BUFF_SIZE 512

extern const int VERSION[3];

extern const unsigned long MARKER_START;
extern const unsigned long MARKER_END;
extern const unsigned long MARKER_SUCCESS;
extern const unsigned long DATA_OFFSET;

extern const int NO_ERROR;

struct statx_data {
    int ret;
    int _errno;
    struct statx buff;
};

struct ioctl_data {
    int flags_ret;
    int flags_errno;
    long flags_buff;
    int version_ret;
    int version_errno;
    long version_buff;
    int xattr_ret;
    int xattr_errno;
    struct fsxattr xattr_buff;
};

int compare_versions(const int data_version[], const int parser_version[]);

void print_error(const char *func, int ret);
void print_error_for_path(const char *filepath, const char *func, int ret);
void print_error_no_ret(const char *func);
void print_error_no_ret_for_path(const char *filepath, const char *func);

size_t clamp_reclen(size_t d_reclen);

#endif /* METADUMP_COMMON_H */
