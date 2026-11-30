#include "memfs.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

typedef enum {
    MEM_KIND_STDIN = 0,
    MEM_KIND_DIAG = 1,
    MEM_KIND_READ_FILE = 2,
    MEM_KIND_OUTPUT_FILE = 3
} MemStreamKind;

struct AbcmidiMemFile {
    MemStreamKind kind;
    const unsigned char* read_data;
    size_t read_len;
    size_t pos;
    int eof;
    int closed;
};

typedef struct {
    char* name;
    unsigned char* data;
    size_t len;
    int is_main;
    int opened_once;
} MemInputEntry;

typedef struct {
    MemInputEntry* files;
    size_t file_count;
    size_t file_cap;
    size_t total_input_bytes;

    char* main_input_name;
    char* output_name;

    unsigned char* output_buf;
    size_t output_len;
    size_t output_cap;

    size_t max_output_bytes;
    size_t max_stderr_bytes;
    size_t stderr_written;

    unsigned long flags;
    int emit_real_stderr;
    int running_framed;
    int finalized;

    AbcmidiMemFile stdin_stream;
    AbcmidiMemFile stdout_stream;
    AbcmidiMemFile stderr_stream;
} MemFsState;

static MemFsState g_memfs = {
    NULL,
    0,
    0,
    0,
    NULL,
    NULL,
    NULL,
    0,
    0,
    ABCMIDI_MEMFS_MAX_OUTPUT_BYTES,
    ABCMIDI_MEMFS_MAX_STDERR_BYTES,
    0,
    0,
    1,
    0,
    0,
    {MEM_KIND_STDIN, NULL, 0, 0, 0, 0},
    {MEM_KIND_DIAG, NULL, 0, 0, 0, 0},
    {MEM_KIND_DIAG, NULL, 0, 0, 0, 0},
};

static char* memfs_strdup(const char* s) {
    size_t n;
    char* copy;
    if (s == NULL) {
        return NULL;
    }
    n = strlen(s);
    copy = (char*)malloc(n + 1);
    if (copy == NULL) {
        return NULL;
    }
    memcpy(copy, s, n + 1);
    return copy;
}

static uint32_t read_be32(const unsigned char* p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) |
           (uint32_t)p[3];
}

static void write_be32(unsigned char* p, uint32_t v) {
    p[0] = (unsigned char)((v >> 24) & 0xFFu);
    p[1] = (unsigned char)((v >> 16) & 0xFFu);
    p[2] = (unsigned char)((v >> 8) & 0xFFu);
    p[3] = (unsigned char)(v & 0xFFu);
}

static void write_stderr_capped(const char* data, size_t len) {
    size_t remaining;
    size_t to_write;
    if (data == NULL || len == 0) {
        return;
    }
    if (g_memfs.stderr_written >= g_memfs.max_stderr_bytes) {
        g_memfs.flags |= ABCMIDI_MEMFS_FLAG_STDERR_TRUNCATED;
        return;
    }
    remaining = g_memfs.max_stderr_bytes - g_memfs.stderr_written;
    if (len > remaining) {
        to_write = remaining;
        g_memfs.flags |= ABCMIDI_MEMFS_FLAG_STDERR_TRUNCATED;
    } else {
        to_write = len;
    }
    if (g_memfs.emit_real_stderr && to_write > 0) {
        (void)fwrite(data, 1, to_write, stderr);
    }
    g_memfs.stderr_written += to_write;
}

static int ensure_output_capacity(size_t needed) {
    size_t new_cap;
    unsigned char* next;
    if (needed > g_memfs.max_output_bytes) {
        g_memfs.flags |= ABCMIDI_MEMFS_FLAG_OUTPUT_TRUNCATED;
        return -1;
    }
    if (needed <= g_memfs.output_cap) {
        return 0;
    }
    new_cap = g_memfs.output_cap == 0 ? 4096u : g_memfs.output_cap;
    while (new_cap < needed) {
        if (new_cap > g_memfs.max_output_bytes / 2u) {
            new_cap = g_memfs.max_output_bytes;
            break;
        }
        new_cap *= 2u;
    }
    if (new_cap < needed) {
        new_cap = needed;
    }
    next = (unsigned char*)realloc(g_memfs.output_buf, new_cap);
    if (next == NULL) {
        return -1;
    }
    g_memfs.output_buf = next;
    g_memfs.output_cap = new_cap;
    return 0;
}

