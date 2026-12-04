#include "semihost.h"

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

static int semihost_call(int op, void *arg)
{
    register int r0 __asm__("r0") = op;
    register void *r1 __asm__("r1") = arg;
    __asm__ volatile("bkpt 0xab" : "+r"(r0) : "r"(r1) : "memory");
    return r0;
}

void sh_print(const char *msg)
{
    (void)semihost_call(0x04, (void *)msg);
}

void sh_exit(int code)
{

    uint32_t block[2];
    block[0] = 0x20026;
    block[1] = (uint32_t)code;
    (void)semihost_call(0x20, block);

    (void)semihost_call(0x18, (void *)(uintptr_t)(code == 0 ? 0x20026 : 0x20024));

    for (;;) {

    }
}

typedef struct {
    char buf[512];
    size_t len;
} Out;

static void out_ch(Out *o, char c)
{
    if (o->len + 1 < sizeof(o->buf)) {
        o->buf[o->len++] = c;
    }
}

static void out_str(Out *o, const char *s)
{
    while (*s != '\0') {
        out_ch(o, *s++);
    }
}

static void out_padded(Out *o, const char *body, int width, int left, int zero)
{
    int len = 0;
    while (body[len] != '\0') {
        len++;
    }
    int pad = (width > len) ? (width - len) : 0;

    if (!left) {
        for (int i = 0; i < pad; i++) {
            out_ch(o, zero ? '0' : ' ');
        }
    }
    out_str(o, body);
    if (left) {
        for (int i = 0; i < pad; i++) {
            out_ch(o, ' ');
        }
    }
}

static int to_digits(char *dst, long value, int base, int upper)
{
    const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    char tmp[32];
    int n = 0;
    int neg = 0;
    unsigned long v;

    if (value < 0 && base == 10) {
        neg = 1;
        v = (unsigned long)(-(value + 1)) + 1UL;
    } else {
        v = (unsigned long)value;
    }

    if (v == 0) {
        tmp[n++] = '0';
    }
    while (v > 0 && n < (int)sizeof(tmp)) {
        tmp[n++] = digits[v % (unsigned long)base];
        v /= (unsigned long)base;
    }

    int out = 0;
    if (neg) {
        dst[out++] = '-';
    }
    while (n > 0) {
        dst[out++] = tmp[--n];
    }
    dst[out] = '\0';
    return out;
}

void sh_printf(const char *fmt, ...)
{
    Out o;
    o.len = 0;

    va_list ap;
    va_start(ap, fmt);

    for (const char *p = fmt; *p != '\0'; p++) {
        if (*p != '%') {
            out_ch(&o, *p);
            continue;
        }

        p++;
        if (*p == '\0') {
            break;
        }

        int left = 0;
        int zero = 0;
        int width = 0;

        if (*p == '-') {
            left = 1;
            p++;
        }
        if (*p == '0') {
            zero = 1;
            p++;
        }
        while (*p >= '0' && *p <= '9') {
            width = width * 10 + (*p - '0');
            p++;
        }

        char num[40];
        switch (*p) {
        case '%':
            out_ch(&o, '%');
            break;

        case 's': {
            const char *s = va_arg(ap, const char *);
            out_padded(&o, (s != NULL) ? s : "(null)", width, left, 0);
            break;
        }

        case 'c': {
            char tmp[2];
            tmp[0] = (char)va_arg(ap, int);
            tmp[1] = '\0';
            out_padded(&o, tmp, width, left, 0);
            break;
        }

        case 'd': {
            to_digits(num, (long)va_arg(ap, int), 10, 0);
            out_padded(&o, num, width, left, zero);
            break;
        }

        case 'u': {
            to_digits(num, (long)va_arg(ap, unsigned int), 10, 0);
            out_padded(&o, num, width, left, zero);
            break;
        }

        case 'l': {

            p++;
            if (*p == 'd') {
                to_digits(num, va_arg(ap, long), 10, 0);
            } else if (*p == 'u') {
                to_digits(num, (long)va_arg(ap, unsigned long), 10, 0);
            } else if (*p == 'x') {
                to_digits(num, (long)va_arg(ap, unsigned long), 16, 0);
            } else {
                p--;
                to_digits(num, va_arg(ap, long), 10, 0);
            }
            out_padded(&o, num, width, left, zero);
            break;
        }

        case 'x': {
            to_digits(num, (long)va_arg(ap, unsigned int), 16, 0);
            out_padded(&o, num, width, left, zero);
            break;
        }

        default:
            out_ch(&o, '%');
            out_ch(&o, *p);
            break;
        }
    }

    va_end(ap);
    out_ch(&o, '\0');
    sh_print(o.buf);
}
