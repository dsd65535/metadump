/* SPDX-License-Identifier: MIT */
#include "common.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>
#include <linux/fs.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <openssl/evp.h>
#include <openssl/err.h>

unsigned int dev_major;
unsigned int dev_minor;
struct statx_data stx;
struct ioctl_data ioc;
ssize_t length_buff_llistxattr;
ssize_t length_buff_lgetxattr;
char *buff_llistxattr;
char *buff_lgetxattr;

static ssize_t llistxattr(
    const char *path,
    char *list,
    size_t size
) {
    return syscall(__NR_llistxattr, path, list, size);
}

static ssize_t lgetxattr(
    const char *path,
    const char *name,
    void *value,
    size_t size
) {
    return syscall(__NR_lgetxattr, path, name, value, size);
}

static void print_openssl_error_for_path(const char *filepath, const char *func) {
    fprintf(
        stderr,
        "%s() failed for %s\n",
        func,
        filepath
    );
    ERR_print_errors_fp(stderr);
}

static int dump_statx(
    const char *filepath,
    FILE *datafile,
    unsigned long *datafile_pos
) {
    int ret;

    memset(&stx, 0x00, sizeof(stx));
    errno = 0;
    stx.ret = statx(
        AT_FDCWD,
        filepath,
        AT_NO_AUTOMOUNT | AT_SYMLINK_NOFOLLOW | AT_STATX_FORCE_SYNC,
        STATX_ALL,
        &stx.buff
    );
    stx._errno = errno;
    if (stx.ret) {
        print_error_for_path(filepath, "statx", stx.ret);
        return EXIT_FAILURE;
    }

    ret = fwrite(&stx, sizeof(stx), 1, datafile);
    if (ret != 1) {
        print_error_for_path(filepath, "fwrite", ret);
        return EXIT_FAILURE;
    }
    *datafile_pos += sizeof(stx);

    return EXIT_SUCCESS;
}

static int dump_ioctl_and_md5(
    const char *filepath,
    FILE *datafile,
    unsigned long *datafile_pos
) {
    int ret;
    int errno_out;
    int fd;

    FILE *file;
    EVP_MD_CTX *mdctx;
    char buff[MD_BUFF_SIZE];
    size_t bytes;
    unsigned char md_value[EVP_MAX_MD_SIZE];
    int f_error;
    unsigned int md_len;

    fd = open(filepath, O_RDONLY | O_NONBLOCK | O_LARGEFILE | O_NOFOLLOW);

    if (fd < 0) {
        errno_out = errno;
        ret = fwrite(&errno_out, sizeof(errno_out), 1, datafile);
        if (ret != 1) {
            print_error_for_path(filepath, "fwrite", ret);
            return EXIT_FAILURE;
        }
        *datafile_pos += sizeof(errno_out);
        return EXIT_SUCCESS;
    }
    ret = fwrite(&NO_ERROR, sizeof(errno_out), 1, datafile);
    if (ret != 1) {
        print_error_for_path(filepath, "fwrite", ret);
        close(fd);
        return EXIT_FAILURE;
    }
    *datafile_pos += sizeof(errno_out);

    memset(&ioc, 0x00, sizeof(ioc));

    errno = 0;
    ioc.flags_ret = ioctl(fd, FS_IOC_GETFLAGS, &ioc.flags_buff);
    ioc.flags_errno = errno;

    errno = 0;
    ioc.version_ret = ioctl(fd, FS_IOC_GETVERSION, &ioc.version_buff);
    ioc.version_errno = errno;

    errno = 0;
    ioc.xattr_ret = ioctl(fd, FS_IOC_FSGETXATTR, &ioc.xattr_buff);
    ioc.xattr_errno = errno;

    ret = fwrite(&ioc, sizeof(ioc), 1, datafile);
    if (ret != 1) {
        print_error_for_path(filepath, "fwrite", ret);
        close(fd);
        return EXIT_FAILURE;
    }
    *datafile_pos += sizeof(ioc);

    file = fdopen(fd, "r");
    if (file == NULL) {
        print_error_no_ret_for_path(filepath, "fdopen");
        close(fd);
        return EXIT_FAILURE;
    }

    mdctx = EVP_MD_CTX_new();
    if (mdctx == NULL) {
        print_openssl_error_for_path(filepath, "EVP_MD_CTX_new");
        if (fclose(file)) {
            print_error_no_ret_for_path(filepath, "fclose");
        }
        return EXIT_FAILURE;
    }

    ret = EVP_DigestInit_ex2(mdctx, EVP_md5(), NULL);
    if (ret != 1) {
        print_openssl_error_for_path(filepath, "EVP_DigestInit_ex2");
        EVP_MD_CTX_free(mdctx);
        if (fclose(file)) {
            print_error_no_ret_for_path(filepath, "fclose");
        }
        return EXIT_FAILURE;
    }

    errno = 0;
    bytes = fread(buff, 1, sizeof(buff), file);
    while (bytes > 0) {
        ret = EVP_DigestUpdate(mdctx, buff, bytes);
        if (ret != 1) {
            print_openssl_error_for_path(filepath, "EVP_DigestUpdate");
            EVP_MD_CTX_free(mdctx);
            if (fclose(file)) {
                print_error_no_ret_for_path(filepath, "fclose");
            }
            return EXIT_FAILURE;
        }
        bytes = fread(buff, 1, sizeof(buff), file);
    }

    f_error = ferror(file);
    errno_out = errno;

    ret = EVP_DigestFinal_ex(mdctx, md_value, &md_len);
    if (ret != 1) {
        print_openssl_error_for_path(filepath, "EVP_DigestFinal_ex");
        EVP_MD_CTX_free(mdctx);
        if (fclose(file)) {
            print_error_no_ret_for_path(filepath, "fclose");
        }
        return EXIT_FAILURE;
    }
    EVP_MD_CTX_free(mdctx);

    ret = fclose(file);
    if (ret) {
        print_error_for_path(filepath, "fclose", ret);
        return EXIT_FAILURE;
    }

    ret = fwrite(&f_error, sizeof(f_error), 1, datafile);
    if (ret != 1) {
        print_error_for_path(filepath, "fwrite", ret);
        return EXIT_FAILURE;
    }
    *datafile_pos += sizeof(f_error);

    ret = fwrite(&errno_out, sizeof(errno_out), 1, datafile);
    if (ret != 1) {
        print_error_for_path(filepath, "fwrite", ret);
        return EXIT_FAILURE;
    }
    *datafile_pos += sizeof(errno_out);

    ret = fwrite(&md_len, sizeof(md_len), 1, datafile);
    if (ret != 1) {
        print_error_for_path(filepath, "fwrite", ret);
        return EXIT_FAILURE;
    }
    *datafile_pos += sizeof(md_len);

    ret = fwrite(md_value, md_len, 1, datafile);
    if (ret != 1) {
        print_error_for_path(filepath, "fwrite", ret);
        return EXIT_FAILURE;
    }
    *datafile_pos += md_len;

    return EXIT_SUCCESS;
}

