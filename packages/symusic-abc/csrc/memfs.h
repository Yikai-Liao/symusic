#ifndef SYMUSIC_ABC_MEMFS_H
#define SYMUSIC_ABC_MEMFS_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Framed stdin request / stdout response protocol constants (big-endian u32). */
#define ABCMIDI_MEMFS_REQ_MAGIC 0x534D4653UL  /* "SMFS" */
#define ABCMIDI_MEMFS_RESP_MAGIC 0x534D464FUL /* "SMFO" */
#define ABCMIDI_MEMFS_VERSION 1UL

#define ABCMIDI_MEMFS_FLAG_OUTPUT_OPENED (1UL << 0)
#define ABCMIDI_MEMFS_FLAG_OUTPUT_CLOSED (1UL << 1)
#define ABCMIDI_MEMFS_FLAG_OUTPUT_TRUNCATED (1UL << 2)
#define ABCMIDI_MEMFS_FLAG_STDERR_TRUNCATED (1UL << 3)

#define ABCMIDI_MEMFS_MAX_FILES 256UL
#define ABCMIDI_MEMFS_MAX_NAME_LEN 255UL
#define ABCMIDI_MEMFS_MAX_INPUT_BYTES (64UL * 1024UL * 1024UL)
#define ABCMIDI_MEMFS_MAX_OUTPUT_BYTES (64UL * 1024UL * 1024UL)
#define ABCMIDI_MEMFS_MAX_STDERR_BYTES (1UL * 1024UL * 1024UL)

#if defined(__GNUC__) || defined(__clang__)
#define ABCMIDI_MEMFS_NORETURN __attribute__((noreturn))
#elif defined(_MSC_VER)
#define ABCMIDI_MEMFS_NORETURN __declspec(noreturn)
#else
#define ABCMIDI_MEMFS_NORETURN
#endif

typedef struct AbcmidiMemFile AbcmidiMemFile;

/* Subprocess driver entry point (called by abc2midi_main.c / midi2abc_main.c). */
int abcmidi_memfs_run(
    int         argc,
    char**      argv,
    const char* main_input_name,
    const char* output_name,
    int (*real_main)(int, char**)
);

/* Direct state API for C unit tests (not called by unmodified abcmidi). */
void abcmidi_memfs_reset(const char* main_input_name, const char* output_name);
int  abcmidi_memfs_add_input(const char* name, const unsigned char* data, size_t len);
int  abcmidi_memfs_load_request(const unsigned char* buf, size_t len);
void abcmidi_memfs_set_caps(size_t max_output_bytes, size_t max_stderr_bytes);
void abcmidi_memfs_set_stderr_sink(int enable_real_stderr);
const unsigned char* abcmidi_memfs_output_data(size_t* out_len);
unsigned long        abcmidi_memfs_flags(void);
size_t               abcmidi_memfs_stderr_written(void);
void                 abcmidi_memfs_free_all(void);

/* Remapped stdio surface (11 calls + standard streams + exit). */
AbcmidiMemFile* abcmidi_mem_stdin(void);
AbcmidiMemFile* abcmidi_mem_stdout(void);
AbcmidiMemFile* abcmidi_mem_stderr(void);

AbcmidiMemFile*             abcmidi_mem_fopen(const char* path, const char* mode);
int                         abcmidi_mem_fclose(AbcmidiMemFile* stream);
int                         abcmidi_mem_fseek(AbcmidiMemFile* stream, long offset, int whence);
long                        abcmidi_mem_ftell(AbcmidiMemFile* stream);
int                         abcmidi_mem_feof(AbcmidiMemFile* stream);
int                         abcmidi_mem_getc(AbcmidiMemFile* stream);
int                         abcmidi_mem_putc(int ch, AbcmidiMemFile* stream);
char*                       abcmidi_mem_fgets(char* buf, int size, AbcmidiMemFile* stream);
int                         abcmidi_mem_fscanf(AbcmidiMemFile* stream, const char* fmt, ...);
int                         abcmidi_mem_fprintf(AbcmidiMemFile* stream, const char* fmt, ...);
int                         abcmidi_mem_printf(const char* fmt, ...);
ABCMIDI_MEMFS_NORETURN void abcmidi_mem_exit(int status);

/* Entry point of unmodified abcmidi compiled with -Dmain=abcmidi_real_main. */
int abcmidi_real_main(int argc, char* argv[]);

#ifdef __cplusplus
}
#endif

#endif /* SYMUSIC_ABC_MEMFS_H */
