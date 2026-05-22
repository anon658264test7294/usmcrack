#include "BitReader.h"
#include "UsmVideoDecrypt.h"
#include <stdio.h>

BitReader::BitReader(const unsigned char* data, unsigned int size)
	: data(data)
	, size(size)
	, sizeExceedThreshold(size >= 0x240)
	, offset(0)
	, bitOffset(0)
	, mask(NULL)
	, isMaskKnown(NULL)
{
}

void BitReader::setMask(unsigned char* mask, unsigned char* isMaskKnown) {
	BitReader::mask = mask;
	BitReader::isMaskKnown = isMaskKnown;
}

void BitReader::seek(unsigned int offset, unsigned int bitOffset) {
	BitReader::offset = offset;
	BitReader::bitOffset = bitOffset;
}

int BitReader::readByteAt(unsigned int offset) const {
	if (offset >= size) {
		printf("Error: offset %u is out of range %u\n", offset, size);
		return -1;
	}

	int maskIndex = (mask && isMaskKnown && sizeExceedThreshold) ? UsmVideoDecrypt::getMaskIndex(offset) : -1;

	if (maskIndex >= 0) {
		return (isMaskKnown[maskIndex] == 0xFF) ? (data[offset] ^ mask[maskIndex]) : -1;
	}
	else {
		return data[offset];
	}
}

bool BitReader::readFixedByteAt(unsigned int offset, unsigned char value, const char* name) const {
	if (offset >= size) {
		printf("Error: offset %u is out of range %u\n", offset, size);
		return false;
	}

	int maskIndex = (mask && isMaskKnown && sizeExceedThreshold) ? UsmVideoDecrypt::getMaskIndex(offset) : -1;
	unsigned char c = data[offset];

	if (maskIndex >= 0) {
		unsigned char m = isMaskKnown[maskIndex];
		unsigned char c1 = (c ^ mask[maskIndex]) & m;
		unsigned char v1 = value & m;
		if (c1 != v1) {
			if (name) {
				printf("Error (%s): Got 0x%02X (mask=0x%02X) from offset %u, expected 0x%02X\n", name, c1, m, offset, v1);
			}
			else {
				printf("Error: Got 0x%02X (mask=0x%02X) from offset %u, expected 0x%02X\n", c1, m, offset, v1);
			}
			return false;
		}
		mask[maskIndex] = c ^ value;
		isMaskKnown[maskIndex] = 0xFF;
		return true;
	}
	else {
		if (c != value) {
			if (name) {
				printf("Error (%s): Got 0x%02X from offset %u, expected 0x%02X\n", name, c, offset, value);
			}
			else {
				printf("Error: Got 0x%02X from offset %u, expected 0x%02X\n", c, offset, value);
			}
			return false;
		}
		return true;
	}
}

int BitReader::readBit() {
	if (offset >= size) {
		printf("Error: offset %u is out of range %u\n", offset, size);
		return -1;
	}

	int ret = 0;
	int maskIndex = (mask && isMaskKnown && sizeExceedThreshold) ? UsmVideoDecrypt::getMaskIndex(offset) : -1;
	const unsigned int s = 7 - bitOffset;

	if (maskIndex >= 0) {
		if ((isMaskKnown[maskIndex] >> s) & 1) {
			ret = ((data[offset] ^ mask[maskIndex]) >> s) & 1;
		}
		else {
			ret = -1;
		}
	}
	else {
		ret = (data[offset] >> s) & 1;
	}

	bitOffset++;
	if (bitOffset >= 8) {
		bitOffset = 0;
		offset++;
	}

	return ret;
}

bool BitReader::readFixedBit(unsigned char value, const char* name) {
	if (offset >= size) {
		printf("Error: offset %u is out of range %u\n", offset, size);
		return false;
	}

	value &= 1;

	unsigned char readValue = 0;
	int maskIndex = (mask && isMaskKnown && sizeExceedThreshold) ? UsmVideoDecrypt::getMaskIndex(offset) : -1;
	const unsigned int s = 7 - bitOffset;

	if (maskIndex >= 0) {
		if ((isMaskKnown[maskIndex] >> s) & 1) {
			readValue = ((data[offset] ^ mask[maskIndex]) >> s) & 1;
		}
		else {
			readValue = value;
			mask[maskIndex] = (mask[maskIndex] & ~(1 << s)) | ((((data[offset] >> s) ^ value) & 1) << s);
			isMaskKnown[maskIndex] |= 1 << s;
		}
	}
	else {
		readValue = (data[offset] >> s) & 1;
	}

	bool ret = true;
	if (value != readValue) {
		if (name) {
			printf("Error (%s): Got %u from offset %u bit %u, expected %u\n", name, readValue, offset, s, value);
		}
		else {
			printf("Error: Got %u from offset %u bit %u, expected %u\n", readValue, offset, s, value);
		}
		ret = false;
	}

	bitOffset++;
	if (bitOffset >= 8) {
		bitOffset = 0;
		offset++;
	}

	return ret;
}

int BitReader::readBitsBE(unsigned int count) {
	int ret = 0;
	for (unsigned int i = 0; i < count; i++) {
		int c = readBit();
		if (c < 0) return -1;
		ret |= (c & 1) << (count - 1 - i);
	}
	return ret;
}

bool BitReader::readFixedBitsBE(unsigned int value, unsigned int count, const char* name) {
	for (unsigned int i = 0; i < count; i++) {
		if (!readFixedBit(value >> (count - 1 - i), name)) return false;
	}
	return true;
}

void BitReader::skipBits(unsigned int count) {
	bitOffset += count;
	offset += bitOffset >> 3;
	bitOffset &= 0x7;
}

bool BitReader::readToNextByte() {
	while (bitOffset != 0) {
		if (!readFixedBit(0, "readToNextByte")) return false;
	}
	return true;
}
