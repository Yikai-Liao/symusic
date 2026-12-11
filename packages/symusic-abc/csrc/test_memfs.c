#include "memfs.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            abort();                                                                   \
        }                                                                              \
    } while (0)

static void write_be32_u(unsigned char* p, uint32_t v) {
    p[0] = (unsigned char)((v >> 24) & 0xFFu);
    p[1] = (unsigned char)((v >> 16) & 0xFFu);
    p[2] = (unsigned char)((v >> 8) & 0xFFu);
    p[3] = (unsigned char)(v & 0xFFu);
}

static void test_request_parsing_and_reads(void) {
    const char*     name1 = "@memfs/input.abc";
    const char*     data1 = "line1\nline2\n";
    const char*     name2 = "stress-0.txt";
    const char*     data2 = "reel 4/4\n4 2\n95 1.25\n80 0.75\n";
    unsigned char   frame[512];
    size_t          off = 0;
    AbcmidiMemFile* f1;
    AbcmidiMemFile* f2;
    char            buf[64];
    char            s_name[32];
    char            s_meter[8];
    int             nseg = 0;
    int             nval = 0;
    int             gain = 0;
    float           fdur = 0.0f;

    write_be32_u(frame + off, (uint32_t)ABCMIDI_MEMFS_REQ_MAGIC);
    off += 4;
    write_be32_u(frame + off, (uint32_t)ABCMIDI_MEMFS_VERSION);
    off += 4;
    write_be32_u(frame + off, 2u);
    off += 4;

    write_be32_u(frame + off, (uint32_t)strlen(name1));
    off += 4;
    write_be32_u(frame + off, (uint32_t)strlen(data1));
    off += 4;
    memcpy(frame + off, name1, strlen(name1));
    off += strlen(name1);
    memcpy(frame + off, data1, strlen(data1));
    off += strlen(data1);

    write_be32_u(frame + off, (uint32_t)strlen(name2));
    off += 4;
    write_be32_u(frame + off, (uint32_t)strlen(data2));
    off += 4;
    memcpy(frame + off, name2, strlen(name2));
    off += strlen(name2);
    memcpy(frame + off, data2, strlen(data2));
    off += strlen(data2);

    abcmidi_memfs_reset(name1, "output.mid");
    abcmidi_memfs_set_stderr_sink(0);
    CHECK(abcmidi_memfs_load_request(frame, off) == 0);

    /* Primary input opens once; second open is denied (prevents self-include). */
    f1 = abcmidi_mem_fopen(name1, "r");
    CHECK(f1 != NULL);
    CHECK(abcmidi_mem_fopen(name1, "r") == NULL);

    /* getc / ftell / fseek / fgets round trip. */
    CHECK(abcmidi_mem_getc(f1) == 'l');
    CHECK(abcmidi_mem_ftell(f1) == 1L);
    CHECK(abcmidi_mem_fseek(f1, 0L, SEEK_SET) == 0);
    CHECK(abcmidi_mem_fgets(buf, (int)sizeof(buf), f1) == buf);
    CHECK(strcmp(buf, "line1\n") == 0);
    CHECK(abcmidi_mem_fgets(buf, (int)sizeof(buf), f1) == buf);
    CHECK(strcmp(buf, "line2\n") == 0);
    CHECK(abcmidi_mem_fgets(buf, (int)sizeof(buf), f1) == NULL);
    CHECK(abcmidi_mem_feof(f1) == 1);
    CHECK(abcmidi_mem_fseek(f1, -6L, SEEK_END) == 0);
    CHECK(abcmidi_mem_feof(f1) == 0);
    CHECK(abcmidi_mem_getc(f1) == 'l');
    CHECK(abcmidi_mem_fclose(f1) == 0);

    /* fscanf stress file pattern matching. */
    f2 = abcmidi_mem_fopen(name2, "r");
    CHECK(f2 != NULL);
    CHECK(abcmidi_mem_fscanf(f2, "%31s", s_name) == 1);
    CHECK(strcmp(s_name, "reel") == 0);
    CHECK(abcmidi_mem_fscanf(f2, "%5s", s_meter) == 1);
    CHECK(strcmp(s_meter, "4/4") == 0);
    CHECK(abcmidi_mem_fscanf(f2, "%d %d", &nseg, &nval) == 2);
    CHECK(nseg == 4 && nval == 2);
    CHECK(abcmidi_mem_fscanf(f2, "%d %f", &gain, &fdur) == 2);
    CHECK(gain == 95 && fabsf(fdur - 1.25f) < 1e-6f);
    CHECK(abcmidi_mem_fscanf(f2, "%d %f", &gain, &fdur) == 2);
    CHECK(gain == 80 && fabsf(fdur - 0.75f) < 1e-6f);
    CHECK(abcmidi_mem_fscanf(f2, "%d", &gain) == EOF);
    CHECK(abcmidi_mem_feof(f2) == 1);
    CHECK(abcmidi_mem_fclose(f2) == 0);

    abcmidi_memfs_free_all();
}

