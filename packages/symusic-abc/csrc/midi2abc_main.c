#include "memfs.h"

int main(int argc, char** argv) {
    return abcmidi_memfs_run(argc, argv, "@memfs/input.mid", "output.abc", abcmidi_real_main);
}
