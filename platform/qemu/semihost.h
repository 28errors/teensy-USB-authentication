#ifndef KEY_SEMIHOST_H
#define KEY_SEMIHOST_H

void sh_print(const char *msg);

void sh_exit(int code) __attribute__((noreturn));

void sh_printf(const char *fmt, ...);

#endif
