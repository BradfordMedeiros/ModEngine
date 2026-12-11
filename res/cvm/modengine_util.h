#ifndef MODENGINE_C_API_UTIL_H
#define MODENGINE_C_API_UTIL_H

typedef __builtin_va_list va_list;

static unsigned long strlen(const char *text) {
  const char *end = text;
  while (*end) {
    ++end;
  }
  return (unsigned long)(end - text);
}

static char *strchr(const char *text, int character) {
  unsigned char target = (unsigned char)character;
  for (;;) {
    unsigned char current = (unsigned char)*text;
    if (current == target) {
      return (char *)text;
    }
    if (!current) {
      return (char *)0;
    }
    ++text;
  }
}

static char *strstr(const char *text, const char *search) {
  if (!*search) {
    return (char *)text;
  }
  for (; *text; ++text) {
    const char *p = text;
    const char *q = search;
    while (*p && *q && *p == *q) {
      ++p;
      ++q;
    }
    if (!*q) {
      return (char *)text;
    }
  }
  return (char *)0;
}

static int strncmp(const char *left, const char *right, unsigned long count) {
  while (count > 0) {
    unsigned char a = (unsigned char)*left++;
    unsigned char b = (unsigned char)*right++;
    if (a != b) {
      return (int)a - (int)b;
    }
    if (a == '\0') {
      return 0;
    }
    --count;
  }
  return 0;
}

static void mod_snprintf_put_char(char *buffer, unsigned long capacity,
                                  unsigned long *written, char value) {
  if (*written + 1 < capacity) {
    buffer[*written] = value;
  }
  ++*written;
}

static void mod_snprintf_put_unsigned(char *buffer, unsigned long capacity,
                                      unsigned long *written,
                                      unsigned int value) {
  char digits[10];
  int count = 0;
  do {
    digits[count++] = (char)('0' + value % 10);
    value /= 10;
  } while (value);
  while (count > 0) {
    mod_snprintf_put_char(buffer, capacity, written, digits[--count]);
  }
}

static void mod_snprintf_put_integer(char *buffer, unsigned long capacity,
                                     unsigned long *written, int value) {
  unsigned int magnitude = (unsigned int)value;
  if (value < 0) {
    mod_snprintf_put_char(buffer, capacity, written, '-');
    magnitude = 0u - magnitude;
  }
  mod_snprintf_put_unsigned(buffer, capacity, written, magnitude);
}

static void mod_snprintf_put_float(char *buffer, unsigned long capacity,
                                   unsigned long *written, double value) {
  if (value != value) {
    mod_snprintf_put_char(buffer, capacity, written, 'n');
    mod_snprintf_put_char(buffer, capacity, written, 'a');
    mod_snprintf_put_char(buffer, capacity, written, 'n');
    return;
  }
  if (value < 0.0) {
    mod_snprintf_put_char(buffer, capacity, written, '-');
    value = -value;
  }
  if (value >= 18446744073709551616.0) {
    const char *overflow = "overflow";
    while (*overflow) {
      mod_snprintf_put_char(buffer, capacity, written, *overflow++);
    }
    return;
  }

  unsigned long long whole = (unsigned long long)value;
  unsigned int fraction =
      (unsigned int)((value - (double)whole) * 1000000.0 + 0.5);
  if (fraction == 1000000) {
    ++whole;
    fraction = 0;
  }

  char digits[20];
  int count = 0;
  do {
    digits[count++] = (char)('0' + whole % 10);
    whole /= 10;
  } while (whole);
  while (count > 0) {
    mod_snprintf_put_char(buffer, capacity, written, digits[--count]);
  }

  mod_snprintf_put_char(buffer, capacity, written, '.');
  unsigned int divisor = 100000;
  while (divisor > 0) {
    mod_snprintf_put_char(buffer, capacity, written,
                          (char)('0' + fraction / divisor % 10));
    divisor /= 10;
  }
}

// Supports %d, %i, %f, %s, %c, and %%.
static int snprintf(char *buffer, unsigned long capacity,
                    const char *format, ...) {
  unsigned long written = 0;
  va_list args;
  __builtin_va_start(args, format);

  while (*format) {
    if (*format != '%') {
      mod_snprintf_put_char(buffer, capacity, &written, *format++);
      continue;
    }

    ++format;
    if (!*format) {
      break;
    }
    if (*format == '%') {
      mod_snprintf_put_char(buffer, capacity, &written, '%');
    } else if (*format == 'd' || *format == 'i') {
      mod_snprintf_put_integer(buffer, capacity, &written,
                               __builtin_va_arg(args, int));
    } else if (*format == 'f') {
      mod_snprintf_put_float(buffer, capacity, &written,
                             __builtin_va_arg(args, double));
    } else if (*format == 'c') {
      mod_snprintf_put_char(buffer, capacity, &written,
                            (char)__builtin_va_arg(args, int));
    } else if (*format == 's') {
      const char *text = __builtin_va_arg(args, const char *);
      if (!text) {
        text = "(null)";
      }
      while (*text) {
        mod_snprintf_put_char(buffer, capacity, &written, *text++);
      }
    }
    ++format;
  }

  if (capacity > 0) {
    buffer[written < capacity ? written : capacity - 1] = '\0';
  }
  __builtin_va_end(args);
  return (int)written;
}

#endif
