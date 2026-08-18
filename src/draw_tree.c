#include "common.h"

#include <stdio.h>
#include <errno.h>
#include <dirent.h>

void print_error(
    const char *func,
    int ret
) {
    int prev_errno = errno;
    fprintf(
        stderr,
        "%s() failed with return code %i and errno %i\n",
        func,
        ret,
        prev_errno
    );
}

int main(int argc, char *argv[]) {
    int ret;
    FILE *treefile;

    int version[3];
    int marker_or_datafile_pos;
    int level;

    struct dirent de;

    if (argc != 2) {
        fprintf(stderr, "Exactly 1 argument required\n");
        return EXIT_FAILURE;
    }

    treefile = fopen(argv[1], "rb");
    if (treefile == NULL) {
        fprintf(stderr, "Can't open treefile %s\n", argv[1]);
        return EXIT_FAILURE;
    }

    ret = fread(&version, sizeof(version), 1, treefile);
    if (ret != 1) {
        print_error("fread", ret);
        return EXIT_FAILURE;
    }
    ret = compare_versions(version, VERSION);
    if (ret) {
        return ret;
    }

    level = 0;
    for (;;) {
        ret = fread(&marker_or_datafile_pos, 1, sizeof(marker_or_datafile_pos), treefile);
        if (ret == 0) {
            break;
        }
        if (ret != sizeof(marker_or_datafile_pos)) {
            print_error("fread", ret);
            return EXIT_FAILURE;
        }

        if (marker_or_datafile_pos == MARKER_START) {
            level++;
            continue;
        }
        if (marker_or_datafile_pos == MARKER_END) {
            level--;
            continue;
        }

        ret = fread(&de, sizeof(de), 1, treefile);
        if (ret != 1) {
            print_error("fread", ret);
            return EXIT_FAILURE;
        }

        for (int idx = 0; idx < level; idx++) {
            printf(" ");
        }
        printf("%s\n", de.d_name);
    }

    fclose(treefile);

    return EXIT_SUCCESS;
}
