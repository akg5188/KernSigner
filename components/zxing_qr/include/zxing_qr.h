#ifndef ZXING_QR_H
#define ZXING_QR_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Decode a QR code from an 8-bit grayscale buffer.
 *
 * @param gray        Pointer to 8-bit grayscale pixels (row-major, stride = width).
 * @param width       Image width in pixels.
 * @param height      Image height in pixels.
 * @param try_harder  Enable thorough locator/grid search.
 * @param try_invert  Also attempt inverted (white-on-black) QR codes.
 * @param try_denoise Enable binarizer noise filtering (helpful for dot-matrix QRs).
 * @param out         Output buffer for decoded payload bytes.
 * @param out_cap     Capacity of @p out in bytes.
 * @return Payload length (> 0) on success, 0 if no QR code decoded, or -1 on invalid args.
 */
int zxing_qr_decode(const uint8_t *gray, int width, int height,
                    bool try_harder, bool try_invert, bool try_denoise,
                    uint8_t *out, int out_cap);

#ifdef __cplusplus
}
#endif

#endif /* ZXING_QR_H */