static int dump_xattr(
    const char *filepath,
    FILE *datafile,
    unsigned long *datafile_pos
) {
    int ret;
    int errno_out;
    ssize_t length_llistxattr;
    ssize_t length_lgetxattr;
    char *buff_tmp;

    length_llistxattr = llistxattr(filepath, NULL, 0);
    errno_out = errno;

    ret = fwrite(&length_llistxattr, sizeof(length_llistxattr), 1, datafile);
    if (ret != 1) {
        print_error_for_path(filepath, "fwrite", ret);
        return EXIT_FAILURE;
    }
    *datafile_pos += sizeof(length_llistxattr);

    if (length_llistxattr < 0) {
        ret = fwrite(&errno_out, sizeof(errno_out), 1, datafile);
        if (ret != 1) {
            print_error_for_path(filepath, "fwrite", ret);
            return EXIT_FAILURE;
        }
        *datafile_pos += sizeof(errno_out);
    }
    if (length_llistxattr < 1) {
        return EXIT_SUCCESS;
    }

    if (length_llistxattr > length_buff_llistxattr) {
        printf("buff_llistxattr: %li -> %li\n", length_buff_llistxattr, length_llistxattr);
        buff_tmp = realloc(buff_llistxattr, length_llistxattr);
        if (buff_tmp == NULL) {
            print_error_no_ret("realloc");
            return EXIT_FAILURE;
        }
        buff_llistxattr = buff_tmp;
        length_buff_llistxattr = length_llistxattr;
    }

    length_llistxattr = llistxattr(filepath, buff_llistxattr, length_llistxattr);
    errno_out = errno;

    ret = fwrite(&length_llistxattr, sizeof(length_llistxattr), 1, datafile);
    if (ret != 1) {
        print_error_for_path(filepath, "fwrite", ret);
        return EXIT_FAILURE;
    }
    *datafile_pos += sizeof(length_llistxattr);

    if (length_llistxattr < 0) {
        ret = fwrite(&errno_out, sizeof(errno_out), 1, datafile);
        if (ret != 1) {
            print_error_for_path(filepath, "fwrite", ret);
            return EXIT_FAILURE;
        }
        *datafile_pos += sizeof(errno_out);
    }
    if (length_llistxattr < 1) {
        return EXIT_SUCCESS;
    }

    ret = fwrite(buff_llistxattr, length_llistxattr, 1, datafile);
    if (ret != 1) {
        print_error_for_path(filepath, "fwrite", ret);
        return EXIT_FAILURE;
    }
    *datafile_pos += length_llistxattr;

    for (char *name = buff_llistxattr; name != buff_llistxattr + length_llistxattr; name = strchr(name, '\0') + 1) {
        if (name[0] == '\0') {
            continue;
        }

        length_lgetxattr = lgetxattr(filepath, name, NULL, 0);
        errno_out = errno;

        ret = fwrite(&length_lgetxattr, sizeof(length_lgetxattr), 1, datafile);
        if (ret != 1) {
            print_error_for_path(filepath, "fwrite", ret);
            return EXIT_FAILURE;
        }
        *datafile_pos += sizeof(length_lgetxattr);

        if (length_lgetxattr < 0) {
            ret = fwrite(&errno_out, sizeof(errno_out), 1, datafile);
            if (ret != 1) {
                print_error_for_path(filepath, "fwrite", ret);
                return EXIT_FAILURE;
            }
            *datafile_pos += sizeof(errno_out);
        }
        if (length_lgetxattr < 1) {
            continue;
        }

        if (length_lgetxattr > length_buff_lgetxattr) {
            printf("buff_lgetxattr: %li -> %li\n", length_buff_lgetxattr, length_lgetxattr);
            buff_tmp = realloc(buff_lgetxattr, length_lgetxattr);
            if (buff_tmp == NULL) {
                print_error_no_ret("realloc");
                return EXIT_FAILURE;
            }
            buff_lgetxattr = buff_tmp;
            length_buff_lgetxattr = length_lgetxattr;
        }

        length_lgetxattr = lgetxattr(filepath, name, buff_lgetxattr, length_lgetxattr);
        errno_out = errno;

        ret = fwrite(&length_lgetxattr, sizeof(length_lgetxattr), 1, datafile);
        if (ret != 1) {
            print_error_for_path(filepath, "fwrite", ret);
            return EXIT_FAILURE;
        }
        *datafile_pos += sizeof(length_lgetxattr);

        if (length_lgetxattr < 0) {
            ret = fwrite(&errno_out, sizeof(errno_out), 1, datafile);
            if (ret != 1) {
                print_error_for_path(filepath, "fwrite", ret);
                return EXIT_FAILURE;
            }
            *datafile_pos += sizeof(errno_out);
        }
        if (length_lgetxattr < 1) {
            continue;
        }

        ret = fwrite(buff_lgetxattr, length_lgetxattr, 1, datafile);
        if (ret != 1) {
            print_error_for_path(filepath, "fwrite", ret);
            return EXIT_FAILURE;
        }
        *datafile_pos += length_lgetxattr;
    }

    return EXIT_SUCCESS;
}

