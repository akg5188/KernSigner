#include "zxing_qr.h"

#include "Barcode.h"
#include "ImageView.h"
#include "ReadBarcode.h"
#include "ReaderOptions.h"
#include <cstring>

extern "C" int zxing_qr_decode(const uint8_t *gray, int width, int height,
                               bool try_harder, bool try_invert,
                               bool try_denoise, uint8_t *out, int out_cap) {
  if (!gray || width <= 0 || height <= 0 || !out || out_cap <= 0)
    return -1;

  ZXing::ImageView iv(gray, width, height, ZXing::ImageFormat::Lum, width, 1);
  ZXing::ReaderOptions opts;
  opts.setFormats(ZXing::BarcodeFormat::QRCode);
  opts.setTryHarder(try_harder);
  opts.setTryRotate(false);
  opts.setTryInvert(try_invert);
  opts.setTryDownscale(false);
  opts.setTryDenoise(try_denoise);
  opts.setMaxNumberOfSymbols(1);

  ZXing::Barcodes res;
  if (!try_harder && !try_denoise) {
    opts.setBinarizer(ZXing::Binarizer::GlobalHistogram);
    res = ZXing::ReadBarcodes(iv, opts);
  }
  if (res.empty() || !res[0].isValid()) {
    opts.setBinarizer(ZXing::Binarizer::LocalAverage);
    res = ZXing::ReadBarcodes(iv, opts);
  }
  if (res.empty() || !res[0].isValid())
    return 0;

  const auto &bytes = res[0].bytes();
  int len = static_cast<int>(bytes.size());
  if (len > out_cap)
    len = out_cap;
  if (len > 0)
    std::memcpy(out, bytes.data(), static_cast<size_t>(len));
  return len;
}