static int write_output_bytes(AbcmidiMemFile* stream, const unsigned char* data, size_t len) {
    size_t end_pos;
    if (stream == NULL || stream->kind != MEM_KIND_OUTPUT_FILE || stream->closed) {
        return -1;
    }
    if (len == 0) {
        return 0;
    }
    if (len > g_memfs.max_output_bytes || stream->pos > g_memfs.max_output_bytes - len) {
        g_memfs.flags |= ABCMIDI_MEMFS_FLAG_OUTPUT_TRUNCATED;
        return -1;
    }
    end_pos = stream->pos + len;
    if (ensure_output_capacity(end_pos) != 0) {
        return -1;
    }
    if (stream->pos > g_memfs.output_len) {
        memset(g_memfs.output_buf + g_memfs.output_len, 0, stream->pos - g_memfs.output_len);
    }
    memcpy(g_memfs.output_buf + stream->pos, data, len);
    stream->pos = end_pos;
    if (end_pos > g_memfs.output_len) {
        g_memfs.output_len = end_pos;
    }
    return 0;
}

static int write_all_stdout(const unsigned char* data, size_t len) {
    size_t written = 0;
    while (written < len) {
        size_t n = fwrite(data + written, 1, len - written, stdout);
        if (n == 0) {
            return -1;
        }
        written += n;
    }
    return 0;
}

static void memfs_emit_response_frame(int status) {
    unsigned char header[20];
    uint32_t payload_len;
    if (g_memfs.finalized) {
        return;
    }
    g_memfs.finalized = 1;
    if (g_memfs.emit_real_stderr) {
        (void)fflush(stderr);
    }
    if (!g_memfs.running_framed) {
        return;
    }
    payload_len = g_memfs.output_len <= UINT32_MAX ? (uint32_t)g_memfs.output_len : UINT32_MAX;
    write_be32(header + 0, (uint32_t)ABCMIDI_MEMFS_RESP_MAGIC);
    write_be32(header + 4, (uint32_t)ABCMIDI_MEMFS_VERSION);
    write_be32(header + 8, (uint32_t)g_memfs.flags);
    write_be32(header + 12, (uint32_t)(int32_t)status);
    write_be32(header + 16, payload_len);
    (void)write_all_stdout(header, sizeof(header));
    if (payload_len > 0 && g_memfs.output_buf != NULL) {
        (void)write_all_stdout(g_memfs.output_buf, payload_len);
    }
    (void)fflush(stdout);
}

void abcmidi_memfs_free_all(void) {
    size_t i;
    for (i = 0; i < g_memfs.file_count; ++i) {
        free(g_memfs.files[i].name);
        free(g_memfs.files[i].data);
    }
    free(g_memfs.files);
    free(g_memfs.main_input_name);
    free(g_memfs.output_name);
    free(g_memfs.output_buf);

    g_memfs.files = NULL;
    g_memfs.file_count = 0;
    g_memfs.file_cap = 0;
    g_memfs.total_input_bytes = 0;
    g_memfs.main_input_name = NULL;
    g_memfs.output_name = NULL;
    g_memfs.output_buf = NULL;
    g_memfs.output_len = 0;
    g_memfs.output_cap = 0;
    g_memfs.stderr_written = 0;
    g_memfs.flags = 0;
    g_memfs.running_framed = 0;
    g_memfs.finalized = 0;

    g_memfs.stdin_stream.read_data = NULL;
    g_memfs.stdin_stream.read_len = 0;
    g_memfs.stdin_stream.pos = 0;
    g_memfs.stdin_stream.eof = 0;
    g_memfs.stdin_stream.closed = 0;
}

