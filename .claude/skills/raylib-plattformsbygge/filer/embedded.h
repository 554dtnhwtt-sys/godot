// Filer som är inbäddade i binären (se tools/embed_assets.py).
#pragma once

namespace emb {

struct File {
    const char* path;
    const unsigned char* data;
    unsigned size;
    unsigned rawSize; // > 0: datan är packad med deflate och blir så här stor
};

extern const File files[];
extern const int fileCount;

} // namespace emb
