// Filer som är inbäddade i binären (se tools/embed_assets.py).
#pragma once

namespace emb {

struct File {
    const char* path;
    const unsigned char* data;
    unsigned size;
};

extern const File files[];
extern const int fileCount;

} // namespace emb