void abcmidi_memfs_reset(const char* main_input_name, const char* output_name) {
    abcmidi_memfs_free_all();
    g_memfs.max_output_bytes = ABCMIDI_MEMFS_MAX_OUTPUT_BYTES;
    g_memfs.max_stderr_bytes = ABCMIDI_MEMFS_MAX_STDERR_BYTES;
    g_memfs.emit_real_stderr = 1;
    g_memfs.main_input_name = memfs_strdup(main_input_name);
    g_memfs.output_name = memfs_strdup(output_name);
}

void abcmidi_memfs_set_caps(size_t max_output_bytes, size_t max_stderr_bytes) {
    g_memfs.max_output_bytes = max_output_bytes;
    g_memfs.max_stderr_bytes = max_stderr_bytes;
}

void abcmidi_memfs_set_stderr_sink(int enable_real_stderr) {
    g_memfs.emit_real_stderr = enable_real_stderr ? 1 : 0;
}

int abcmidi_memfs_add_input(const char* name, const unsigned char* data, size_t len) {
    size_t name_len;
    size_t i;
    MemInputEntry* next_files;
    unsigned char* copy;
    char* name_copy;

    if (name == NULL) {
        return -1;
    }
    name_len = strlen(name);
    if (name_len == 0 || name_len > ABCMIDI_MEMFS_MAX_NAME_LEN) {
        return -1;
    }
    if (g_memfs.file_count >= ABCMIDI_MEMFS_MAX_FILES) {
        return -1;
    }
    if (len > ABCMIDI_MEMFS_MAX_INPUT_BYTES ||
        g_memfs.total_input_bytes > ABCMIDI_MEMFS_MAX_INPUT_BYTES - len) {
        return -1;
    }
    for (i = 0; i < g_memfs.file_count; ++i) {
        if (strcmp(g_memfs.files[i].name, name) == 0) {
            return -1;
        }
    }
    if (g_memfs.file_count == g_memfs.file_cap) {
        size_t new_cap = g_memfs.file_cap == 0 ? 8u : g_memfs.file_cap * 2u;
        next_files = (MemInputEntry*)realloc(g_memfs.files, new_cap * sizeof(MemInputEntry));
        if (next_files == NULL) {
            return -1;
        }
        g_memfs.files = next_files;
        g_memfs.file_cap = new_cap;
    }
    name_copy = memfs_strdup(name);
    if (name_copy == NULL) {
        return -1;
    }
    /* Allocate +1 byte for trailing NUL so string-based helpers never over-read. */
    copy = (unsigned char*)malloc(len + 1u);
    if (copy == NULL) {
        free(name_copy);
        return -1;
    }
    if (len > 0 && data != NULL) {
        memcpy(copy, data, len);
    }
    copy[len] = '\0';

    {
        MemInputEntry* entry = &g_memfs.files[g_memfs.file_count++];
        entry->name = name_copy;
        entry->data = copy;
        entry->len = len;
        entry->is_main =
            (g_memfs.main_input_name != NULL && strcmp(name_copy, g_memfs.main_input_name) == 0)
                ? 1
                : 0;
        entry->opened_once = 0;
        g_memfs.total_input_bytes += len;
        if (entry->is_main) {
            g_memfs.stdin_stream.read_data = entry->data;
            g_memfs.stdin_stream.read_len = entry->len;
            g_memfs.stdin_stream.pos = 0;
            g_memfs.stdin_stream.eof = 0;
        }
    }
    return 0;
}