static int dump_dir(
    const char *filepath,
    FILE *treefile,
    FILE *datafile,
    unsigned long *datafile_pos
);

static int dump_file(
    const char *filepath,
    FILE *treefile,
    FILE *datafile,
    unsigned long *datafile_pos,
    bool top_level
) {
    int ret;

    ret = dump_statx(filepath, datafile, datafile_pos);
    if (ret) {
        return ret;
    }

    ret = dump_ioctl_and_md5(filepath, datafile, datafile_pos);
    if (ret) {
        return ret;
    }

    ret = dump_xattr(filepath, datafile, datafile_pos);
    if (ret) {
        return ret;
    }

    // if stx.ret, check d_type from readdir instead (fail if toplevel)
    if (S_ISDIR(stx.buff.stx_mode)) {
        if (top_level) {
            dev_major = stx.buff.stx_dev_major;
            dev_minor = stx.buff.stx_dev_minor;
        } else {
            if (dev_major != stx.buff.stx_dev_major || dev_minor != stx.buff.stx_dev_minor) {
                fprintf(stderr, "skipping directory %s because it seems to be a mountpoint\n", filepath);
                return EXIT_SUCCESS;
            }
        }
        ret = dump_dir(filepath, treefile, datafile, datafile_pos);
        if (ret) {
            return ret;
        }
    }

    return EXIT_SUCCESS;
}

