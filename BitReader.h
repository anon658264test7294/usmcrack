#pragma once

// A bit/byte reader with crypt support
struct BitReader {
	const unsigned char* data;
	unsigned int size;
	bool sizeExceedThreshold; // indicates that the original size is >= 0x240 so that the encryption is enabled
	unsigned int offset;
	unsigned int bitOffset; // 0-7, 0 means highest bit, 7 means lowest bit

	unsigned char* mask; // optional
	unsigned char* isMaskKnown; // optional

	BitReader(const unsigned char* data, unsigned int size);

	void setMask(unsigned char* mask, unsigned char* isMaskKnown);

	void seek(unsigned int offset, unsigned int bitOffset = 0);

	// Read a byte at specified offset, -1 means failed (possible reasons: invalid offset, or mask unknown)
	int readByteAt(unsigned int offset) const;

	// Read a byte at specified offset and compare it against a fixed value. Will update known mask.
	// Possible fail reasons: invalid offset, value mismatch
	bool readFixedByteAt(unsigned int offset, unsigned char value, const char* name = 0) const;

	template <class T>
	bool readLEAt(unsigned int offset, T& ret, int numBytes = sizeof(T)) const {
		ret = 0;
		for (int i = 0; i < numBytes; i++) {
			int c = readByteAt(offset + i);
			if (c < 0) return false;
			ret |= ((T)c) << (i * 8);
		}
		return true;
	}

	template <class T>
	bool readBEAt(unsigned int offset, T& ret, int numBytes = sizeof(T)) const {
		ret = 0;
		for (int i = 0; i < numBytes; i++) {
			int c = readByteAt(offset + i);
			if (c < 0) return false;
			ret |= ((T)c) << ((numBytes - 1 - i) * 8);
		}
		return true;
	}

	template <class T>
	bool readFixedLEAt(unsigned int offset, T value, int numBytes = sizeof(T), const char* name = 0) const {
		for (int i = 0; i < numBytes; i++) {
			unsigned char c = (unsigned char)(value >> (i * 8));
			if (!readFixedByteAt(offset + i, c, name)) return false;
		}
		return true;
	}

	template <class T>
	bool readFixedBEAt(unsigned int offset, T value, int numBytes = sizeof(T), const char* name = 0) const {
		for (int i = 0; i < numBytes; i++) {
			unsigned char c = (unsigned char)(value >> ((numBytes - 1 - i) * 8));
			if (!readFixedByteAt(offset + i, c, name)) return false;
		}
		return true;
	}

	// Read a bit at current position, then advance position by one.
	// Return -1 means failed (possible reasons: invalid offset, or mask unknown)
	int readBit();

	// Read a bit at current position, then advance position by one, and compare it against a fixed value. Will update known mask.
	// Possible fail reasons: invalid offset, value mismatch
	bool readFixedBit(unsigned char value, const char* name = 0);

	// Read some bits (at most 31) at current position, then advance position.
	// Return -1 means failed (possible reasons: invalid offset, or mask unknown)
	int readBitsBE(unsigned int count);

	// Read some bits (at most 32) at current position, then advance position, and compare it against a fixed value. Will update known mask.
	// Possible fail reasons: invalid offset, value mismatch
	bool readFixedBitsBE(unsigned int value, unsigned int count, const char* name = 0);

	// Skip some bits without reading them.
	void skipBits(unsigned int count);

	// Read bits, ensure they are zero, to next byte boundary.
	bool readToNextByte();

	// 'value' should be a signed integer type, 'count' should be at most 31,
	// if 'value' is < 0 then call 'readBitsBE' and store the value to 'value' if successful,
	// if 'value' is >= 0 then call 'readFixedBitsBE'.
	template <class T>
	bool readFixedBitsBEIfPresent(T& value, unsigned int count, const char* name = 0) {
		if (value < 0) {
			int tmp = readBitsBE(count);
			if (tmp < 0) return false;
			value = tmp;
		}
		else {
			if (!readFixedBitsBE(value, count, name)) return false;
		}
		return true;
	}
};