int abcmidi_memfs_load_request(const unsigned char* buf, size_t len) {
    uint32_t magic;
    uint32_t version;
    uint32_t file_count;
    size_t offset = 12u;
    uint32_t i;

    if (buf == NULL || len < 12u) {
        return -1;
    }
    magic = read_be32(buf + 0);
    version = read_be32(buf + 4);
    file_count = read_be32(buf + 8);
    if (magic != (uint32_t)ABCMIDI_MEMFS_REQ_MAGIC || version != (uint32_t)ABCMIDI_MEMFS_VERSION ||
        file_count > (uint32_t)ABCMIDI_MEMFS_MAX_FILES) {
        return -1;
    }
    for (i = 0; i < file_count; ++i) {
        uint32_t name_len;
        uint32_t data_len;
        char name_buf[ABCMIDI_MEMFS_MAX_NAME_LEN + 1u];
        size_t j;

        if (len - offset < 8u) {
            return -1;
        }
        name_len = read_be32(buf + offset);
        data_len = read_be32(buf + offset + 4u);
        offset += 8u;

        if (name_len == 0 || name_len > ABCMIDI_MEMFS_MAX_NAME_LEN) {
            return -1;
        }
        if (len - offset < (size_t)name_len) {
            return -1;
        }
        for (j = 0; j < (size_t)name_len; ++j) {
            if (buf[offset + j] == '\0') {
                return -1;
            }
        }
        memcpy(name_buf, buf + offset, name_len);
        name_buf[name_len] = '\0';
        offset += name_len;

        if (len - offset < (size_t)data_len) {
            return -1;
        }
        if (abcmidi_memfs_add_input(name_buf, buf + offset, data_len) != 0) {
            return -1;
        }
        offset += data_len;
    }
    if (offset != len) {
        return -1;
    }
    return 0;
}

static unsigned char* read_all_stdin(size_t* out_len) {
    /* Allow header + metadata overhead above pure file payload cap. */
    const size_t max_frame = ABCMIDI_MEMFS_MAX_INPUT_BYTES + (256u * 1024u);
    size_t cap = 4096u;
    size_t len = 0;
    unsigned char* buf = (unsigned char*)malloc(cap);
    if (buf == NULL) {
        return NULL;
    }
    for (;;) {
        size_t space;
        size_t n;
        if (len == cap) {
            size_t next_cap;
            unsigned char* next_buf;
            if (cap >= max_frame) {
                free(buf);
                return NULL;
            }
            next_cap = cap * 2u;
            if (next_cap > max_frame) {
                next_cap = max_frame;
            }
            next_buf = (unsigned char*)realloc(buf, next_cap);
            if (next_buf == NULL) {
                free(buf);
                return NULL;
            }
            buf = next_buf;
            cap = next_cap;
        }
        space = cap - len;
        n = fread(buf + len, 1, space, stdin);
        len += n;
        if (n < space) {
            if (ferror(stdin)) {
                free(buf);
                return NULL;
            }
            break;
        }
    }
    *out_len = len;
    return buf;
}

const unsigned char* abcmidi_memfs_output_data(size_t* out_len) {
    if (out_len != NULL) {
        *out_len = g_memfs.output_len;
    }
    return g_memfs.output_buf;
}

unsigned long abcmidi_memfs_flags(void) { return g_memfs.flags; }

size_t abcmidi_memfs_stderr_written(void) { return g_memfs.stderr_written; }

int abcmidi_memfs_run(
    int argc,
    char** argv,
    const char* main_input_name,
    const char* output_name,
    int (*real_main)(int, char**)
) {
    unsigned char* req_buf = NULL;
    size_t req_len = 0;
    int rc;

#ifdef _WIN32
    (void)_setmode(_fileno(stdin), _O_BINARY);
    (void)_setmode(_fileno(stdout), _O_BINARY);
#endif

    abcmidi_memfs_reset(main_input_name, output_name);
    g_memfs.running_framed = 1;

    req_buf = read_all_stdin(&req_len);
    if (req_buf == NULL || abcmidi_memfs_load_request(req_buf, req_len) != 0) {
        free(req_buf);
        write_stderr_capped("symusic-abc memfs: invalid or oversized stdin request frame\n", 58u);
        memfs_emit_response_frame(2);
        abcmidi_memfs_free_all();
        return 2;
    }
    free(req_buf);

    rc = real_main(argc, argv);
    memfs_emit_response_frame(rc);
    abcmidi_memfs_free_all();
    return rc;
}

/* ========================================================================= */
/* Remapped stdio implementation                                             */
/* ========================================================================= */

AbcmidiMemFile* abcmidi_mem_stdin(void) { return &g_memfs.stdin_stream; }

