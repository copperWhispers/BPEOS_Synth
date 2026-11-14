/* syscalls.c - newlib-nano retargeting: printf -> console ring buffer (USART2, ST-LINK VCP).
 * _sbrk serves newlib's own small heap (stdio buffer) between .bss and the main stack. */
#include <sys/stat.h>
#include <errno.h>
#include <stdint.h>
#include "console_uart.h"
extern uint32_t _ebss, _estack;
static char *heap_end;
void *_sbrk(int incr) {
  if (!heap_end) heap_end = (char *)&_ebss;
  char *prev = heap_end;
  uintptr_t limit = (uintptr_t)&_estack - 4096u;
  if ((uintptr_t)(heap_end + incr) > limit) { errno = ENOMEM; return (void *)-1; }
  heap_end += incr;
  return prev;
}
int _write(int fd, const char *buf, int len) {
  (void)fd;
  console_write(buf, (size_t)len);   /* non-blocking; a full ring drops bytes (see console_dropped) */
  return len;
}
int _read(int fd, char *b, int l) { (void)fd; (void)b; (void)l; return 0; }
int _close(int fd) { (void)fd; return -1; }
int _lseek(int fd, int p, int d) { (void)fd; (void)p; (void)d; return 0; }
int _fstat(int fd, struct stat *st) { (void)fd; st->st_mode = S_IFCHR; return 0; }
int _isatty(int fd) { (void)fd; return 1; }
int _kill(int p, int s) { (void)p; (void)s; errno = EINVAL; return -1; }
int _getpid(void) { return 1; }
void _exit(int s) { (void)s; for (;;) ; }
