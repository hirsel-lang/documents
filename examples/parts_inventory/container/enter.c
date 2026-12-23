#define _GNU_SOURCE
#include <elf.h>
#include <errno.h>
#include <fcntl.h>
#include <libgen.h>
#include <linux/audit.h>
#include <linux/filter.h>
#include <linux/seccomp.h>
#include <sched.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>

// An operator's container for one reader. Installed in the launcher's place, it takes the launcher's
// arguments. `verify` starts bwrap with a call filter, an empty read-only root that holds only the
// launcher, the reader and its libraries, and the launcher inside. The libraries come from the copies
// under `container/`, which nobody may execute.
//
// Installed under any other name than hirsel-confine it leaves a gap, for the law that wants a
// refusal: `verify` gets a filter that allows sockets, `run` a kernel without Landlock.
#ifdef __x86_64__
#define ARCH AUDIT_ARCH_X86_64
#else
#define ARCH AUDIT_ARCH_AARCH64
#endif
#define FIELD(name) BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, name))
#define ANSWER(errno_) BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ERRNO | (errno_))
#define ALLOW BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW)
#define IF(test, value, yes, no) BPF_JUMP(BPF_JMP | test | BPF_K, value, yes, no)

static struct sock_filter rules[256];
static unsigned short count;
static char *words[256];
static unsigned used;

static void add(struct sock_filter rule) { rules[count++] = rule; }
static void word(const char *w) { words[used++] = (char *)w; }
static void refuse(unsigned nr, unsigned with) {
    add((struct sock_filter)IF(BPF_JEQ, nr, 0, 1));
    add((struct sock_filter)ANSWER(with));
}
static int failed(const char *what) {
    perror(what);
    return 2;
}

static void container_filter(int gap) {
    static const int calls[] = {
        SYS_shmget, SYS_shmat, SYS_shmctl, SYS_semget, SYS_semop, SYS_semtimedop, SYS_semctl,
        SYS_msgget, SYS_msgsnd, SYS_msgrcv, SYS_msgctl, SYS_mq_open, SYS_add_key, SYS_request_key,
        SYS_keyctl, SYS_io_uring_setup, SYS_io_uring_enter, SYS_io_uring_register,
        SYS_memfd_create, SYS_unshare, SYS_setns, SYS_setrlimit,
#ifdef __x86_64__
        SYS_fork, SYS_vfork,
#endif
    };
    add((struct sock_filter)FIELD(arch));
    add((struct sock_filter)IF(BPF_JEQ, ARCH, 1, 0));
    add((struct sock_filter)ANSWER(EPERM));
    add((struct sock_filter)FIELD(nr));
    add((struct sock_filter)IF(BPF_JGE, 0x40000000, 0, 1));
    add((struct sock_filter)ANSWER(ENOSYS));
    if (!gap) refuse(SYS_socket, EPERM);
    for (size_t i = 0; i < sizeof calls / sizeof *calls; ++i) refuse(calls[i], EPERM);
    refuse(SYS_clone3, ENOSYS);
    // Threads only.
    add((struct sock_filter)IF(BPF_JEQ, SYS_clone, 0, 4));
    add((struct sock_filter)FIELD(args[0]));
    add((struct sock_filter)IF(BPF_JSET, CLONE_THREAD, 1, 0));
    add((struct sock_filter)ANSWER(EPERM));
    add((struct sock_filter)ALLOW);
    // The core limit may be read and not set.
    add((struct sock_filter)IF(BPF_JEQ, SYS_prlimit64, 0, 6));
    add((struct sock_filter)FIELD(args[2]));
    add((struct sock_filter)IF(BPF_JEQ, 0, 4, 0));
    add((struct sock_filter)FIELD(args[1]));
    add((struct sock_filter)IF(BPF_JEQ, RLIMIT_CORE, 0, 1));
    add((struct sock_filter)ANSWER(EPERM));
    add((struct sock_filter)ALLOW);
    add((struct sock_filter)ALLOW);
}

// The program that loads a dynamic reader, "" for a static one.
static int loader(const char *path, char *out, size_t room) {
    Elf64_Ehdr head;
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    *out = 0;
    if (fd < 0) return -1;
    if (pread(fd, &head, sizeof head, 0) != sizeof head) return -1;
    for (unsigned i = 0; i < head.e_phnum; ++i) {
        Elf64_Phdr part;
        if (pread(fd, &part, sizeof part, head.e_phoff + i * sizeof part) != sizeof part) return -1;
        if (part.p_type != PT_INTERP) continue;
        if (part.p_filesz > room || pread(fd, out, part.p_filesz, part.p_offset) != (ssize_t)part.p_filesz)
            return -1;
    }
    close(fd);
    return 0;
}

int main(int argc, char **argv) {
    static char self[4096], launcher[4200], copies[32][4200], interpreter[4096];
    ssize_t n = readlink("/proc/self/exe", self, sizeof self - 1);
    if (n <= 0 || argc < 3) return 2;
    int gap = strcmp(strrchr(self, '/') + 1, "hirsel-confine") != 0;
    char *home = dirname(self);
    snprintf(launcher, sizeof launcher, "%s/launcher/hirsel-confine", home);

    if (!strcmp(argv[1], "run")) {
        if (gap) {
            add((struct sock_filter)FIELD(nr));
            refuse(SYS_landlock_create_ruleset, ENOSYS);
            add((struct sock_filter)ALLOW);
            struct sock_fprog program = {count, rules};
            if (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0)
                || prctl(PR_SET_SECCOMP, SECCOMP_MODE_FILTER, &program))
                return failed("filter");
        }
        execv(launcher, argv);
        return failed(launcher);
    }

    char *reader = argv[argc - 1];
    static const char *const base[] = {"bwrap", "--unshare-all", "--as-pid-1", "--new-session",
        "--die-with-parent", "--cap-drop", "ALL", "--seccomp", "9", "--ro-bind"};
    for (size_t i = 0; i < sizeof base / sizeof *base; ++i) word(base[i]);
    word(launcher);
    word("/hirsel-confine");
    if (!access(reader, F_OK)) {
        word("--ro-bind");
        word(reader);
        word(reader);
        if (loader(reader, interpreter, sizeof interpreter)) return failed(reader);
        if (*interpreter) {
            word("--ro-bind");
            word(interpreter);
            word(interpreter);
        }
    }
    // A path without a copy isn't there, and the launcher says so.
    unsigned copied = 0;
    for (int i = 1; i < argc && copied < 32; ++i) {
        if (strncmp(argv[i], "--read=", 7)) continue;
        snprintf(copies[copied], sizeof *copies, "%s/container%s", home, argv[i] + 7);
        if (access(copies[copied], F_OK)) continue;
        word("--ro-bind");
        word(copies[copied++]);
        word(argv[i] + 7);
    }
    word("--remount-ro");
    word("/");
    word("/hirsel-confine");
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--")) word("--read=/hirsel-confine");
        word(argv[i]);
    }

    container_filter(gap);
    int fd = memfd_create("filter", 0);
    ssize_t size = count * sizeof *rules;
    if (fd < 0 || write(fd, rules, size) != size || dup2(fd, 9) != 9 || lseek(9, 0, SEEK_SET))
        return failed("filter");
    if (fd != 9) close(fd);
    // One byte writes no core file and, unlike 0, starts no core program.
    struct rlimit core = {1, 1};
    if (setrlimit(RLIMIT_CORE, &core)) return failed("core limit");
    execv("/usr/bin/bwrap", words);
    return failed("/usr/bin/bwrap");
}