AbcmidiMemFile* abcmidi_mem_stdout(void) { return &g_memfs.stdout_stream; }

AbcmidiMemFile* abcmidi_mem_stderr(void) { return &g_memfs.stderr_stream; }

AbcmidiMemFile* abcmidi_mem_fopen(const char* path, const char* mode) {
    size_t i;
    int want_read;
    int want_write;

    if (path == NULL || mode == NULL || path[0] == '\0' || mode[0] == '\0') {
        return NULL;
    }
    /* Reject update/append modes; abcmidi only needs pure read or pure write. */
    if (strchr(mode, '+') != NULL || strchr(mode, 'a') != NULL) {
        return NULL;
    }
    want_read = (mode[0] == 'r');
    want_write = (mode[0] == 'w');
    if (!want_read && !want_write) {
        return NULL;
    }

    if (want_read) {
        for (i = 0; i < g_memfs.file_count; ++i) {
            if (strcmp(g_memfs.files[i].name, path) == 0) {
                AbcmidiMemFile* handle;
                /* Allow opening the primary input only once so user directives
                   cannot self-include the primary file. */
                if (g_memfs.files[i].is_main && g_memfs.files[i].opened_once) {
                    return NULL;
                }
                handle = (AbcmidiMemFile*)calloc(1u, sizeof(AbcmidiMemFile));
                if (handle == NULL) {
                    return NULL;
                }
                g_memfs.files[i].opened_once = 1;
                handle->kind = MEM_KIND_READ_FILE;
                handle->read_data = g_memfs.files[i].data;
                handle->read_len = g_memfs.files[i].len;
                handle->pos = 0;
                handle->eof = 0;
                handle->closed = 0;
                return handle;
            }
        }
        return NULL;
    }

    /* Write mode: permit ONLY the designated virtual output name. */
    if (g_memfs.output_name != NULL && strcmp(g_memfs.output_name, path) == 0) {
        AbcmidiMemFile* handle = (AbcmidiMemFile*)calloc(1u, sizeof(AbcmidiMemFile));
        if (handle == NULL) {
            return NULL;
        }
        g_memfs.output_len = 0;
        g_memfs.flags |= ABCMIDI_MEMFS_FLAG_OUTPUT_OPENED;
        g_memfs.flags &= ~(ABCMIDI_MEMFS_FLAG_OUTPUT_CLOSED | ABCMIDI_MEMFS_FLAG_OUTPUT_TRUNCATED);
        handle->kind = MEM_KIND_OUTPUT_FILE;
        handle->pos = 0;
        handle->eof = 0;
        handle->closed = 0;
        return handle;
    }

    /* Deny all other writes (e.g. barloc.txt, abcmid.txt, arbitrary paths). */
    return NULL;
}

int abcmidi_mem_fclose(AbcmidiMemFile* stream) {
    if (stream == NULL) {
        return EOF;
    }
    if (stream == &g_memfs.stdin_stream || stream == &g_memfs.stdout_stream ||
        stream == &g_memfs.stderr_stream) {
        return 0;
    }
    if (stream->kind == MEM_KIND_OUTPUT_FILE && !stream->closed) {
        stream->closed = 1;
        g_memfs.flags |= ABCMIDI_MEMFS_FLAG_OUTPUT_CLOSED;
    }
    free(stream);
    return 0;
}

int abcmidi_mem_fseek(AbcmidiMemFile* stream, long offset, int whence) {
    size_t base;
    size_t limit;
    int64_t target;

    if (stream == NULL || stream->closed) {
        return -1;
    }
    if (stream->kind == MEM_KIND_READ_FILE || stream->kind == MEM_KIND_STDIN) {
        limit = stream->read_len;
    } else if (stream->kind == MEM_KIND_OUTPUT_FILE) {
        limit = g_memfs.output_len;
    } else {
        return -1;
    }

    if (whence == SEEK_SET) {
        base = 0;
    } else if (whence == SEEK_CUR) {
        base = stream->pos;
    } else if (whence == SEEK_END) {
        base = limit;
    } else {
        return -1;
    }

    if (base > (size_t)INT64_MAX) {
        return -1;
    }
    target = (int64_t)base + (int64_t)offset;
    if (target < 0 || (uint64_t)target > (uint64_t)SIZE_MAX) {
        return -1;
    }
    if (stream->kind == MEM_KIND_OUTPUT_FILE && (size_t)target > g_memfs.max_output_bytes) {
        return -1;
    }
    stream->pos = (size_t)target;
    stream->eof = 0;
    return 0;
}