static int dump_dir(
    const char *filepath,
    FILE *treefile,
    FILE *datafile,
    unsigned long *datafile_pos
) {
    int ret;
    struct dirent *de;
    DIR *dr;
    char *fullpath;

    ret = fwrite(&MARKER_START, sizeof(MARKER_START), 1, treefile);
    if (ret != 1) {
        print_error_for_path(filepath, "fwrite", ret);
        return EXIT_FAILURE;
    }

    dr = opendir(filepath);
    if (dr == NULL) {
        print_error_no_ret_for_path(filepath, "opendir");
        return EXIT_FAILURE;
    }

    errno = 0;
    while ((de = readdir(dr)) != NULL) {
        if (strcmp(de->d_name, ".") == 0) {
            continue;
        }
        if (strcmp(de->d_name, "..") == 0) {
            continue;
        }

        ret = fwrite(datafile_pos, sizeof(*datafile_pos), 1, treefile);
        if (ret != 1) {
            print_error_for_path(filepath, "fwrite", ret);
            ret = EXIT_FAILURE;
            goto cleanup;
        }

        ret = fwrite(de, clamp_reclen(de->d_reclen), 1, treefile);
        if (ret != 1) {
            print_error_for_path(filepath, "fwrite", ret);
            ret = EXIT_FAILURE;
            goto cleanup;
        }

        fullpath = malloc(strlen(filepath) + strlen(de->d_name) + 2);
        if (fullpath == NULL) {
            print_error_no_ret_for_path(filepath, "malloc");
            ret = EXIT_FAILURE;
            goto cleanup;
        }

        sprintf(fullpath, "%s/%s", filepath, de->d_name);
        printf("%s\n", fullpath);
        ret = dump_file(fullpath, treefile, datafile, datafile_pos, false);
        free(fullpath);
        if (ret) {
            goto cleanup;
        }
        errno = 0;
    }
    if (errno) {
        print_error_no_ret_for_path(filepath, "readdir");
        ret = EXIT_FAILURE;
        goto cleanup;
    }

    ret = fwrite(&MARKER_END, sizeof(MARKER_END), 1, treefile);
    if (ret != 1) {
        print_error_for_path(filepath, "fwrite", ret);
        ret = EXIT_FAILURE;
        goto cleanup;
    }

    ret = EXIT_SUCCESS;
cleanup:
    closedir(dr);
    return ret;
}

int main(int argc, char *argv[]) {
    int ret;
    FILE *treefile;
    FILE *datafile;
    unsigned long datafile_pos = DATA_OFFSET;

    ret = EXIT_FAILURE;

    if (argc != 4) {
        fprintf(stderr, "Exactly 3 arguments required\n");
        goto cleanup0;
    }

    treefile = fopen(argv[1], "wb");
    if (treefile == NULL) {
        print_error_no_ret_for_path(argv[1], "fopen");
        goto cleanup0;
    }

    datafile = fopen(argv[2], "wb");
    if (datafile == NULL) {
        print_error_no_ret_for_path(argv[2], "fopen");
        goto cleanup1;
    }

    length_buff_llistxattr = 0;
    length_buff_lgetxattr = 0;
    buff_llistxattr = malloc(length_buff_llistxattr);
    buff_lgetxattr = malloc(length_buff_lgetxattr);

    ret = fwrite(&VERSION, sizeof(VERSION), 1, treefile);
    if (ret != 1) {
        print_error("fwrite", ret);
        ret = EXIT_FAILURE;
        goto cleanup2;
    }

    ret = fwrite(&VERSION, sizeof(VERSION), 1, datafile);
    if (ret != 1) {
        print_error("fwrite", ret);
        ret = EXIT_FAILURE;
        goto cleanup2;
    }

    datafile_pos += sizeof(VERSION);

    ret = dump_file(argv[3], treefile, datafile, &datafile_pos, true);
    if (ret) {
        goto cleanup2;
    }

    ret = fwrite(&MARKER_SUCCESS, sizeof(MARKER_SUCCESS), 1, treefile);
    if (ret != 1) {
        print_error("fwrite", ret);
        ret = EXIT_FAILURE;
        goto cleanup2;
    }

    ret = EXIT_SUCCESS;

cleanup2:
    free(buff_lgetxattr);
    free(buff_llistxattr);
    if (fclose(datafile)) {
        print_error_no_ret_for_path(argv[2], "fclose");
        ret = EXIT_FAILURE;
    }
cleanup1:
    if (fclose(treefile)) {
        print_error_no_ret_for_path(argv[1], "fclose");
        ret = EXIT_FAILURE;
    }
cleanup0:
    return ret;
}
