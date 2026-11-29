/* SPDX-License-Identifier: MIT */
#include "common.h"
#include "statx-wrapper.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <dirent.h>
#include <errno.h>
#include <string.h>
#include <openssl/evp.h>

static int pop_parent(
    char **full_path,
    char **parent
) {
    char *slash_ptr;

    slash_ptr = strpbrk(*full_path, "/");
    if (slash_ptr == NULL) {
        *parent = *full_path;
    } else {
        *parent = malloc(slash_ptr - *full_path + 1);
        if (*parent == NULL) {
            print_error_no_ret("malloc");
            return EXIT_FAILURE;
        }
        memcpy(*parent, *full_path, slash_ptr - *full_path);
        (*parent)[slash_ptr - *full_path] = '\0';
        *full_path = slash_ptr + 1;
    }

    return EXIT_SUCCESS;
}

static int free_parent(
    char **full_path,
    char **parent
) {
    if (*full_path == *parent) {
        return 1;
    } else {
        free(*parent);
        return 0;
    }
}

static int find_file(
    FILE *treefile,
    char *search_path,
    unsigned long *marker
) {
    int ret;
    int level;
    bool done;
    char *target;
    int target_level;
    struct dirent de;
    size_t bytes;

    target_level = 1;
    ret = pop_parent(&search_path, &target);
    if (ret) {
        return ret;
    }

    level = 0;
    done = false;
    for (;;) {
        ret = fread(marker, 1, sizeof(*marker), treefile);
        if (done) {
            fprintf(stderr, "File not found!\n");
            if (ret) {
                fprintf(stderr, "Treefile contains data after success marker.\n");
            }
            free_parent(&search_path, &target);
            return EXIT_FAILURE;
        }
        if (ret == 0) {
            fprintf(stderr, "File not found!\n");
            fprintf(stderr, "Treefile does not end with success marker.\n");
            free_parent(&search_path, &target);
            return EXIT_FAILURE;
        }
        if (ret != sizeof(*marker)) {
            print_error("fread", ret);
            free_parent(&search_path, &target);
            return EXIT_FAILURE;
        }

        if (*marker == MARKER_START) {
            level++;
            continue;
        }
        if (*marker == MARKER_END) {
            level--;
            continue;
        }
        if (*marker == MARKER_SUCCESS) {
            done = true;
            continue;
        }

        ret = fread(&de, sizeof(de) - sizeof(de.d_name), 1, treefile);
        if (ret != 1) {
            print_error("fread", ret);
            free_parent(&search_path, &target);
            return EXIT_FAILURE;
        }
        bytes = fread(
            (char *)&de + sizeof(de) - sizeof(de.d_name),
            1,
            clamp_reclen(de.d_reclen) + sizeof(de.d_name) - sizeof(de),
            treefile
        );
        if (bytes != clamp_reclen(de.d_reclen) + sizeof(de.d_name) - sizeof(de)) {
            print_error("fread", (int)bytes);
            free_parent(&search_path, &target);
            return EXIT_FAILURE;
        }

        if (level > target_level) {
            continue;
        }
        if (level < target_level) {
            fprintf(stderr, "File not found!\n");
            free_parent(&search_path, &target);
            return EXIT_FAILURE;
        }

        de.d_name[sizeof(de.d_name) - 1] = '\0';
        ret = strcmp(target, de.d_name);
        if (ret == 0) {
            if (free_parent(&search_path, &target)) {
                break;
            }
            target_level++;
            ret = pop_parent(&search_path, &target);
            if (ret) {
                return ret;
            }
        }
    }

    printf("Directory Entry:\n");
    printf(" Inode: \t%lu\n", de.d_ino);
    printf(" Offset:\t%li\n", de.d_off);
    printf(" Length:\t%hu\n", de.d_reclen);
    printf(" Type:  \t%u\n", de.d_type);
    printf(" Name:  \t%s\n", de.d_name);

    return EXIT_SUCCESS;
}

static void check_statx_mask(
    unsigned int *stx_mask,
    int location
) {
    if (*stx_mask & location) {
        printf(" (valid)\n");
    } else {
        printf(" (invalid)\n");
    }
}