long abcmidi_mem_ftell(AbcmidiMemFile* stream) {
    if (stream == NULL || stream->closed) {
        return -1L;
    }
    if (stream->kind != MEM_KIND_READ_FILE && stream->kind != MEM_KIND_STDIN &&
        stream->kind != MEM_KIND_OUTPUT_FILE) {
        return -1L;
    }
    if (stream->pos > (size_t)LONG_MAX) {
        return -1L;
    }
    return (long)stream->pos;
}

int abcmidi_mem_feof(AbcmidiMemFile* stream) {
    if (stream == NULL) {
        return 1;
    }
    return stream->eof ? 1 : 0;
}

int abcmidi_mem_getc(AbcmidiMemFile* stream) {
    if (stream == NULL || stream->closed ||
        (stream->kind != MEM_KIND_READ_FILE && stream->kind != MEM_KIND_STDIN)) {
        return EOF;
    }
    if (stream->pos >= stream->read_len) {
        stream->eof = 1;
        return EOF;
    }
    return (int)stream->read_data[stream->pos++];
}

int abcmidi_mem_putc(int ch, AbcmidiMemFile* stream) {
    unsigned char byte;
    if (stream == NULL || stream->closed) {
        return EOF;
    }
    byte = (unsigned char)ch;
    if (stream->kind == MEM_KIND_DIAG) {
        write_stderr_capped((const char*)&byte, 1u);
        return (int)byte;
    }
    if (stream->kind == MEM_KIND_OUTPUT_FILE) {
        if (write_output_bytes(stream, &byte, 1u) != 0) {
            return EOF;
        }
        return (int)byte;
    }
    return EOF;
}

char* abcmidi_mem_fgets(char* buf, int size, AbcmidiMemFile* stream) {
    int written = 0;
    if (buf == NULL || size <= 0 || stream == NULL || stream->closed ||
        (stream->kind != MEM_KIND_READ_FILE && stream->kind != MEM_KIND_STDIN)) {
        return NULL;
    }
    if (stream->pos >= stream->read_len) {
        stream->eof = 1;
        return NULL;
    }
    while (written < size - 1 && stream->pos < stream->read_len) {
        unsigned char c = stream->read_data[stream->pos++];
        buf[written++] = (char)c;
        if (c == '\n') {
            break;
        }
    }
    buf[written] = '\0';
    return buf;
}

static void skip_mem_ws(AbcmidiMemFile* s) {
    while (s->pos < s->read_len && isspace((unsigned char)s->read_data[s->pos])) {
        s->pos++;
    }
}

