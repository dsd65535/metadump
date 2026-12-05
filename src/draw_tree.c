/* SPDX-License-Identifier: MIT */
#include "common.h"

#include <stdio.h>
#include <errno.h>
#include <dirent.h>
#include <stdbool.h>

int main(int argc, char *argv[]) {
    int ret;
    FILE *treefile;

    int version[3];
    unsigned long marker_or_datafile_pos;
    int level;
    bool done;

    struct dirent de;
    size_t bytes;

    if (argc != 2) {
        fprintf(stderr, "Exactly 1 argument required\n");
        return EXIT_FAILURE;
    }

    treefile = fopen(argv[1], "rb");
    if (treefile == NULL) {
        print_error_no_ret_for_path(argv[1], "fopen");
        return EXIT_FAILURE;
    }

    ret = fread(&version, sizeof(version), 1, treefile);
    if (ret != 1) {
        print_error("fread", ret);
        ret = EXIT_FAILURE;
        goto cleanup;
    }
    ret = compare_versions(version, VERSION);
    if (ret) {
        goto cleanup;
    }

    level = 0;
    done = false;
    for (;;) {
        ret = fread(&marker_or_datafile_pos, 1, sizeof(marker_or_datafile_pos), treefile);
        if (ret == 0) {
            break;
        }
        if (done) {
            fprintf(stderr, "Treefile contains data after success marker.\n");
            ret = EXIT_FAILURE;
            goto cleanup;
        }
        if (ret != sizeof(marker_or_datafile_pos)) {
            print_error("fread", ret);
            ret = EXIT_FAILURE;
            goto cleanup;
        }

        if (marker_or_datafile_pos == MARKER_START) {
            level++;
            continue;
        }
        if (marker_or_datafile_pos == MARKER_END) {
            level--;
            continue;
        }
        if (marker_or_datafile_pos == MARKER_SUCCESS) {
            done = true;
            continue;
        }

        ret = fread(&de, sizeof(de) - sizeof(de.d_name), 1, treefile);
        if (ret != 1) {
            print_error("fread", ret);
            ret = EXIT_FAILURE;
            goto cleanup;
        }
        bytes = fread(
            (char *)&de + sizeof(de) - sizeof(de.d_name),
            1,
            clamp_reclen(de.d_reclen) + sizeof(de.d_name) - sizeof(de),
            treefile
        );
        if (bytes != clamp_reclen(de.d_reclen) + sizeof(de.d_name) - sizeof(de)) {
            print_error("fread", (int)bytes);
            ret = EXIT_FAILURE;
            goto cleanup;
        }

        for (int idx = 0; idx < level; idx++) {
            printf(" ");
        }
        de.d_name[sizeof(de.d_name) - 1] = '\0';
        printf("%s\n", de.d_name);
    }

    ret = EXIT_SUCCESS;
    if (!done) {
        fprintf(stderr, "Treefile does not end with success marker.\n");
        ret = EXIT_FAILURE;
    }
    if (level) {
        fprintf(stderr, "Treefile ends inside a directory\n");
        ret = EXIT_FAILURE;
    }

cleanup:
    if (fclose(treefile)) {
        print_error_no_ret_for_path(argv[1], "fclose");
        ret = EXIT_FAILURE;
    }
    return ret;
}
