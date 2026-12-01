/*
 * Host test for src/mode_record.c (PLAN 3.3). Run: just test-dual-mode
 */

#include <stdio.h>
#include <string.h>

#include <dual_mode/mode.h>

static int failures;

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                 \
            failures++;                                                                            \
        }                                                                                          \
    } while (0)

int main(void) {
    struct dual_mode_record rec;

    /* Layout: 8 bytes, magic then mode, little-endian "DMOD" */
    CHECK(sizeof(rec) == 8);
    dual_mode_record_encode(DUAL_MODE_DONGLE, &rec);
    const unsigned char expect[8] = {0x44, 0x4F, 0x4D, 0x44, 0x02, 0x00, 0x00, 0x00};
    CHECK(memcmp(&rec, expect, 8) == 0);

    /* Round trip */
    dual_mode_record_encode(DUAL_MODE_DONGLE, &rec);
    CHECK(dual_mode_record_decode(&rec) == DUAL_MODE_DONGLE);
    dual_mode_record_encode(DUAL_MODE_STANDALONE, &rec);
    CHECK(dual_mode_record_decode(&rec) == DUAL_MODE_STANDALONE);

    /* Erased flash (all 0xFF) -> STANDALONE */
    memset(&rec, 0xFF, sizeof(rec));
    CHECK(dual_mode_record_decode(&rec) == DUAL_MODE_STANDALONE);

    /* All zero -> STANDALONE */
    memset(&rec, 0x00, sizeof(rec));
    CHECK(dual_mode_record_decode(&rec) == DUAL_MODE_STANDALONE);

    /* Bad magic with a DONGLE mode -> STANDALONE */
    rec.magic = DUAL_MODE_MAGIC ^ 1u;
    rec.mode = DUAL_MODE_DONGLE;
    CHECK(dual_mode_record_decode(&rec) == DUAL_MODE_STANDALONE);

    /* Good magic, unknown modes -> STANDALONE */
    rec.magic = DUAL_MODE_MAGIC;
    rec.mode = 0;
    CHECK(dual_mode_record_decode(&rec) == DUAL_MODE_STANDALONE);
    rec.mode = 3;
    CHECK(dual_mode_record_decode(&rec) == DUAL_MODE_STANDALONE);

    /* INIT record (init UF2): boots STANDALONE, and is recognised */
    rec.magic = DUAL_MODE_MAGIC;
    rec.mode = DUAL_MODE_RECORD_INIT;
    CHECK(dual_mode_record_decode(&rec) == DUAL_MODE_STANDALONE);
    CHECK(dual_mode_record_is_init(&rec));
    const unsigned char init_bytes[8] = {0x44, 0x4F, 0x4D, 0x44, 0x49, 0x4E, 0x49, 0x54};
    CHECK(memcmp(&rec, init_bytes, 8) == 0);

    /* Not INIT: wrong magic, erased, normal records */
    rec.magic = DUAL_MODE_MAGIC ^ 1u;
    CHECK(!dual_mode_record_is_init(&rec));
    memset(&rec, 0xFF, sizeof(rec));
    CHECK(!dual_mode_record_is_init(&rec));
    dual_mode_record_encode(DUAL_MODE_STANDALONE, &rec);
    CHECK(!dual_mode_record_is_init(&rec));
    dual_mode_record_encode(DUAL_MODE_DONGLE, &rec);
    CHECK(!dual_mode_record_is_init(&rec));
    rec.mode = 0xFFFFFFFFu;
    CHECK(dual_mode_record_decode(&rec) == DUAL_MODE_STANDALONE);

    /* Encoding an invalid mode writes STANDALONE */
    dual_mode_record_encode((enum dual_mode)7, &rec);
    CHECK(rec.magic == DUAL_MODE_MAGIC && rec.mode == DUAL_MODE_STANDALONE);

    /* Toggle */
    CHECK(dual_mode_toggle(DUAL_MODE_STANDALONE) == DUAL_MODE_DONGLE);
    CHECK(dual_mode_toggle(DUAL_MODE_DONGLE) == DUAL_MODE_STANDALONE);

    /* Mode page as a log of slots (SPEC §5) */
    static struct dual_mode_record page[DUAL_MODE_RECORD_SLOTS];
    const size_t n = DUAL_MODE_RECORD_SLOTS;
    CHECK(n == 512);

    /* Blank page: no record, next write at slot 0 */
    memset(page, 0xFF, sizeof(page));
    CHECK(dual_mode_record_is_blank(&page[0]));
    CHECK(dual_mode_record_used(page, n) == 0);

    /* Page written by today's firmware or the init UF2: one record in slot 0 */
    page[0].magic = DUAL_MODE_MAGIC;
    page[0].mode = DUAL_MODE_RECORD_INIT;
    CHECK(dual_mode_record_used(page, n) == 1);
    CHECK(dual_mode_record_is_init(&page[0]));

    /* Appending: the last used slot is the current record */
    dual_mode_record_encode(DUAL_MODE_STANDALONE, &page[1]);
    dual_mode_record_encode(DUAL_MODE_DONGLE, &page[2]);
    CHECK(dual_mode_record_used(page, n) == 3);
    CHECK(dual_mode_record_decode(&page[2]) == DUAL_MODE_DONGLE);

    /* Power cut after the magic word: the slot counts as used, reads STANDALONE */
    page[3].magic = DUAL_MODE_MAGIC;
    CHECK(!dual_mode_record_is_blank(&page[3]));
    CHECK(dual_mode_record_used(page, n) == 4);
    CHECK(dual_mode_record_decode(&page[3]) == DUAL_MODE_STANDALONE);

    /* All-zero and half-blank slots aren't blank */
    memset(&rec, 0x00, sizeof(rec));
    CHECK(!dual_mode_record_is_blank(&rec));
    rec.magic = 0xFFFFFFFFu;
    rec.mode = DUAL_MODE_DONGLE;
    CHECK(!dual_mode_record_is_blank(&rec));

    /* Full page: no blank slot left, so the next write erases first */
    for (size_t i = 0; i < n; i++) {
        dual_mode_record_encode((i % 2) ? DUAL_MODE_DONGLE : DUAL_MODE_STANDALONE, &page[i]);
    }
    CHECK(dual_mode_record_used(page, n) == n);
    CHECK(dual_mode_record_decode(&page[n - 1]) == DUAL_MODE_DONGLE);

    /* Last blank slot: one write left */
    memset(&page[n - 1], 0xFF, sizeof(page[0]));
    CHECK(dual_mode_record_used(page, n) == n - 1);

    /* Empty range */
    CHECK(dual_mode_record_used(page, 0) == 0);

    if (failures) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("mode_record: all checks passed\n");
    return 0;
}