int abcmidi_mem_fscanf(AbcmidiMemFile* stream, const char* fmt, ...) {
    va_list ap;
    int assigned = 0;
    const char* p = fmt;

    if (stream == NULL || fmt == NULL || stream->closed ||
        (stream->kind != MEM_KIND_READ_FILE && stream->kind != MEM_KIND_STDIN)) {
        return EOF;
    }

    va_start(ap, fmt);
    while (*p != '\0') {
        if (isspace((unsigned char)*p)) {
            skip_mem_ws(stream);
            while (isspace((unsigned char)*p)) {
                p++;
            }
            continue;
        }
        if (*p != '%') {
            if (stream->pos >= stream->read_len) {
                stream->eof = 1;
                if (assigned == 0) {
                    va_end(ap);
                    return EOF;
                }
                break;
            }
            if ((char)stream->read_data[stream->pos] != *p) {
                break;
            }
            stream->pos++;
            p++;
            continue;
        }
        p++; /* skip '%' */
        if (*p == '%') {
            if (stream->pos >= stream->read_len) {
                stream->eof = 1;
                if (assigned == 0) {
                    va_end(ap);
                    return EOF;
                }
                break;
            }
            if (stream->read_data[stream->pos] != '%') {
                break;
            }
            stream->pos++;
            p++;
            continue;
        }

        {
            int suppress = 0;
            size_t width = 0;
            int is_long = 0;
            if (*p == '*') {
                suppress = 1;
                p++;
            }
            while (isdigit((unsigned char)*p)) {
                width = width * 10u + (size_t)(*p - '0');
                p++;
            }
            if (*p == 'l') {
                is_long = 1;
                p++;
            }

            if (*p == 's') {
                size_t count = 0;
                char* dst = suppress ? NULL : va_arg(ap, char*);
                skip_mem_ws(stream);
                if (stream->pos >= stream->read_len) {
                    stream->eof = 1;
                    if (assigned == 0) {
                        va_end(ap);
                        return EOF;
                    }
                    break;
                }
                while (stream->pos < stream->read_len &&
                       !isspace((unsigned char)stream->read_data[stream->pos]) &&
                       (width == 0 || count < width)) {
                    if (dst != NULL) {
                        dst[count] = (char)stream->read_data[stream->pos];
                    }
                    count++;
                    stream->pos++;
                }
                if (count == 0) {
                    break;
                }
                if (dst != NULL) {
                    dst[count] = '\0';
                    assigned++;
                }
                p++;
            } else if (*p == 'd' || *p == 'i' || *p == 'u') {
                char spec = *p;
                char tok[128];
                size_t tlen = 0;
                size_t start_pos;
                size_t max_chars = (width > 0 && width < sizeof(tok) - 1u) ? width : sizeof(tok) - 1u;
                char* endptr = NULL;

                skip_mem_ws(stream);
                if (stream->pos >= stream->read_len) {
                    stream->eof = 1;
                    if (assigned == 0) {
                        va_end(ap);
                        return EOF;
                    }
                    break;
                }
                start_pos = stream->pos;
                while (stream->pos < stream->read_len && tlen < max_chars) {
                    unsigned char c = stream->read_data[stream->pos];
                    if (tlen == 0 && (c == '+' || c == '-')) {
                        tok[tlen++] = (char)c;
                        stream->pos++;
                    } else if (isdigit(c)) {
                        tok[tlen++] = (char)c;
                        stream->pos++;
                    } else {
                        break;
                    }
                }
                tok[tlen] = '\0';
                errno = 0;
                if (spec == 'u') {
                    unsigned long val = strtoul(tok, &endptr, 10);
                    if (endptr == tok) {
                        stream->pos = start_pos;
                        break;
                    }
                    stream->pos = start_pos + (size_t)(endptr - tok);
                    if (!suppress) {
                        if (is_long) {
                            *va_arg(ap, unsigned long*) = val;
                        } else {
                            *va_arg(ap, unsigned int*) = (unsigned int)val;
                        }
                        assigned++;
                    }
                } else {
                    long val = strtol(tok, &endptr, spec == 'i' ? 0 : 10);
                    if (endptr == tok) {
                        stream->pos = start_pos;
                        break;
                    }
                    stream->pos = start_pos + (size_t)(endptr - tok);
                    if (!suppress) {
                        if (is_long) {
                            *va_arg(ap, long*) = val;
                        } else {
                            *va_arg(ap, int*) = (int)val;
                        }
                        assigned++;
                    }
                }
                p++;
            } else if (*p == 'f' || *p == 'g' || *p == 'e') {
                char tok[128];
                size_t tlen = 0;
                size_t start_pos;
                size_t max_chars = (width > 0 && width < sizeof(tok) - 1u) ? width : sizeof(tok) - 1u;
                char* endptr = NULL;
                double val;

                skip_mem_ws(stream);
                if (stream->pos >= stream->read_len) {
                    stream->eof = 1;
                    if (assigned == 0) {
                        va_end(ap);
                        return EOF;
                    }
                    break;
                }
                start_pos = stream->pos;
                while (stream->pos < stream->read_len && tlen < max_chars) {
                    unsigned char c = stream->read_data[stream->pos];
                    if (isspace(c)) {
                        break;
                    }
                    tok[tlen++] = (char)c;
                    stream->pos++;
                }
                tok[tlen] = '\0';
                errno = 0;
                val = strtod(tok, &endptr);
                if (endptr == tok) {
                    stream->pos = start_pos;
                    break;
                }
                stream->pos = start_pos + (size_t)(endptr - tok);
                if (!suppress) {
                    if (is_long) {
                        *va_arg(ap, double*) = val;
                    } else {
                        *va_arg(ap, float*) = (float)val;
                    }
                    assigned++;
                }
                p++;
            } else if (*p == 'c') {
                size_t count = width == 0 ? 1u : width;
                char* dst = suppress ? NULL : va_arg(ap, char*);
                size_t k = 0;
                if (stream->pos >= stream->read_len) {
                    stream->eof = 1;
                    if (assigned == 0) {
                        va_end(ap);
                        return EOF;
                    }
                    break;
                }
                while (k < count && stream->pos < stream->read_len) {
                    if (dst != NULL) {
                        dst[k] = (char)stream->read_data[stream->pos];
                    }
                    k++;
                    stream->pos++;
                }
                if (k < count) {
                    stream->eof = 1;
                    break;
                }
                if (dst != NULL) {
                    assigned++;
                }
                p++;
            } else {
                break;
            }
        }
    }
    va_end(ap);
    return assigned;
}