static int parse_statx(
    FILE *datafile
) {
    int ret;
    struct statx_data stx;

    ret = fread(&stx, sizeof(stx), 1, datafile);
    if (ret != 1) {
        print_error("fread", ret);
        return EXIT_FAILURE;
    }

    if (stx.ret) {
        printf(
            "StatX failed with return code %i and errno %i\n",
            stx.ret,
            stx._errno
        );
        return EXIT_SUCCESS;
    }

    printf("StatX:\n");

    printf(" Size:  \t%llu", stx.buff.stx_size);
    check_statx_mask(&stx.buff.stx_mask, STATX_SIZE);
    printf(" Blocks:\t%llu", stx.buff.stx_blocks);
    check_statx_mask(&stx.buff.stx_mask, STATX_BLOCKS);

    printf(" Inode: \t%llu", stx.buff.stx_ino);
    check_statx_mask(&stx.buff.stx_mask, STATX_INO);
    printf(" Links: \t%u", stx.buff.stx_nlink);
    check_statx_mask(&stx.buff.stx_mask, STATX_NLINK);

    printf(" Type:  \t%o", stx.buff.stx_mode & S_IFMT);
    check_statx_mask(&stx.buff.stx_mask, STATX_TYPE);
    printf(" Mode:  \t%o", stx.buff.stx_mode & ~S_IFMT);
    check_statx_mask(&stx.buff.stx_mask, STATX_MODE);
    printf(" Uid:   \t%u", stx.buff.stx_uid);
    check_statx_mask(&stx.buff.stx_mask, STATX_UID);
    printf(" Gid:   \t%u", stx.buff.stx_gid);
    check_statx_mask(&stx.buff.stx_mask, STATX_GID);

    printf(" Access:\t%lli.%09u", stx.buff.stx_atime.tv_sec, stx.buff.stx_atime.tv_nsec);
    check_statx_mask(&stx.buff.stx_mask, STATX_ATIME);
    printf(" Modify:\t%lli.%09u", stx.buff.stx_mtime.tv_sec, stx.buff.stx_mtime.tv_nsec);
    check_statx_mask(&stx.buff.stx_mask, STATX_MTIME);
    printf(" Change:\t%lli.%09u", stx.buff.stx_ctime.tv_sec, stx.buff.stx_ctime.tv_nsec);
    check_statx_mask(&stx.buff.stx_mask, STATX_CTIME);
    printf(" Birth: \t%lli.%09u", stx.buff.stx_btime.tv_sec, stx.buff.stx_btime.tv_nsec);
    check_statx_mask(&stx.buff.stx_mask, STATX_BTIME);

    printf(" IO Block:\t%u\n", stx.buff.stx_blksize);
    printf(" Device:\t%02x:%02x\n", stx.buff.stx_dev_major, stx.buff.stx_dev_minor);
    printf(" Rdev:  \t%02x:%02x\n", stx.buff.stx_rdev_major, stx.buff.stx_rdev_minor);

    printf(" Flags:  \t");
    for (long unsigned int idx = 0; idx < 8 * sizeof(stx.buff.stx_attributes_mask); idx++) {
        if (stx.buff.stx_attributes_mask & (1ULL << idx)) {
            if (stx.buff.stx_attributes & (1ULL << idx)) {
                printf("+");
            } else {
                printf("-");
            }
        } else {
            if (stx.buff.stx_attributes & (1ULL << idx)) {
                printf("X");
            } else {
                printf(".");
            }
        }
    }
    printf("\n");

    return EXIT_SUCCESS;
}

