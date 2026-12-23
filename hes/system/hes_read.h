#ifndef HES_READ_H
#define HES_READ_H
#include <stdint.h>
/* One instance per caller. Serialize access to the caller-supplied aligned page. */
typedef int (*hes_sector_fn)(void *, uint64_t, uint8_t *);
struct hes_reader {
    void *context;
    hes_sector_fn sector;
    uint8_t *page;
    uint64_t offsets[6], sizes[6];
    int ready;
};
int hes_open(struct hes_reader *, uint64_t sectors);
int hes_read(struct hes_reader *, unsigned window, uint64_t offset, uint32_t bytes, uint8_t *out);
int hes_test_windows(struct hes_reader *);
#endif
