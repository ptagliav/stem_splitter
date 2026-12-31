#ifndef COMPAT_GLIB_H
#define COMPAT_GLIB_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdbool.h>
#include <ctype.h>
#include <sys/stat.h>

typedef char gchar;
typedef int gint;
typedef bool gboolean;
typedef void* gpointer;
#ifndef TRUE
#define TRUE 1
#define FALSE 0
#endif

#define g_malloc malloc
#define g_malloc0(sz) calloc(1, (sz))
#define g_free free
#define g_strdup strdup
#define g_new0(type, count) ((type*)calloc((count), sizeof(type)))

typedef struct {
    char *str;
    size_t len;
    size_t cap;
} GString;

static inline GString* g_string_new(const char *init) {
    GString *s = (GString*)calloc(1, sizeof(GString));
    size_t l = init ? strlen(init) : 0;
    s->cap = l + 256;
    s->str = (char*)malloc(s->cap);
    if (init) memcpy(s->str, init, l);
    s->str[l] = '\0';
    s->len = l;
    return s;
}

static inline void g_string_append_printf(GString *s, const char *fmt, ...) {
    va_list ap, ap2;
    va_start(ap, fmt);
    va_copy(ap2, ap);
    int n = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    if (n > 0) {
        if (s->len + n + 1 > s->cap) {
            s->cap = (s->len + n + 1) * 2;
            s->str = (char*)realloc(s->str, s->cap);
        }
        vsnprintf(s->str + s->len, n + 1, fmt, ap2);
        s->len += n;
    }
    va_end(ap2);
}

static inline gchar* g_string_free(GString *s, gboolean free_segment) {
    if (!s) return NULL;
    gchar *ret = NULL;
    if (free_segment) free(s->str);
    else ret = s->str;
    free(s);
    return ret;
}

static inline gchar* g_strstrip(gchar *str) {
    if (!str) return NULL;
    char *start = str;
    while (*start && isspace((unsigned char)*start)) start++;
    size_t len = strlen(start);
    while (len > 0 && isspace((unsigned char)start[len - 1])) len--;
    memmove(str, start, len);
    str[len] = '\0';
    return str;
}

static inline gchar** g_strsplit(const gchar *string, const gchar *delimiter, gint max_tokens) {
    (void)max_tokens;
    if (!string) return NULL;
    size_t cap = 32, count = 0;
    gchar **res = (gchar**)calloc(cap, sizeof(gchar*));
    char *copy = strdup(string);
    char *tok = strtok(copy, delimiter);
    while (tok) {
        if (count + 2 >= cap) {
            cap *= 2;
            res = (gchar**)realloc(res, cap * sizeof(gchar*));
        }
        res[count++] = strdup(tok);
        tok = strtok(NULL, delimiter);
    }
    res[count] = NULL;
    free(copy);
    return res;
}

static inline void g_strfreev(gchar **str_array) {
    if (!str_array) return;
    for (size_t i = 0; str_array[i]; i++) free(str_array[i]);
    free(str_array);
}

static inline gchar* g_utf8_make_valid(const gchar *str, ssize_t len) {
    (void)len;
    return str ? strdup(str) : strdup("");
}

static inline gboolean g_file_get_contents(const gchar *filename, gchar **contents, size_t *length, void **error) {
    (void)error;
    FILE *f = fopen(filename, "rb");
    if (!f) return FALSE;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz < 0) { fclose(f); return FALSE; }
    char *buf = (char*)malloc((size_t)sz + 1);
    size_t rd = fread(buf, 1, (size_t)sz, f);
    buf[rd] = '\0';
    fclose(f);
    if (contents) *contents = buf;
    else free(buf);
    if (length) *length = rd;
    return TRUE;
}

static inline gboolean g_file_set_contents(const gchar *filename, const gchar *contents, ssize_t length, void **error) {
    (void)error;
    FILE *f = fopen(filename, "wb");
    if (!f) return FALSE;
    size_t len = (length < 0) ? strlen(contents) : (size_t)length;
    size_t wr = fwrite(contents, 1, len, f);
    fclose(f);
    return wr == len;
}

static inline int g_mkdir_with_parents(const gchar *pathname, int mode) {
    char tmp[1024];
    snprintf(tmp, sizeof(tmp), "%s", pathname);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            mkdir(tmp, (mode_t)mode);
            *p = '/';
        }
    }
    return mkdir(tmp, (mode_t)mode);
}

static inline const gchar* g_get_user_config_dir(void) {
    return "/data/local/tmp";
}

static inline const gchar* const* g_get_language_names(void) {
    static const gchar *langs[] = {"it", "en", NULL};
    return langs;
}

#endif

#include <pthread.h>
typedef void* (*GThreadFunc)(void *data);
typedef gboolean (*GSourceFunc)(gpointer user_data);
typedef void (*GDestroyNotify)(gpointer data);
typedef void* GThread;
#define G_PRIORITY_HIGH_IDLE 100
#define G_SOURCE_REMOVE FALSE

static inline GThread* g_thread_new(const char *name, GThreadFunc func, gpointer data) {
    (void)name;
    pthread_t th;
    if (pthread_create(&th, NULL, func, data) == 0) {
        pthread_detach(th);
    }
    return NULL;
}

static inline unsigned int g_idle_add_full(int priority, GSourceFunc function, gpointer data, GDestroyNotify notify) {
    (void)priority;
    if (function) function(data);
    if (notify) notify(data);
    return 1;
}

static inline void g_main_context_wakeup(void *ctx) {
    (void)ctx;
}
