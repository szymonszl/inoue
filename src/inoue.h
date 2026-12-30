#ifndef _INOUE_H
#define _INOUE_H

#include <string.h>
#include <time.h>
typedef struct buffer buffer;
struct json_object_s; // silence a warning

#ifndef INOUE_VER
#define INOUE_VER "v?"
#endif

#ifndef INOUE_API_BASE
#define INOUE_API_BASE "https://inoue.szy.lol"
#endif

enum log_level {
	LOG_INFO,
	LOG_WARN,
	LOG_ERR,
};
extern enum log_level log_maxseen;
#ifdef __GNUC__
#define LOGFMT(__x, __y) __attribute__ ((format (printf, __x, __y)))
#else
#define LOGFMT(__x, __y)
#endif
void log_(enum log_level, const char *, ...) LOGFMT(2, 3);
void logS(const char *, ...) LOGFMT(1, 2);
#undef LOGFMT
#define logI(...) log_(LOG_INFO, __VA_ARGS__)
#define logW(...) log_(LOG_WARN, __VA_ARGS__)
#define logE(...) log_(LOG_ERR, __VA_ARGS__)
extern int opt_quiet;
extern int total_dl;
extern char *update;
extern char *apikey;

void loadcfg(const char *);

const char *resolve_username(const char *);
int keycheck(void);

struct json_value_s *json_getpath(struct json_object_s *, const char *);
const char *json_getstring(struct json_object_s *, const char *, int);
double json_getdouble(struct json_object_s *, const char *, double);
struct json_object_s *json_get_api_data(struct json_value_s *);
int parse_ts(struct tm *, const char *);
int endswith(const char *, const char *);
int ensure_dir(const char *);
char *getcwd_(void);

void download_leaderboard(const char *, const char *, const char *, const char *);
enum dlresult {
	DL_ERR,
	DL_OK,
	DL_GONE,
	DL_EXISTS,
};
enum dlresult download_game(struct json_object_s *, const char *, const char *);

buffer *buffer_new(void);
void buffer_free(buffer *b);
size_t buffer_appendbytes(buffer *b, const char *data, size_t length);
size_t buffer_appendstr(buffer *b, const char *str);
size_t buffer_appendchar(buffer *b, char c);
const char *buffer_str(buffer *b);
size_t buffer_strlen(buffer *b);
void buffer_truncate(buffer *b);
int buffer_save(buffer *b, FILE *f);
void buffer_load(buffer *b, FILE *f);

int http_init(void);
int http_get_raw(const char *, buffer *, long *);
int http_get(const char *, buffer *, long *);
void http_deinit(void);

#endif