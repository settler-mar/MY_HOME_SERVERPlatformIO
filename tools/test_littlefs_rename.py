"""Check rename replacement and flash-operation cuts with installed LittleFS C source.

Pass the directory containing lfs.c, lfs.h and lfs_util.c. No device is accessed.
"""
from pathlib import Path
from tempfile import TemporaryDirectory
import argparse
import subprocess

source = r'''
#include "lfs.h"
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { BLOCK = 512, COUNT = 32, SIZE = BLOCK * COUNT, MAX_CUTS = 128 };
static uint8_t disk[SIZE], cuts[MAX_CUTS][SIZE], final[SIZE];
static unsigned count;
static bool record;
static void capture(void) {
    if (record) {
        assert(count < MAX_CUTS);
        memcpy(cuts[count++], disk, SIZE);
    }
}
static int read_block(const struct lfs_config *c, lfs_block_t b, lfs_off_t o,
                     void *buf, lfs_size_t n) {
    assert(b < COUNT && o + n <= BLOCK);
    memcpy(buf, disk + b*BLOCK + o, n);
    return 0;
}
static int prog_block(const struct lfs_config *c, lfs_block_t b, lfs_off_t o,
                     const void *buf, lfs_size_t n) {
    assert(b < COUNT && o + n <= BLOCK);
    for (unsigned i=0; i<n; ++i) {
        uint8_t *p = disk + b*BLOCK + o + i;
        uint8_t value = ((const uint8_t*)buf)[i];
        assert((*p & value) == value);
        *p = value;
    }
    capture();
    return 0;
}
static int erase_block(const struct lfs_config *c, lfs_block_t b) {
    assert(b < COUNT);
    memset(disk + b*BLOCK, 0xff, BLOCK);
    capture();
    return 0;
}
static int sync_block(const struct lfs_config *c) { return 0; }
static const struct lfs_config cfg = {
    .read=read_block, .prog=prog_block, .erase=erase_block, .sync=sync_block,
    .read_size=16, .prog_size=16, .block_size=BLOCK, .block_count=COUNT,
    .block_cycles=100, .cache_size=64, .lookahead_size=8,
};
static void put(lfs_t *fs, const char *name, char val) {
    lfs_file_t f;
    assert(lfs_file_open(fs, &f, name, LFS_O_WRONLY|LFS_O_CREAT|LFS_O_TRUNC) == 0);
    assert(lfs_file_write(fs, &f, &val, 1) == 1);
    assert(lfs_file_close(fs, &f) == 0);
}
static char get(lfs_t *fs, const char *name) {
    lfs_file_t f;
    int err = lfs_file_open(fs, &f, name, LFS_O_RDONLY);
    if (err == LFS_ERR_NOENT) return '-';
    assert(err == 0);
    char value;
    assert(lfs_file_read(fs, &f, &value, 1) == 1);
    assert(lfs_file_close(fs, &f) == 0);
    return value;
}
int main(void) {
    lfs_t fs;
    memset(disk, 0xff, SIZE);
    assert(lfs_format(&fs, &cfg) == 0);
    assert(lfs_mount(&fs, &cfg) == 0);
    put(&fs, "state.bak", '1');
    put(&fs, "state", '2');
    put(&fs, "state.tmp", '3');
    record = true;
    capture();
    assert(lfs_rename(&fs, "state", "state.bak") == 0);
    assert(get(&fs, "state") == '-');
    assert(get(&fs, "state.bak") == '2');
    const unsigned first = count;
    assert(lfs_rename(&fs, "state.tmp", "state") == 0);
    assert(get(&fs, "state") == '3');
    assert(get(&fs, "state.bak") == '2');
    record = false;
    assert(lfs_unmount(&fs) == 0);
    memcpy(final, disk, SIZE);
    for (unsigned i=0; i<count; ++i) {
        memcpy(disk, cuts[i], SIZE);
        assert(lfs_mount(&fs, &cfg) == 0);
        char primary = get(&fs, "state"), backup = get(&fs, "state.bak");
        if (i < first) assert((primary == '2' && backup == '1') ||
                              (primary == '-' && backup == '2'));
        else assert((primary == '-' || primary == '3') && backup == '2');
        assert(lfs_unmount(&fs) == 0);
    }
    memcpy(disk, final, SIZE);
    printf("PASS: LittleFS replacement, %u flash-operation snapshots (%u first rename)\n", count, first);
}
'''

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('littlefs', type=Path)
    args = parser.parse_args()
    root = args.littlefs.resolve(strict=True)
    with TemporaryDirectory() as tmp:
        test = Path(tmp) / 'test.c'
        binary = Path(tmp) / 'test'
        test.write_text(source)
        subprocess.run(['cc', '-std=c99', '-Wall', '-Wextra', '-Wno-unused-parameter',
                        '-I', root, test, root / 'lfs.c', root / 'lfs_util.c', '-o', binary],
                       check=True)
        subprocess.run([binary], cwd=tmp, check=True)
