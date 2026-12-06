#include "bmp.h"

typedef struct {
    u16 type;
    u32 size;
    u16 reserved1, reserved2;
    u32 off_bits;
} __attribute__((packed)) BmpFileHeader;

typedef struct {
    u32 size;
    i32 width, height;
    u16 planes, bit_count;
    u32 compression, size_image;
    i32 x_ppm, y_ppm;
    u32 clr_used, clr_important;
} __attribute__((packed)) BmpInfoHeader;

bool bmp_write_bgra32(const char *path, const u32 *pixels, int w, int h, int stride) {
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    BmpFileHeader fh = { 0x4D42, 0, 0, 0, sizeof(BmpFileHeader) + sizeof(BmpInfoHeader) };
    BmpInfoHeader ih = { 0 };
    ih.size = sizeof(BmpInfoHeader);
    ih.width = w;
    ih.height = -h;          // top-down
    ih.planes = 1;
    ih.bit_count = 32;
    ih.compression = 0;      // BI_RGB
    ih.size_image = (u32)(w * h * 4);
    fh.size = fh.off_bits + ih.size_image;
    if (fwrite(&fh, sizeof(fh), 1, f) != 1) { fclose(f); return false; }
    if (fwrite(&ih, sizeof(ih), 1, f) != 1) { fclose(f); return false; }
    for (int y = 0; y < h; y++) {
        if (fwrite(pixels + (size_t)y * stride, 4, (size_t)w, f) != (size_t)w) { fclose(f); return false; }
    }
    fclose(f);
    return true;
}