static void test_output_backfill_and_closed_gate(void) {
    AbcmidiMemFile*      out;
    long                 len_offset;
    long                 end_offset;
    const unsigned char* data;
    size_t               data_len = 0;

    abcmidi_memfs_reset("@memfs/input.abc", "output.mid");
    abcmidi_memfs_set_stderr_sink(0);

    /* Stray writes outside output.mid must be denied. */
    CHECK(abcmidi_mem_fopen("barloc.txt", "w") == NULL);
    CHECK(abcmidi_mem_fopen("abcmid.txt", "w") == NULL);
    CHECK(abcmidi_mem_fopen("/etc/passwd", "r") == NULL);
    CHECK(abcmidi_mem_fopen("../secret.abc", "r") == NULL);

    /* NULL stream operations must never crash. */
    CHECK(abcmidi_mem_fprintf(NULL, "ignored %d\n", 1) == -1);
    CHECK(abcmidi_mem_fclose(NULL) == EOF);

    out = abcmidi_mem_fopen("output.mid", "wb");
    CHECK(out != NULL);
    CHECK((abcmidi_memfs_flags() & ABCMIDI_MEMFS_FLAG_OUTPUT_OPENED) != 0);
    CHECK((abcmidi_memfs_flags() & ABCMIDI_MEMFS_FLAG_OUTPUT_CLOSED) == 0);

    /* Simulate MTrk header + placeholder length + payload + fseek backfill. */
    CHECK(abcmidi_mem_fprintf(out, "MTrk") == 4);
    len_offset = abcmidi_mem_ftell(out);
    CHECK(len_offset == 4L);
    CHECK(abcmidi_mem_putc(0, out) == 0);
    CHECK(abcmidi_mem_putc(0, out) == 0);
    CHECK(abcmidi_mem_putc(0, out) == 0);
    CHECK(abcmidi_mem_putc(0, out) == 0);
    CHECK(abcmidi_mem_putc(0x00, out) == 0x00);
    CHECK(abcmidi_mem_putc(0xFF, out) == 0xFF);
    CHECK(abcmidi_mem_putc(0x2F, out) == 0x2F);
    CHECK(abcmidi_mem_putc(0x00, out) == 0x00);
    end_offset = abcmidi_mem_ftell(out);
    CHECK(end_offset == 12L);

    CHECK(abcmidi_mem_fseek(out, len_offset, SEEK_SET) == 0);
    CHECK(abcmidi_mem_putc(0, out) == 0);
    CHECK(abcmidi_mem_putc(0, out) == 0);
    CHECK(abcmidi_mem_putc(0, out) == 0);
    CHECK(abcmidi_mem_putc(4, out) == 4);
    CHECK(abcmidi_mem_fseek(out, end_offset, SEEK_SET) == 0);

    CHECK(abcmidi_mem_fclose(out) == 0);
    CHECK((abcmidi_memfs_flags() & ABCMIDI_MEMFS_FLAG_OUTPUT_CLOSED) != 0);

    data = abcmidi_memfs_output_data(&data_len);
    CHECK(data_len == 12u);
    CHECK(memcmp(data, "MTrk\x00\x00\x00\x04\x00\xFF\x2F\x00", 12u) == 0);

    abcmidi_memfs_free_all();
}

static void test_output_and_stderr_caps(void) {
    AbcmidiMemFile* out;
    size_t          data_len = 0;

    abcmidi_memfs_reset("@memfs/input.abc", "output.abc");
    abcmidi_memfs_set_caps(8u, 10u);
    abcmidi_memfs_set_stderr_sink(0);

    /* Stderr cap: printf and fprintf(stdout) both route to capped stderr sink. */
    CHECK(abcmidi_mem_printf("123456") == 6);
    CHECK(abcmidi_mem_fprintf(abcmidi_mem_stdout(), "abcdef") == 6);
    CHECK(abcmidi_memfs_stderr_written() == 10u);
    CHECK((abcmidi_memfs_flags() & ABCMIDI_MEMFS_FLAG_STDERR_TRUNCATED) != 0);

    /* Output cap: writing past 8 bytes sets OUTPUT_TRUNCATED and returns error. */
    out = abcmidi_mem_fopen("output.abc", "w");
    CHECK(out != NULL);
    CHECK(abcmidi_mem_fprintf(out, "12345678") == 8);
    CHECK(abcmidi_mem_putc('9', out) == EOF);
    CHECK((abcmidi_memfs_flags() & ABCMIDI_MEMFS_FLAG_OUTPUT_TRUNCATED) != 0);
    CHECK(abcmidi_mem_fclose(out) == 0);
    (void)abcmidi_memfs_output_data(&data_len);
    CHECK(data_len == 8u);

    abcmidi_memfs_free_all();
}

static void test_malformed_requests_rejected(void) {
    unsigned char bad_magic[12] = {'B', 'A', 'D', '!', 0, 0, 0, 1, 0, 0, 0, 0};
    unsigned char bad_ver[12]   = {'S', 'M', 'F', 'S', 0, 0, 0, 2, 0, 0, 0, 0};
    unsigned char truncated[16] = {'S', 'M', 'F', 'S', 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 4};

    abcmidi_memfs_reset("@memfs/input.abc", "output.mid");
    CHECK(abcmidi_memfs_load_request(bad_magic, sizeof(bad_magic)) != 0);
    CHECK(abcmidi_memfs_load_request(bad_ver, sizeof(bad_ver)) != 0);
    CHECK(abcmidi_memfs_load_request(truncated, sizeof(truncated)) != 0);
    abcmidi_memfs_free_all();
}

int main(void) {
    test_request_parsing_and_reads();
    test_output_backfill_and_closed_gate();
    test_output_and_stderr_caps();
    test_malformed_requests_rejected();
    printf("test_memfs: all checks passed\n");
    return 0;
}
