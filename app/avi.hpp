#pragma once

// The Pomocnik's animations (`Z-*.DAT`) are AVI files with uncompressed 24-bit frames
// (docs/media.md#files); this reads only that kind.

#include <QImage>
#include <QString>

#include <vector>

struct AviClip {
    std::vector<QImage> frames;
    int frameMs = 200;  // the header's microseconds per frame, in milliseconds
};

// Empty frames when the file is missing or not an uncompressed 24-bit AVI.
AviClip readAvi(const QString& path);