static int parse_ioctl_and_md5(
    FILE *datafile
) {
    int ret;
    int errno_out;
    struct ioctl_data ioc;

    char md_value[EVP_MAX_MD_SIZE];
    int f_error;
    unsigned int md_len;
    size_t bytes;

    ret = fread(&errno_out, sizeof(errno_out), 1, datafile);
    if (ret != 1) {
        print_error("fread", ret);
        return EXIT_FAILURE;
    }

    printf("FS_IOC:\n");

    if (errno_out != NO_ERROR) {
        printf(" Open Error: %i \n", errno_out);
        return EXIT_SUCCESS;
    }

    ret = fread(&ioc, sizeof(ioc), 1, datafile);
    if (ret != 1) {
        print_error("fread", ret);
        return EXIT_FAILURE;
    }

    if (ioc.flags_ret) {
        printf(
            " FS_IOC_GETFLAGS failed with return code %i and errno %i\n",
            ioc.flags_ret,
            ioc.flags_errno
        );
    } else {
        printf(" GETFLAGS:\t");
        for (long unsigned int idx = 0; idx < 8 * sizeof(ioc.flags_buff); idx++) {
            if (ioc.flags_buff & (1ULL << idx)) {
                printf("+");
            } else {
                printf("-");
            }
        }
        printf("\n");
    }

    if (ioc.version_ret) {
        printf(
            " FS_IOC_GETVERSION failed with return code %i and errno %i\n",
            ioc.version_ret,
            ioc.version_errno
        );
    } else {
        printf(" GETVERSION:\t%lu\n", ioc.version_buff);
    }

    if (ioc.xattr_ret) {
        printf(
            " FS_IOC_FSGETXATTR: failed with return code %i and errno %i\n",
            ioc.xattr_ret,
            ioc.xattr_errno
        );
    } else {
        printf(" FSGETXATTR:\n");
        printf("  xflags:\t%u\n", ioc.xattr_buff.fsx_xflags);
        printf("  extsize:\t%u\n", ioc.xattr_buff.fsx_extsize);
        printf("  nextents:\t%u\n", ioc.xattr_buff.fsx_nextents);
        printf("  projid:\t%u\n", ioc.xattr_buff.fsx_projid);
        printf("  cowextsize:\t%u\n", ioc.xattr_buff.fsx_cowextsize);
    }

    ret = fread(&f_error, sizeof(f_error), 1, datafile);
    if (ret != 1) {
        print_error("fread", ret);
        return EXIT_FAILURE;
    }
    ret = fread(&errno_out, sizeof(errno_out), 1, datafile);
    if (ret != 1) {
        print_error("fread", ret);
        return EXIT_FAILURE;
    }
    printf("\nFile Error: %i / %i\n", f_error, errno_out);

    ret = fread(&md_len, sizeof(md_len), 1, datafile);
    if (ret != 1) {
        print_error("fread", ret);
        return EXIT_FAILURE;
    }

    if (md_len > EVP_MAX_MD_SIZE) {
        printf("md_len too large\n");
        return EXIT_FAILURE;
    }

    bytes = fread(md_value, 1, md_len, datafile);
    if (bytes != md_len) {
        print_error("fread", (int)bytes);
        return EXIT_FAILURE;
    }

    printf("MD5 Message Digest: ");
    for (char *byte = md_value; byte != md_value + md_len; byte = byte + 1) {
        printf("%02x", *byte & 0xff);
    }
    printf("\n");

    return EXIT_SUCCESS;
}

