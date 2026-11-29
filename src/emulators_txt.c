#include "emulators_txt.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>

#include "ff.h"

/*
 * The file is read from the card each time a row is asked for: no row is kept
 * in RAM, so the number of rows has no limit and costs no memory (the loader
 * runs on boards without PSRAM too). What is kept: the path, the number of
 * rows, and where the row read last starts, so that reading the rows in order
 * (as the picker builds its list) is a single pass over the file.
 */

#define LINE_MAX_LEN 256

static char     s_path[160];
static int      s_row_count = 0;
static unsigned s_generation = 0;
/* the row read last and the offset of its line, or -1 */
static int      s_cur_row = -1;
static FSIZE_t  s_cur_ofs = 0;

static void trim(char *s)
{
    char *p = s;
    while (*p && isspace((unsigned char)*p)) p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    size_t n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1])) s[--n] = '\0';
}

static void copy_field(char *dst, size_t cap, const char *src)
{
    if (!dst || cap == 0) return;
    size_t n = strlen(src);
    if (n >= cap) n = cap - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
    trim(dst);
}

typedef struct {
    char *prog_name;    size_t prog_sz;
    char *image_key;    size_t key_sz;
    char *display_name; size_t name_sz;
    char *aux_uf2;      size_t aux_sz;
} fields_t;

static void clear_fields(const fields_t *f)
{
    if (f->prog_name && f->prog_sz)    f->prog_name[0]    = '\0';
    if (f->image_key && f->key_sz)     f->image_key[0]    = '\0';
    if (f->display_name && f->name_sz) f->display_name[0] = '\0';
    if (f->aux_uf2 && f->aux_sz)       f->aux_uf2[0]      = '\0';
}

/* One line: true when it is a row (and its fields are written to f, which may
 * be NULL to only check). `line` is modified. */
static bool parse_line(char *line, const fields_t *f)
{
    trim(line);
    if (line[0] == '\0' || line[0] == '#') return false;

    char *s1 = strchr(line, ';');
    if (!s1) return false;
    *s1++ = '\0';
    char *s2 = strchr(s1, ';');
    if (!s2) return false;
    *s2++ = '\0';

    /* Optional 4th field: aux_uf2. */
    char *s3 = strchr(s2, ';');
    if (s3) *s3++ = '\0';

    char prog[64];
    copy_field(prog, sizeof(prog), line);
    if (!prog[0]) return false;
    if (f) {
        copy_field(f->prog_name,    f->prog_sz, prog);
        copy_field(f->image_key,    f->key_sz,  s1);
        copy_field(f->display_name, f->name_sz, s2);
        copy_field(f->aux_uf2,      f->aux_sz,  s3 ? s3 : "");
    }
    return true;
}

bool emulators_txt_load(const char *path)
{
    s_row_count = 0;
    s_cur_row = -1;
    s_generation++;
    snprintf(s_path, sizeof(s_path), "%s", path);

    FIL fil;
    FRESULT fr = f_open(&fil, path, FA_READ);
    if (fr != FR_OK) {
        printf("[bootLoader] emulators_txt: cannot open %s (fr=%d)\n", path, fr);
        s_path[0] = '\0';
        return false;
    }

    char line[LINE_MAX_LEN];
    while (f_gets(line, sizeof(line), &fil)) {
        if (parse_line(line, NULL)) s_row_count++;
    }
    f_close(&fil);

    printf("[bootLoader] emulators_txt: %d row(s) in %s\n", s_row_count, path);
    return s_row_count > 0;
}

int emulators_txt_count(void) { return s_row_count; }

unsigned emulators_txt_generation(void) { return s_generation; }

bool emulators_txt_row(int i, uint32_t *line_ofs,
                       char *prog_name, size_t prog_sz,
                       char *image_key, size_t key_sz,
                       char *display_name, size_t name_sz,
                       char *aux_uf2, size_t aux_sz)
{
    const fields_t f = {prog_name, prog_sz, image_key, key_sz, display_name, name_sz, aux_uf2, aux_sz};
    clear_fields(&f);
    if (i < 0 || i >= s_row_count || !s_path[0]) return false;

    FIL fil;
    if (f_open(&fil, s_path, FA_READ) != FR_OK) return false;
    /* from the row read last when this one is not before it, else from the
     * top */
    int r = 0;
    if (s_cur_row >= 0 && i >= s_cur_row && f_lseek(&fil, s_cur_ofs) == FR_OK) {
        r = s_cur_row;
    }
    char line[LINE_MAX_LEN];
    bool found = false;
    for (;;) {
        const FSIZE_t ofs = f_tell(&fil);
        if (!f_gets(line, sizeof(line), &fil)) break;
        if (!parse_line(line, r == i ? &f : NULL)) continue;
        if (r == i) {
            s_cur_row = i;
            s_cur_ofs = ofs;
            if (line_ofs) *line_ofs = (uint32_t)ofs;
            found = true;
            break;
        }
        r++;
    }
    f_close(&fil);
    return found;
}

bool emulators_txt_row_at(uint32_t line_ofs,
                          char *image_key, size_t key_sz,
                          char *display_name, size_t name_sz,
                          char *aux_uf2, size_t aux_sz)
{
    const fields_t f = {NULL, 0, image_key, key_sz, display_name, name_sz, aux_uf2, aux_sz};
    clear_fields(&f);
    if (!s_path[0]) return false;

    FIL fil;
    if (f_open(&fil, s_path, FA_READ) != FR_OK) return false;
    char line[LINE_MAX_LEN];
    const bool ok = f_lseek(&fil, line_ofs) == FR_OK && f_gets(line, sizeof(line), &fil) && parse_line(line, &f);
    f_close(&fil);
    return ok;
}

bool emulators_txt_lookup(const char *prog_name,
                          char *image_key, size_t key_sz,
                          char *display_name, size_t name_sz,
                          char *aux_uf2, size_t aux_sz)
{
    const fields_t none = {NULL, 0, image_key, key_sz, display_name, name_sz, aux_uf2, aux_sz};
    clear_fields(&none);
    if (!prog_name || !*prog_name || !s_path[0]) return false;

    FIL fil;
    if (f_open(&fil, s_path, FA_READ) != FR_OK) return false;
    char line[LINE_MAX_LEN];
    char prog[64];
    const fields_t f = {prog, sizeof(prog), image_key, key_sz, display_name, name_sz, aux_uf2, aux_sz};
    bool found = false;
    while (f_gets(line, sizeof(line), &fil)) {
        if (parse_line(line, &f) && strcasecmp(prog, prog_name) == 0) {
            found = true;
            break;
        }
    }
    f_close(&fil);
    if (!found) clear_fields(&none);
    return found;
}
