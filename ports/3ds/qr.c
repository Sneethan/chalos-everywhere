#include "qr.h"
#include "qrcodegen.h"

/* libctru console framebuffer: RGB565, column major, origin at bottom left. */
bool draw_qr(uint16_t *frame, const char *url)
{
    static uint8_t work[qrcodegen_BUFFER_LEN_FOR_VERSION(10)];
    static uint8_t code[sizeof work];
    if (!qrcodegen_encodeText(url, work, code, qrcodegen_Ecc_MEDIUM,
                            1, 10, qrcodegen_Mask_AUTO, true)) return false;
    int modules = qrcodegen_getSize(code);
    /* Reserve space for the bevel around the four-module quiet zone. */
    int scale = 204 / (modules + 8);
    int side = (modules + 8) * scale;
    for (int x = 0; x < side; ++x)
        for (int y = 0; y < side; ++y) {
            int col = x / scale - 4, row = y / scale - 4;
            bool dark = qrcodegen_getModule(code, col, row);
            frame[(x + (400-side)/2)*240 + 239-y-(240-side)/2] = dark ? 0 : 0xffff;
        }
    return true;
}