static int parse_xattr(
    FILE *datafile
) {
    int ret;
    char *buff0;
    char *buff1;
    ssize_t length0;
    ssize_t length1;
    int errno_out;

    ret = fread(&length0, sizeof(length0), 1, datafile);
    if (ret != 1) {
        print_error("fread", ret);
        return EXIT_FAILURE;
    }

    printf("Extended Attributes:");

    if (length0 < 0) {
        ret = fread(&errno_out, sizeof(errno_out), 1, datafile);
        if (ret != 1) {
            print_error("fread", ret);
            return EXIT_FAILURE;
        }
        printf(" failed with return code %li and errno %i\n", length0, errno_out);
        return EXIT_SUCCESS;
    }
    if (length0 < 1) {
        printf("\n");
        return EXIT_SUCCESS;
    }

    ret = fread(&length0, sizeof(length0), 1, datafile);
    if (ret != 1) {
        print_error("fread", ret);
        return EXIT_FAILURE;
    }

    if (length0 < 0) {
        ret = fread(&errno_out, sizeof(errno_out), 1, datafile);
        if (ret != 1) {
            print_error("fread", ret);
            return EXIT_FAILURE;
        }
        printf(" failed with return code %li and errno %i\n", length0, errno_out);
        return EXIT_SUCCESS;
    }
    if (length0 < 1) {
        printf("\n");
        return EXIT_SUCCESS;
    }

    buff0 = malloc(length0 + 1);
    if (buff0 == NULL) {
        print_error_no_ret("malloc");
        return EXIT_FAILURE;
    }
    buff0[length0] = '\0';

    ret = fread(buff0, length0, 1, datafile);
    if (ret != 1) {
        print_error("fread", ret);
        ret = EXIT_FAILURE;
        goto cleanup;
    }

    printf("\n");

    for (char *name = buff0; name < buff0 + length0; name = strchr(name, '\0') + 1) {
        if (name[0] == '\0') {
            continue;
        }

        ret = fread(&length1, sizeof(length1), 1, datafile);
        if (ret != 1) {
            print_error("fread", ret);
            ret = EXIT_FAILURE;
            goto cleanup;
        }

        printf(" %s: ", name);

        if (length1 < 0) {
            ret = fread(&errno_out, sizeof(errno_out), 1, datafile);
            if (ret != 1) {
                print_error("fread", ret);
                ret = EXIT_FAILURE;
                goto cleanup;
            }
            printf("failed with return code %li and errno %i\n", length1, errno_out);
            continue;
        }
        if (length1 < 1) {
            printf("\n");
            continue;
        }

        ret = fread(&length1, sizeof(length1), 1, datafile);
        if (ret != 1) {
            print_error("fread", ret);
            ret = EXIT_FAILURE;
            goto cleanup;
        }

        if (length1 < 0) {
            ret = fread(&errno_out, sizeof(errno_out), 1, datafile);
            if (ret != 1) {
                print_error("fread", ret);
                ret = EXIT_FAILURE;
                goto cleanup;
            }
            printf("failed with return code %li and errno %i\n", length1, errno_out);
            continue;
        }
        if (length1 < 1) {
            printf("\n");
            continue;
        }

        buff1 = malloc(length1);
        if (buff1 == NULL) {
            print_error_no_ret("malloc");
            ret = EXIT_FAILURE;
            goto cleanup;
        }

        ret = fread(buff1, length1, 1, datafile);
        if (ret != 1) {
            print_error("fread", ret);
            ret = EXIT_FAILURE;
            free(buff1);
            goto cleanup;
        }

        printf("0x");
        for (char *byte = buff1; byte != buff1 + length1; byte = byte + 1) {
            printf("%02x", *byte & 0xff);
        }
        printf("\n");

        free(buff1);
    }

    ret = EXIT_SUCCESS;
cleanup:
    free(buff0);
    return ret;
}

int main(
    int argc,
    char *argv[]
) {
    int ret;
    FILE *treefile;
    FILE *datafile;

    int version[3];
    unsigned long marker;
    bool top_file;

    if (argc == 2) {
        top_file = true;
    } else if (argc == 4) {
        top_file = false;
    } else {
        fprintf(stderr, "Exactly 1 or 3 arguments required\n");
        return EXIT_FAILURE;
    }

    if (!top_file) {
        treefile = fopen(argv[1], "rb");
        if (treefile == NULL) {
            print_error_no_ret_for_path(argv[1], "fopen");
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

        ret = find_file(treefile, argv[3], &marker);
        if (ret) {
            return ret;
        }

        printf("\n");

        ret = fclose(treefile);
        if (ret) {
            print_error_for_path(argv[1], "fclose", ret);
            return EXIT_FAILURE;
        }
    }

    datafile = top_file ? fopen(argv[1], "rb") : fopen(argv[2], "rb");
    if (datafile == NULL) {
        print_error_no_ret_for_path(top_file ? argv[1] : argv[2], "fopen");
        return EXIT_FAILURE;
    }

    ret = fread(&version, sizeof(version), 1, datafile);
    if (ret != 1) {
        print_error("fread", ret);
        return EXIT_FAILURE;
    }
    ret = compare_versions(version, VERSION);
    if (ret) {
        return ret;
    }

    if (!top_file) {
        ret = fseek(datafile, marker - DATA_OFFSET, SEEK_SET);
        if (ret) {
            print_error("fseek", ret);
            return EXIT_FAILURE;
        }
    }

    ret = parse_statx(datafile);
    if (ret) {
        return ret;
    }

    printf("\n");

    ret = parse_ioctl_and_md5(datafile);
    if (ret) {
        return ret;
    }

    printf("\n");

    ret = parse_xattr(datafile);
    if (ret) {
        return ret;
    }

    ret = fclose(datafile);
    if (ret) {
        print_error_for_path(top_file ? argv[1] : argv[2], "fclose", ret);
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