static int memfs_vformat_write(AbcmidiMemFile* stream, const char* fmt, va_list ap) {
    char stack_buf[1024];
    va_list ap_copy;
    int needed;

    if (stream == NULL || fmt == NULL || stream->closed) {
        return -1;
    }

    va_copy(ap_copy, ap);
    needed = vsnprintf(stack_buf, sizeof(stack_buf), fmt, ap_copy);
    va_end(ap_copy);
    if (needed < 0) {
        return -1;
    }

    if ((size_t)needed < sizeof(stack_buf)) {
        if (stream->kind == MEM_KIND_DIAG) {
            write_stderr_capped(stack_buf, (size_t)needed);
            return needed;
        }
        if (stream->kind == MEM_KIND_OUTPUT_FILE) {
            if (write_output_bytes(stream, (const unsigned char*)stack_buf, (size_t)needed) != 0) {
                return -1;
            }
            return needed;
        }
        return -1;
    }

    {
        size_t alloc_len = (size_t)needed + 1u;
        char* heap_buf = (char*)malloc(alloc_len);
        int written;
        if (heap_buf == NULL) {
            return -1;
        }
        written = vsnprintf(heap_buf, alloc_len, fmt, ap);
        if (written < 0) {
            free(heap_buf);
            return -1;
        }
        if (stream->kind == MEM_KIND_DIAG) {
            write_stderr_capped(heap_buf, (size_t)written);
            free(heap_buf);
            return written;
        }
        if (stream->kind == MEM_KIND_OUTPUT_FILE) {
            int ok = write_output_bytes(stream, (const unsigned char*)heap_buf, (size_t)written);
            free(heap_buf);
            return ok == 0 ? written : -1;
        }
        free(heap_buf);
        return -1;
    }
}

int abcmidi_mem_fprintf(AbcmidiMemFile* stream, const char* fmt, ...) {
    va_list ap;
    int rc;
    va_start(ap, fmt);
    rc = memfs_vformat_write(stream, fmt, ap);
    va_end(ap);
    return rc;
}

int abcmidi_mem_printf(const char* fmt, ...) {
    va_list ap;
    int rc;
    va_start(ap, fmt);
    rc = memfs_vformat_write(&g_memfs.stderr_stream, fmt, ap);
    va_end(ap);
    return rc;
}

ABCMIDI_MEMFS_NORETURN void abcmidi_mem_exit(int status) {
    memfs_emit_response_frame(status);
    abcmidi_memfs_free_all();
    exit(status);
}
