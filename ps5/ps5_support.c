/* PS5 (ProSpero) support for the Turtles in Time port (adapted from the Super
 * Mario World PS5 port).
 *
 * The POSIX wrappers live in ps5-posix.c (adapted from the Crimson Skies /
 * JSRF PS5 stack).  This file holds the log, the process end, and the few
 * libc/RADI missing pieces a title needs.
 */
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <ctype.h>


/* There is no exec here, and the console refuses close-on-exec on a socket.
 * Treat it as done; a non-blocking F_SETFL the console rejects is retried
 * through FIONBIO.  The linker wraps fcntl for the whole title. */
int __real_fcntl(int fd, int command, ...);
int __wrap_fcntl(int fd, int command, ...) {
  va_list args;
  va_start(args, command);
  const long argument = va_arg(args, long);
  va_end(args);
  const int result = __real_fcntl(fd, command, argument);
  if(result == -1 && errno == EINVAL) {
    if(command == F_SETFD) return 0;
    if(command == F_SETFL) {
      int on = (argument & O_NONBLOCK) != 0;
      if(ioctl(fd, FIONBIO, &on) == 0) return 0;
      errno = EINVAL;
    }
  }
  return result;
}

int ps5_log_ready = 0;
int __real_fflush(FILE *stream);

/* The OpenGL renderer vtable factory is referenced unconditionally by main.c;
 * the PS5 build uses the SDL renderer, so this satisfies the link. */
void OpenGLRenderer_Create(void *funcs) { (void)funcs; }

/* The log.  /app0 is the running title's folder; the other paths are the
 * sandbox names it may also appear under.  Append, so a relaunch keeps the
 * earlier process's log. */
static const char *const kLogDirs[] = {
  "/app0",
  "/mnt/sandbox/PPSA99452_000/app0",
  "/system_ex/app/PPSA99452",
  "/data/homebrew/PPSA99452",
  "/temp0",
  "/savedata0",
};

__attribute__((constructor(101)))
static void ps5_open_log(void) {
  char probe[256], path[256];
  for (size_t i = 0; i < sizeof(kLogDirs) / sizeof(kLogDirs[0]); i++) {
    struct stat info;
    snprintf(probe, sizeof probe, "%s/eboot.bin", kLogDirs[i]);
    if (stat(probe, &info) != 0) continue;
    snprintf(path, sizeof path, "%s/tmnt.log", kLogDirs[i]);
    if (!freopen(path, "a", stderr)) continue;
    setvbuf(stderr, NULL, _IOLBF, 0);
    stdout = stderr;
    if (fileno(stderr) != 1) dup2(fileno(stderr), 1);
    if (fileno(stderr) != 2) dup2(fileno(stderr), 2);
    printf("tmnt: log opened at %s\n", path);
    printf("tmnt: title folder %s\n", kLogDirs[i]);
    ps5_log_ready = 1;
    return;
  }
}

/* ps5-posix.c's TSC clock init calls this.  Report direct memory. */
int sceKernelAvailableDirectMemorySize(off_t start, off_t end, size_t alignment,
                                       off_t *start_out, size_t *size_out);
size_t sceKernelGetDirectMemorySize(void);
void ps5_log_memory(void) {
  const size_t total = sceKernelGetDirectMemorySize();
  off_t where = 0; size_t largest = 0;
  if (sceKernelAvailableDirectMemorySize(0, (off_t)total, 64 * 1024,
                                        &where, &largest) != 0)
    largest = 0;
  printf("tmnt: direct memory %zu MiB, largest free block %zu MiB\n",
         total / (1024u * 1024u), largest / (1024u * 1024u));
}

static void ps5_end_process(void) {
  __real_fflush(NULL);
  signal(SIGSYS, SIG_DFL);
  raise(SIGKILL);
}
__attribute__((constructor(100)))
static void ps5_register_end(void) {
  atexit(ps5_end_process);
}

/* ps5-posix.c keeps a weak reference to the console's real memfd_create; this
 * title does not use guest memory, and the payload converter refuses an
 * unresolved weak symbol, so provide a strong (always-failing) definition. */
int __real_memfd_create(const char *name, unsigned int flags) {
  (void)name; (void)flags;
  errno = ENOSYS;
  return -1;
}
