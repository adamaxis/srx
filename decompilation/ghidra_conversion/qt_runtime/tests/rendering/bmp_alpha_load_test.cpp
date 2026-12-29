// The extracted sprite BMPs carry their baked alpha in the fourth pixel
// byte. The writer declares that channel with a BI_BITFIELDS mask because
// Qt's BMP loader only honors alpha for that header form; a plain 32bpp BMP
// loads fully opaque and the runtime would have to guess transparency by
// wiping black pixels, which erases the sprites' black outlines.
#include <QColor>
#include <QFile>
#include <QImage>
#include <QString>

#include <cstdio>

int main(int argc, char** argv) {
    QString path = argc > 1 ? QString::fromLocal8Bit(argv[1])
        : QString::fromUtf8(SHADOWRUN_GHIDRA_ASSET_ROOT)
              .append("/field/entities/idle-0.bmp");
    const QImage image(path);
    if (image.isNull()) {
        std::fprintf(stderr, "bmp alpha test: did not load %s (exists=%d)\n",
                     path.toUtf8().constData(),
                     QFile::exists(path) ? 1 : 0);
        return 1;
    }
    if (image.width() != 24 || image.height() != 31) {
        std::fprintf(stderr, "bmp alpha test: unexpected sprite size %dx%d\n",
                     image.width(), image.height());
        return 2;
    }
    int transparent = 0;
    int opaque_black = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const auto pixel = image.pixelColor(x, y);
            transparent += pixel.alpha() == 0;
            opaque_black += pixel.alpha() != 0 && pixel.red() == 0 &&
                            pixel.green() == 0 && pixel.blue() == 0;
        }
    }
    if (transparent == 0) {
        std::fprintf(stderr,
                     "bmp alpha test: color-zero holes were lost on load\n");
        return 3;
    }
    if (opaque_black == 0) {
        std::fprintf(stderr,
                     "bmp alpha test: opaque black pixels were lost on load\n");
        return 4;
    }
    path = QString::fromUtf8(SHADOWRUN_GHIDRA_ASSET_ROOT)
               .append("/field/entities/pickup-clips.png");
    const QImage clip(path);
    if (clip.size() != QSize(8, 16) ||
        clip.pixelColor(7, 0).alpha() != 0 ||
        clip.pixelColor(0, 0) != QColor(0, 0, 0, 255) ||
        clip.pixelColor(1, 0) != QColor(73, 73, 73, 255) ||
        clip.pixelColor(3, 2) != QColor(255, 255, 255, 255)) {
        std::fprintf(stderr,
                     "bmp alpha test: ROM clip tile palette or transparency differs\n");
        return 5;
    }
    path = QString::fromUtf8(SHADOWRUN_GHIDRA_ASSET_ROOT)
               .append("/field/entities/pickup-nuyen.png");
    const QImage nuyen(path);
    if (nuyen.size() != QSize(8, 8) ||
        nuyen.pixelColor(3, 0).alpha() != 0 ||
        nuyen.pixelColor(1, 0) != QColor(36, 73, 109, 255) ||
        nuyen.pixelColor(1, 2) != QColor(182, 146, 0, 255)) {
        std::fprintf(stderr,
                     "bmp alpha test: ROM nuyen tile palette or transparency differs\n");
        return 6;
    }
    path = QString::fromUtf8(SHADOWRUN_GHIDRA_ASSET_ROOT)
               .append("/field/entities/pickup-gargoyle-horn.png");
    const QImage horn(path);
    if (horn.size() != QSize(8, 8) ||
        horn.pixelColor(0, 0).alpha() != 0 ||
        horn.pixelColor(2, 1) != QColor(109, 109, 109, 255) ||
        horn.pixelColor(3, 2) != QColor(255, 0, 0, 255)) {
        std::fprintf(stderr,
                     "bmp alpha test: ROM Gargoyle Horn tile differs\n");
        return 7;
    }
    std::printf("bmp_alpha=ok transparent=%d opaque_black=%d\n",
                transparent, opaque_black);
    return 0;
}
