/*
* Copyright 2016 Nu-book Inc.
* Copyright 2016 ZXing authors
*/
// SPDX-License-Identifier: Apache-2.0

#include "QRDecoder.h"

#include "Barcode.h"
#include "BitMatrix.h"
#include "BitSource.h"
#include "ByteArray.h"
#include "CharacterSet.h"
#include "DecoderResult.h"
#include "QRBitMatrixParser.h"
#include "QRCodecMode.h"
#include "QRDataBlock.h"
#include "QRFormatInformation.h"
#include "QRVersion.h"
#include "ReedSolomon.h"
#include "StructuredAppend.h"
#include "ZXAlgorithms.h"
#include "ZXTestSupport.h"

#include <algorithm>
#include <utility>
#include <vector>

namespace ZXing::QRCode {

/**
* See specification GBT 18284-2000
*/
static Error DecodeHanziSegment(BitSource& bits, int count, Content& result)
{
	result.switchEncoding(CharacterSet::GB18030);
	result.reserve(2 * count);

	while (count > 0 && !bits.hasError()) {
		int twoBytes = bits.readBits(13);
		int high = twoBytes / 0x060;
		int low = twoBytes % 0x060;
		if (high > 0x54 || low > 0x5D)
			return FormatError("Invalid HANZI codeword");
		result.push_back(high + (high < 0x0A ? 0xA1 : 0xA6));
		result.push_back(low + 0xA1);
		count--;
	}
	return {};
}

static Error DecodeKanjiSegment(BitSource& bits, int count, Content& result)
{
	result.switchEncoding(CharacterSet::Shift_JIS);
	result.reserve(2 * count);

	while (count > 0 && !bits.hasError()) {
		int twoBytes = bits.readBits(13);
		int high = twoBytes / 0x0C0;
		int low = twoBytes % 0x0C0;
		int lowByte = low + 0x40;
		if (lowByte == 0x7F || lowByte > 0xFC)
			return FormatError("Invalid KANJI trail byte");
		result.push_back(high + (high < 0x1F ? 0x81 : 0xC1));
		result.push_back(lowByte);
		count--;
	}
	return {};
}

static void DecodeByteSegment(BitSource& bits, int count, Content& result)
{
	result.switchEncoding(CharacterSet::Unknown);
	result.reserve(count);

	for (int i = 0; i < count; i++)
		result.push_back(bits.readBits(8));
}

static char ToAlphaNumericChar(int value, Error& error)
{
	constexpr std::array ALPHANUMERIC_CHARS = {
		'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B',
		'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N',
		'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z',
		' ', '$', '%', '*', '+', '-', '.', '/', ':'
	};
	if (value < 0 || static_cast<size_t>(value) >= ALPHANUMERIC_CHARS.size()) {
		error = FormatError("Invalid alphanumeric index");
		return '0';
	}
	return ALPHANUMERIC_CHARS[value];
}

static Error DecodeAlphanumericSegment(BitSource& bits, int count, Content& result)
{
	Error error;
	std::string buffer;
	while (count > 1 && !bits.hasError() && !error) {
		int nextTwoCharsBits = bits.readBits(11);
		buffer += ToAlphaNumericChar(nextTwoCharsBits / 45, error);
		buffer += ToAlphaNumericChar(nextTwoCharsBits % 45, error);
		count -= 2;
	}
	if (count == 1 && !bits.hasError() && !error) {
		buffer += ToAlphaNumericChar(bits.readBits(6), error);
	}
	if (error)
		return error;
	// See section 6.4.8.1, 6.4.8.2
	if (result.symbology.aiFlag != AIFlag::None) {
		// We need to massage the result a bit if in an FNC1 mode:
		for (auto i = buffer.begin(); i != buffer.end(); i++) {
			if (*i == '%') {
				if (i + 1 != buffer.end() && *(i + 1) == '%') {
					// %% is rendered as %
					i = buffer.erase(i);
				} else {
					// In alpha mode, % should be converted to FNC1 separator 0x1D
					*i = static_cast<char>(0x1D);
				}
			}
		}
	}

	result.switchEncoding(CharacterSet::ISO8859_1);
	result.append(buffer);
	return {};
}

static void DecodeNumericSegment(BitSource& bits, int count, Content& result)
{
	result.switchEncoding(CharacterSet::ISO8859_1);
	result.reserve(count);

	while (count) {
		int n = std::min(count, 3);
		int nDigits = bits.readBits(1 + 3 * n); // read 4, 7 or 10 bits into 1, 2 or 3 digits
		result.append(ZXing::ToString(nDigits, n));
		count -= n;
	}
}

static ECI ParseECIValue(BitSource& bits)
{
	int firstByte = bits.readBits(8);
	if ((firstByte & 0x80) == 0) {
		// just one byte
		return ECI(firstByte & 0x7F);
	}
	if ((firstByte & 0xC0) == 0x80) {
		// two bytes (128..16383)
		int secondByte = bits.readBits(8);
		int value = ((firstByte & 0x3F) << 8) | secondByte;
		return value >= 128 ? ECI(value) : ECI::Unknown;
	}
	if ((firstByte & 0xE0) == 0xC0) {
		// three bytes (16384..999999)
		int secondThirdBytes = bits.readBits(16);
		int value = ((firstByte & 0x1F) << 16) | secondThirdBytes;
		return value >= 16384 && value <= 999999 ? ECI(value) : ECI::Unknown;
	}
	return ECI::Unknown; // meaning "invalid" in this context
}

/**
 * QR codes encode mode indicators and terminator codes into a constant bit length of 4.
 * Micro QR codes have terminator codes that vary in bit length but are always longer than
 * the mode indicators.
 * M1 - 0 length mode code, 3 bits terminator code
 * M2 - 1 bit mode code, 5 bits terminator code
 * M3 - 2 bit mode code, 7 bits terminator code
 * M4 - 3 bit mode code, 9 bits terminator code
 * IsTerminator peeks into the bit stream to see if the current position is at the start of
 * a terminator code.  If true, then the decoding can finish. If false, then the decoding
 * can read off the next mode code.
 *
 * See ISO 18004:2015, 7.4.1 Table 2
 *
 * @param bits the stream of bits that might have a terminator code
 * @param version the QR or micro QR code version
 */
bool IsEndOfStream(const BitSource& bits, const Version& version)
{
	const int bitsRequired = TerminatorBitsLength(version);
	const int bitsAvailable = std::min(bits.available(), bitsRequired);
	return bitsAvailable == 0 || bits.peekBits(bitsAvailable) == 0;
}

/**
* <p>QR Codes can encode text as bits in one of several modes, and can use multiple modes
* in one QR Code. This method decodes the bits back into text.</p>
*
* <p>See ISO 18004:2006, 6.4.3 - 6.4.7</p>
*/
ZXING_EXPORT_TEST_ONLY
DecoderResult DecodeBitStream(ByteArray&& bytes, const Version& version, ErrorCorrectionLevel ecLevel)
{
	BitSource bits(bytes);
	Content result;
	Error error;
	result.symbology = {'Q', version.isModel1() ? '0' : '1', 1};
	StructuredAppendInfo structuredAppend;
	const int modeBitLength = CodecModeBitsLength(version);

	if (version.isModel1())
		bits.readBits(4); // Model 1 is leading with 4 0-bits -> drop them

	while(!error && !bits.hasError() && !IsEndOfStream(bits, version)) {
			CodecMode mode;
			if (modeBitLength == 0)
				mode = CodecMode::NUMERIC; // MicroQRCode version 1 is always NUMERIC and modeBitLength is 0
			else
				mode = CodecModeForBits(bits.readBits(modeBitLength), version.type());

			switch (mode) {
			case CodecMode::FNC1_FIRST_POSITION:
				if (!result.empty() || result.symbology.modifier > '1') { // uncomment to enforce specification
					error = FormatError("GS1 Indicator (FNC1 in first position) at illegal position");
					break;
				}
				result.symbology.modifier = '3';
				result.symbology.aiFlag = AIFlag::GS1; // In Alphanumeric mode undouble doubled '%' and treat single '%' as <GS>
				break;
			case CodecMode::FNC1_SECOND_POSITION:
				if (!result.empty() || result.symbology.modifier > '1') {
					error = FormatError("AIM Application Indicator (FNC1 in second position) at illegal position");
					break;
				}
				result.symbology.modifier = '5'; // As above
				// ISO/IEC 18004:2015 7.4.8.3 AIM Application Indicator (FNC1 in second position), "00-99" or "A-Za-z"
				if (int appInd = bits.readBits(8); appInd < 100) // "00-09"
					result.append(ZXing::ToString(appInd, 2));
				else if ((appInd >= 165 && appInd <= 190) || (appInd >= 197 && appInd <= 222)) // "A-Za-z"
					result.push_back(appInd - 100);
				else
					error = FormatError("Invalid AIM Application Indicator");
				result.symbology.aiFlag = AIFlag::AIM; // see also above
				break;
			case CodecMode::STRUCTURED_APPEND:
				if (!result.empty() || structuredAppend.count != -1 || result.symbology.modifier > '1' || result.hasECI) {
					error = FormatError("Structured Append header at illegal position");
					break;
				}
				// sequence number and parity is added later to the result metadata
				// Read next 4 bits of index, 4 bits of symbol count, and 8 bits of parity data, then continue
				structuredAppend.index = bits.readBits(4);
				structuredAppend.count = bits.readBits(4) + 1;
				structuredAppend.id    = std::to_string(bits.readBits(8));
				if (structuredAppend.index >= structuredAppend.count)
					error = FormatError("Invalid Structured Append sequence");
				break;
			case CodecMode::ECI:
				if (version.isModel1()) {
					error = FormatError("QRCode Model 1 does not support ECI");
					break;
				}
				// Count doesn't apply to ECI
				if (auto eci = ParseECIValue(bits); eci != ECI::Unknown)
					result.switchEncoding(eci);
				else
					error = FormatError("Invalid ECI value");
				break;
			case CodecMode::HANZI: {
				// First handle Hanzi mode which does not start with character count
				// chinese mode contains a sub set indicator right after mode indicator
				if (int subset = bits.readBits(4); subset != 1) { // GB2312_SUBSET is the only supported one right now
					error = FormatError("Unsupported HANZI subset");
					break;
				}
				int count = bits.readBits(CharacterCountBits(mode, version));
				error = DecodeHanziSegment(bits, count, result);
				break;
			}
			case CodecMode::INVALID:
				error = FormatError("Invalid CodecMode");
				break;
			default: {
				// "Normal" QR code modes:
				// How many characters will follow, encoded in this mode?
				int count = bits.readBits(CharacterCountBits(mode, version));
				switch (mode) {
				case CodecMode::NUMERIC:      DecodeNumericSegment(bits, count, result); break;
				case CodecMode::ALPHANUMERIC: error = DecodeAlphanumericSegment(bits, count, result); break;
				case CodecMode::BYTE:         DecodeByteSegment(bits, count, result); break;
				case CodecMode::KANJI:        error = DecodeKanjiSegment(bits, count, result); break;
				default:                      error = FormatError("Invalid CodecMode"); break;
				}
				break;
			}
			}
	}
	if (bits.hasError() && !error)
		error = FormatError("Truncated bit stream");

	return DecoderResult(std::move(result))
		.setError(std::move(error))
		.setEcLevel(ToString(ecLevel))
		.setVersionNumber(version.versionNumber())
		.setStructuredAppend(structuredAppend);
}

DecoderResult Decode(const BitMatrix& bits)
{
	if (!Version::HasValidSize(bits))
		return FormatError("Invalid symbol size");

	auto formatInfo = ReadFormatInformation(bits);
	if (!formatInfo.isValid())
		return FormatError("Invalid format information");

	const Version* pversion = ReadVersion(bits, formatInfo.type());
	if (!pversion)
		return FormatError("Invalid version");

	const Version& version = *pversion;

	// Read codewords
	ByteArray codewords = ReadCodewords(bits, version, formatInfo);
	if (codewords.empty())
		return FormatError("Failed to read codewords");

	// Separate into data blocks
	std::vector<DataBlock> dataBlocks = DataBlock::GetDataBlocks(codewords, version, formatInfo.ecLevel);
	if (dataBlocks.empty())
		return FormatError("Failed to get data blocks");

	// Count total number of data bytes
	const auto op = [](auto totalBytes, const auto& dataBlock){ return totalBytes + dataBlock.numDataCodewords();};
	const auto totalBytes = Reduce(dataBlocks, int{}, op);
	ByteArray resultBytes(totalBytes);
	auto resultIterator = resultBytes.begin();
	double uec = 1.0;

	// Error-correct and copy data blocks together into a stream of bytes
	Error error;
	for (auto& dataBlock : dataBlocks)
	{
		ByteArray& codewordBytes = dataBlock.codewords();
		int numDataCodewords = dataBlock.numDataCodewords();
		auto blockUEC = ReedSolomonDecode(RSField::QRCode, codewordBytes, Size(codewordBytes) - numDataCodewords);

		if (!blockUEC)
			error = ChecksumError();

		uec = std::min(uec, blockUEC.value_or(0.0));

		resultIterator = std::copy_n(codewordBytes.begin(), numDataCodewords, resultIterator);
	}

	auto versionStr = version.isRMQR() ? "R" + ToString(Version::SymbolSize(version.versionNumber(), version.type()), true)
									   : (version.isMicro() ? "M" : "") + std::to_string(version.versionNumber());

	// Decode the contents of that stream of bytes
	auto ret = DecodeBitStream(std::move(resultBytes), version, formatInfo.ecLevel)
		.setIsMirrored(formatInfo.isMirrored)
		.addExtra(BarcodeExtra::DataMask, formatInfo.dataMask, uint8_t(255))
		.addExtra(BarcodeExtra::UEC, uec, -1.0)
		.addExtra(BarcodeExtra::Version, versionStr)
		;
	if (error)
		ret.setError(error);
	return ret;
}

} // namespace ZXing::QRCode
