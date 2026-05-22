#include "TestUsmVideoBlocks.h"
#include "BitReader.h"

TestUsmVideoBlocks::TestUsmVideoBlocks(bool tryCrack, unsigned long long key)
	: tryCrack(tryCrack)
	, width(0)
	, height(0)
	, spfDenominator(0)
	, spfNumerator(0)
	, numBlocks(0)
	, profileLow(-1)
	, profileHigh(-1)
	, bitDepthFlag(-1)
	, colorspace(-1)
	, yuvRangeFlag(-1)
	, subsamplingX(-1)
	, subsamplingY(-1)
	, log2TileCols(-1)
	, log2TileRows(-1)
	, compressedHeaderSize(0)
{
	mask.fill(0);
	if (tryCrack) {
		crypt.initForPartialDecrypt();
		isMaskKnown.fill(0);
	}
	else {
		crypt.init(key);
		isMaskKnown.fill(0xFF);
	}
}

bool parseBitdepthColorspaceSampling(TestUsmVideoBlocks& self, BitReader& br, bool printOutput, unsigned char profile) {
	if (profile >= 2) {
		if (!br.readFixedBitsBEIfPresent(self.bitDepthFlag, 1, "bitDepthFlag")) return false;
	}
	if (!br.readFixedBitsBEIfPresent(self.colorspace, 3, "colorspace")) return false;
	if (self.colorspace != 7) {
		if (!br.readFixedBitsBEIfPresent(self.yuvRangeFlag, 1, "yuvRangeFlag")) return false;
		if (profile == 1 || profile == 3) {
			if (!br.readFixedBitsBEIfPresent(self.subsamplingX, 1, "subsamplingX")) return false;
			if (!br.readFixedBitsBEIfPresent(self.subsamplingY, 1, "subsamplingY")) return false;
			if (!br.readFixedBit(0, "RESERVED_ZERO")) return false;
		}
	}
	else {
		if (profile == 1 || profile == 3) {
			if (!br.readFixedBit(0, "RESERVED_ZERO")) return false;
		}
		else {
			printf("Error: profile (%u) should be 1 or 3 when colorspace is %d\n", profile, self.colorspace);
			return false;
		}
	}

	if (printOutput) {
		printf("bitDepthFlag=%d colorspace=%d yuvRangeFlag=%d subsamplingX=%d subsamplingY=%d\n",
			self.bitDepthFlag, self.colorspace, self.yuvRangeFlag, self.subsamplingX, self.subsamplingY);
	}

	return true;
}

unsigned int numBits(unsigned int n) {
	unsigned int bits = 0;
	while (n > 0) {
		n >>= 1;
		bits++;
	}
	return bits;
}

bool parseTiles(TestUsmVideoBlocks& self, BitReader& br, bool printOutput) {
	unsigned int superblocks = (self.width + 63) / 64;
	unsigned char min_log2_tile_cols = numBits((superblocks - 1) / 64);
	unsigned char max_log2_tile_cols = numBits(superblocks / 4 / 2);
	unsigned char max_ones = max_log2_tile_cols - min_log2_tile_cols;
	self.log2TileCols = min_log2_tile_cols;

	while (max_ones--) {
		char c = br.readBit();
		if (c < 0) return false;
		if (c == 0) break;
		self.log2TileCols++;
	}

	self.log2TileRows = br.readBit();
	if (self.log2TileRows < 0) return false;
	if (self.log2TileRows) {
		char c = br.readBit();
		if (c < 0) return false;
		self.log2TileRows += c;
	}

	if (printOutput) {
		printf("log2TileCols=%d log2TileRows=%d\n", self.log2TileCols, self.log2TileRows);
	}

	return true;
}

// NOTE: We assume there is no scaling, so the width and height should be equal to that in ivf header.
bool parseFrameSize(TestUsmVideoBlocks& self, BitReader& br, bool printOutput) {
	if (!br.readFixedBitsBE(self.width - 1, 16, "width")) return false;
	if (!br.readFixedBitsBE(self.height - 1, 16, "height")) return false;
	if (!br.readFixedBit(0, "hasScaling")) return false;

	return true;
}

// NOTE: We assume there is no scaling, so the width and height should be equal to that in ivf header.
bool parseFrameSizeFromRefs(TestUsmVideoBlocks& self, BitReader& br, bool printOutput) {
	char sizeInRefs = 0;
	for (int i = 0; i < 3; i++) {
		sizeInRefs = br.readBit();
		if (sizeInRefs < 0) return false;
		if (sizeInRefs) break;
	}
	if (sizeInRefs == 0) {
		if (!br.readFixedBitsBE(self.width - 1, 16, "width")) return false;
		if (!br.readFixedBitsBE(self.height - 1, 16, "height")) return false;
	}
	if (!br.readFixedBit(0, "hasScaling")) return false;

	return true;
}

bool parseUncompressedHeader(TestUsmVideoBlocks& self, BitReader& br, bool printOutput) {
	self.log2TileCols = -1;
	self.log2TileRows = -1;
	self.compressedHeaderSize = 0;

	char c = 0;

	if (!br.readFixedBitsBE(0x2, 2, "FRAME_MARKER")) return false;
	if (!br.readFixedBitsBEIfPresent(self.profileLow, 1, "profileLow")) return false;
	if (!br.readFixedBitsBEIfPresent(self.profileHigh, 1, "profileHigh")) return false;
	unsigned char profile = self.profileLow | (self.profileHigh << 1);
	if (profile == 3) {
		if (!br.readFixedBit(0, "RESERVED_ZERO")) return false;
	}
	char showExistingFrame = br.readBit();
	if (showExistingFrame < 0) return false;
	if (showExistingFrame) {
		br.skipBits(3);
		if (printOutput) {
			printf("VP9 header, profile=%u showExistingFrame=%d\n", profile, showExistingFrame);
		}
		return true;
	}
	char frameType = br.readBit();
	if (frameType < 0) return false;
	char showFrame = br.readBit();
	if (showFrame < 0) return false;
	char errResilientMode = br.readBit();
	if (errResilientMode < 0) return false;
	if (printOutput) {
		printf("VP9 header, profile=%u frameType=%d showFrame=%d errResilientMode=%d\n", profile, frameType, showFrame, errResilientMode);
	}
	if (frameType == 0) {
		if (!br.readFixedBitsBE(0x498342, 24, "SYNC_CODE")) return false;
		if (!parseBitdepthColorspaceSampling(self, br, printOutput, profile)) return false;
		if (!parseFrameSize(self, br, printOutput)) return false;
	}
	else {
		char intraOnly = 0;
		if (showFrame == 0) {
			intraOnly = br.readBit();
			if (intraOnly < 0) return false;
		}
		if (errResilientMode == 0) {
			br.skipBits(2);
		}
		if (intraOnly) {
			if (!br.readFixedBitsBE(0x498342, 24, "SYNC_CODE")) return false;
			if (profile > 0) {
				if (!parseBitdepthColorspaceSampling(self, br, printOutput, profile)) return false;
			}
			br.skipBits(8);
			if (!parseFrameSize(self, br, printOutput)) return false;
		}
		else {
			br.skipBits(20);
			if (!parseFrameSizeFromRefs(self, br, printOutput)) return false;
			br.skipBits(1);
			// parse interp filter
			char filterSwitchable = br.readBit();
			if (filterSwitchable < 0) return false;
			if (filterSwitchable == 0) {
				br.skipBits(2);
			}
		}
	}
	if (errResilientMode == 0) {
		br.skipBits(2);
	}
	br.skipBits(2);
	// parse loop filter
	br.skipBits(9);
	c = br.readBit(); // mode_ref_delta_enabled
	if (c < 0) return false;
	if (c) {
		c = br.readBit(); // mode_ref_delta_update
		if (c < 0) return false;
		if (c) {
			for (int i = 0; i < 6; i++) {
				c = br.readBit();
				if (c < 0) return false;
				if (c) br.skipBits(7);
			}
		}
	}
	// parse quantization
	int base_qindex = br.readBitsBE(8);
	if (base_qindex < 0) return false;
	if (printOutput) {
		printf("base_qindex=%d\n", base_qindex);
	}
	for (int i = 0; i < 3; i++) {
		c = br.readBit();
		if (c < 0) return false;
		if (c) br.skipBits(5);
	}
	// parse segmentation
	c = br.readBit(); // enabled
	if (c < 0) return false;
	if (c) {
		c = br.readBit(); // update_map
		if (c < 0) return false;
		if (c) {
			for (int i = 0; i < 7; i++) {
				c = br.readBit();
				if (c < 0) return false;
				if (c) br.skipBits(9);
			}
			c = br.readBit(); // temporal_update
			if (c < 0) return false;
			if (c) {
				for (int i = 0; i < 3; i++) {
					c = br.readBit();
					if (c < 0) return false;
					if (c) br.skipBits(9);
				}
			}
		}
		c = br.readBit(); // update_data
		if (c < 0) return false;
		if (c) {
			const unsigned char numBits[] = { 9, 7, 2, 0 };
			br.skipBits(1); // abs_delta
			for (int i = 0; i < 8; i++) {
				for (int j = 0; j < 4; j++) {
					c = br.readBit(); // feature_enabled
					if (c < 0) return false;
					if (c) {
						br.skipBits(numBits[j]);
					}
				}
			}
		}
	}
	// parse tiles
	if (!parseTiles(self, br, printOutput)) return false;

	int sz = br.readBitsBE(16);
	if (sz < 0) return false;
	self.compressedHeaderSize = sz;

	return true;
}

void testVP9Frame(TestUsmVideoBlocks& self, BitReader& br, bool printOutput) {
	const unsigned int oldOffset = br.offset;

	if (!parseUncompressedHeader(self, br, printOutput)) return;

	if (!br.readToNextByte()) return;

	unsigned int uncompressedHeaderSize = br.offset - oldOffset;

	if (printOutput) {
		printf("End of VP9 header, uncompressed=%u compressed=%u\n", uncompressedHeaderSize, self.compressedHeaderSize);
	}

	if (br.offset + self.compressedHeaderSize > br.size) {
		printf("Error: VP9 frame size (%u) is larger than available data size (%u)\n", uncompressedHeaderSize + self.compressedHeaderSize, br.size - oldOffset);
		return;
	}

	// skip compressed header
	br.offset += self.compressedHeaderSize;

	// parse size of tiles in compressed frame data
	if (self.log2TileCols >= 0 && self.log2TileRows >= 0) {
		unsigned int numTiles = 1UL << (self.log2TileCols + self.log2TileRows);
		if (numTiles >= 2) {
			for (unsigned int i = 0; i < numTiles - 1; i++) {
				const unsigned int oldOffset = br.offset;
				const unsigned int minRemainingSize = (numTiles - 1 - i) * 5; // includes length of current tile (4), length and data (at least 1) of remaining tiles
				if (br.size < oldOffset + minRemainingSize) {
					printf("Error: remaining data too small (should be at least %u)\n", minRemainingSize);
					return;
				}
				const unsigned int bits = numBits(br.size - oldOffset - minRemainingSize);
				if (bits < 32) {
					br.seek(oldOffset);
					if (!br.readFixedBitsBE(0, 32 - bits, "beyond maximal possible tile size")) return;
				}
				unsigned int tileSize = 0;
				if (!br.readBEAt(oldOffset, tileSize, 4)) return;
				if (printOutput) {
					printf("tileSize[%u]=4+%u\n", i, tileSize);
				}
				br.seek(oldOffset + tileSize + 4);
			}
			if (br.size <= br.offset) {
				printf("Error: remaining data too small (should be at least 1)\n");
				return;
			}
			if (printOutput) {
				printf("tileSize[%u]=%u\n", numTiles - 1, br.size - br.offset);
			}
		}
	}
}

void testVP9Block(TestUsmVideoBlocks& self, BitReader& br, bool printOutput) {
	if (br.size <= br.offset) return;

	std::vector<unsigned int> frameSizes;

	// parse superframe

	int tmp = br.readByteAt(br.size - 1);

	if (tmp > 0 && (tmp & 0xE0) == 0xC0) {
		unsigned int sizeInBytes = ((tmp >> 3) & 0x3) + 1;
		unsigned int numFrames = (tmp & 0x7) + 1;
		unsigned int headerSize = 2 + sizeInBytes * numFrames;
		if (printOutput) {
			printf("Superframe: headerSize=%u numFrames=%u sizeInBytes=%u\n", headerSize, numFrames, sizeInBytes);
		}
		// note that each frame should be at least 1 byte
		if (br.size < br.offset + headerSize + numFrames) {
			printf("Error: block size %u too small (should be at least %u)\n", br.size - br.offset, headerSize + numFrames);
			return;
		}
		if (!br.readFixedByteAt(br.size - headerSize, (unsigned char)tmp, "SUPERFRAME_MARKER")) return;
		const unsigned int offset = br.size - headerSize + 1;
		unsigned int totalSize = 0;
		const unsigned int totalSizeExpected = br.size - br.offset - headerSize;
		const unsigned int oldOffset = br.offset;
		const unsigned int maxBits = std::min<unsigned int>(numBits(totalSizeExpected - numFrames + 1), sizeInBytes * 8);
		// The bits beyond maxBits should be all zero
		for (unsigned int i = 0; i < numFrames; i++) {
			if (maxBits & 7) {
				br.seek(offset + i * sizeInBytes + (maxBits >> 3));
				if (!br.readFixedBitsBE(0, 8 - (maxBits & 7), "beyond maximal possible frame size")) return;
			}
			for (unsigned int j = (maxBits + 7) >> 3; j < sizeInBytes; j++) {
				if (!br.readFixedByteAt(offset + i * sizeInBytes + j, 0, "beyond maximal possible frame size")) return;
			}
		}
		// Test how many bits can we know
		unsigned int knownBits = 0; int unknownIndex = -1;
		if (self.tryCrack) {
			for (unsigned int j = 0; j < sizeInBytes * 8; j++) {
				int idx = -1; // -1=all known, -2=at least two are unknown, >=0 exact this index is unknown
				for (unsigned int i = 0; i < numFrames; i++) {
					bool known = false;
					auto maskIndex = br.sizeExceedThreshold ? UsmVideoDecrypt::getMaskIndex(offset + i * sizeInBytes + (j >> 3)) : -1;
					if (maskIndex < 0) {
						known = true;
					}
					else {
						known = ((self.isMaskKnown[maskIndex] >> (j & 7)) & 1) != 0;
					}
					if (!known) {
						if (idx == -1) {
							idx = i;
						}
						else {
							idx = -2;
							break;
						}
					}
				}
				if (idx != -1) {
					unknownIndex = idx;
					break;
				}
				knownBits++;
			}
		}
		else {
			knownBits = sizeInBytes * 8;
		}
		if (unknownIndex >= -1) knownBits++;
		if (unknownIndex < 0) unknownIndex = numFrames - 1;
		if (knownBits >= sizeInBytes * 8) {
			// All bits are known
			for (unsigned int i = 0; i < numFrames; i++) {
				unsigned int frameSize = 0;
				if (i != unknownIndex) {
					if (!br.readLEAt(offset + i * sizeInBytes, frameSize, sizeInBytes)) {
						printf("Error: failed to read frameSize[%d], which should not happen\n", i);
						return;
					}
					if (printOutput) {
						printf("frameSize[%d]=%u\n", i, frameSize);
					}
				}
				totalSize += frameSize;
				frameSizes.push_back(frameSize);
			}
			if (totalSize >= totalSizeExpected) {
				printf("Error: Total frame size without frame %d (%u) should be smaller than expected size (%u)\n", unknownIndex, totalSize, totalSizeExpected);
				return;
			}
			unsigned int frameSize = totalSizeExpected - totalSize;
			if (!br.readFixedLEAt(offset + unknownIndex * sizeInBytes, frameSize, sizeInBytes, "frameSize")) return;
			if (printOutput) {
				printf("frameSize[%d]=%u\n", unknownIndex, frameSize);
			}
			frameSizes[unknownIndex] = frameSize;
		}
		else {
			tmp = 0;
			if (knownBits > 0) {
				// Restore partial data from known bits
				for (unsigned int i = 0; i < numFrames; i++) {
					unsigned int frameSize = 0; // only contains partial data of frame size, which is smaller or equal to the actual frame size
					if (i != unknownIndex) {
						if (knownBits >= 8) {
							if (!br.readLEAt(offset + i * sizeInBytes, frameSize, knownBits >> 3)) {
								printf("Error: failed to read frameSize[%d], which should not happen\n", i);
								return;
							}
						}
						if (knownBits & 7) {
							br.seek(offset + i * sizeInBytes + (knownBits >> 3), 8 - (knownBits & 7));
							int c = br.readBitsBE(knownBits & 7);
							if (c < 0) {
								printf("Error: failed to read frameSize[%d], which should not happen\n", i);
								return;
							}
							frameSize |= ((unsigned int)c) << (knownBits & ~7);
						}
					}
					totalSize += frameSize;
				}
				// note that totalSize is smaller or equal to the actual total size
				if (totalSize >= totalSizeExpected) {
					printf("Error: Total frame size without frame %d (%u) should be smaller than expected size (%u)\n", unknownIndex, totalSize, totalSizeExpected);
					return;
				}
				unsigned int frameSize = totalSizeExpected - totalSize;
				if (knownBits >= 8) {
					if (!br.readFixedLEAt(offset + unknownIndex * sizeInBytes, frameSize, knownBits >> 3, "frameSize")) return;
				}
				if (knownBits & 7) {
					br.seek(offset + unknownIndex * sizeInBytes + (knownBits >> 3), 8 - (knownBits & 7));
					if (!br.readFixedBitsBE(frameSize >> (knownBits & ~7), knownBits & 7, "frameSize")) return;
				}
			}
		}
		// Restore the offset
		br.seek(oldOffset);
	}
	else {
		tmp = 0;
	}
	
	if (tmp <= 0) {
		// assume to be only one frame
		frameSizes.clear();
		frameSizes.push_back(br.size - br.offset);
	}

	for (auto length : frameSizes) {
		BitReader br2 = br; br2.size = br.offset + length; // Copy a reader with smaller size
		testVP9Frame(self, br2, printOutput);
		br.offset += length;
	}
}

void testIvfBlock(TestUsmVideoBlocks& self, BitReader& br, bool printOutput) {
	if (br.size < br.offset + 12) {
		printf("Error: Ivf block size %u too small (should be at least 12)\n", br.size - br.offset);
		return;
	}

	// Detect ivf header, which is usually not encrypted

	unsigned int tmp;
	if (!br.readLEAt(br.offset, tmp, 4)) return;

	if (tmp == 0x46494B44) {
		unsigned int length;
		if (!br.readLEAt(br.offset + 6, length, 2)) return;
		if (length < 32) {
			printf("Error: Ivf header size %u too small (should be at least 32)\n", length);
			return;
		}
		if (br.size < br.offset + length) {
			printf("Error: Ivf block size %u too small (should be at least the header size %u)\n", br.size - br.offset, length);
			return;
		}
		else {
			if (!br.readLEAt(br.offset + 8, tmp, 4)) return;
			if (tmp != 0x30395056) {
				printf("Error: Currently only VP9 is supported\n");
				return;
			}
			if (!br.readLEAt(br.offset + 12, self.width, 2)) return;
			if (!br.readLEAt(br.offset + 14, self.height, 2)) return;
			if (!br.readLEAt(br.offset + 16, self.spfDenominator, 4)) return;
			if (!br.readLEAt(br.offset + 20, self.spfNumerator, 4)) return;
			if (!br.readLEAt(br.offset + 24, self.numBlocks, 4)) return;
			if (printOutput) {
				printf("Header: length=%u width=%u height=%u fps=%u/%u blocks=%u\n", length, self.width, self.height, self.spfDenominator, self.spfNumerator, self.numBlocks);
			}
		}
		br.offset += length;
	}

	// Detect ivf blocks, typically there is only one block so the header is also usually not encrypted

	while (br.offset < br.size) {
		if (br.size < br.offset + 12) {
			printf("Error: remaining data %u too small (should be at least 12)\n", br.size - br.offset);
			return;
		}
		unsigned int length;
		unsigned long long timestamp;
		if (!br.readLEAt(br.offset, length, 4)) return;
		if (!br.readLEAt(br.offset + 4, timestamp, 8)) return;
		if (printOutput) {
			printf("Block: length=%u, timestamp=%s\n", length, std::to_string(timestamp).c_str());
		}
		br.offset += 12;
		if (br.size < br.offset + length) {
			printf("Error: remaining data %u too small (should be at least %u)\n", br.size - br.offset, length);
			return;
		}
		BitReader br2 = br; br2.size = br.offset + length; // Copy a reader with smaller size
		testVP9Block(self, br2, printOutput);
		br.offset += length;
	}
}

bool TestUsmVideoBlocks::testUsmVideoBlocks(FILE *f, const std::vector<UsmBlockInfo>& info, unsigned char dataType, bool printOutput) {
	unsigned int blocks = 0, size = 0;

	for (auto i : info) {
		if (i.signature == 0x56465340 && i.dataType == dataType && i.size > 0) {
			std::vector<unsigned char> data(i.size);
			fseek(f, i.offset, SEEK_SET);
			unsigned int readCount = fread(data.data(), 1, i.size, f);
			if (readCount < i.size) {
				printf("Error: only read %u bytes (%u expected) at offset %u\n", readCount, i.size, i.offset);
				return false;
			}
			if (printOutput) {
				printf("%s\n", i.toString().c_str());
			}
			crypt.decryptVideoBlock(data.data(), i.size);
			BitReader br(data.data(), i.size);
			if (tryCrack) {
				br.setMask(mask.data(), isMaskKnown.data());
			}
			testIvfBlock(*this, br, printOutput);
			blocks++;
			size += i.size;
		}
	}

	if (printOutput) {
		printf("Tested %u blocks (%u bytes) of dataType=%u\n", blocks, size, dataType);
	}

	return true;
}

long long TestUsmVideoBlocks::getKey() const {
	if (tryCrack) {
		for (int i = 0; i < 7; i++) {
			if (isMaskKnown[i] != 0xFF) return -1;
		}
		return ((unsigned long long)mask[0])
			| (((unsigned long long)mask[1]) << 8)
			| (((unsigned long long)mask[2]) << 16)
			| (((unsigned long long)(unsigned char)(mask[3] + 0x34)) << 24)
			| (((unsigned long long)(unsigned char)(mask[4] - 0xF9)) << 32)
			| (((unsigned long long)(unsigned char)(mask[5] ^ 0x13)) << 40)
			| (((unsigned long long)(unsigned char)(mask[6] - 0x61)) << 48);
	}
	else {
		return -1;
	}
}

bool TestUsmVideoBlocks::expandMask() {
	// a[0x07] = a[0x00] ^ 0xFF; // = k[0] ^ 0xFF = 0xFF - k[0]
	if (!expandXorConst(0x07, 0x00, 0xFF)) return false;

	// a[0x08] = a[0x02] + a[0x01]; // = k[1] + k[2]
	if (!expandAdd(0x08, 0x02, 0x01)) return false;

	// a[0x09] = a[0x01] - a[0x07]; // = k[0] + k[1] + 1
	if (!expandAdd(0x01, 0x09, 0x07)) return false;

	// a[0x0A] = a[0x02] ^ 0xFF; // = k[2] ^ 0xFF = 0xFF - k[2]
	if (!expandXorConst(0x0A, 0x02, 0xFF)) return false;

	// a[0x0B] = a[0x01] ^ 0xFF; // = k[1] ^ 0xFF = 0xFF - k[1]
	if (!expandXorConst(0x0B, 0x01, 0xFF)) return false;

	// a[0x0C] = a[0x0B] + a[0x09]; // = k[0]
	if (!expandAdd(0x0C, 0x0B, 0x09)) return false;
	if (!expandXorConst(0x0C, 0x00, 0x00)) return false;

	// a[0x0D] = a[0x08] - a[0x03]; // = k[1] + k[2] - k[3]
	if (!expandAdd(0x08, 0x0D, 0x03)) return false;

	// a[0x0E] = a[0x0D] ^ 0xFF; // = 0xFF - k[1] - k[2] + k[3]
	if (!expandXorConst(0x0E, 0x0D, 0xFF)) return false;

	// a[0x0F] = a[0x0A] - a[0x0B]; // = k[1] - k[2]
	if (!expandAdd(0x0A, 0x0F, 0x0B)) return false;
	if (!expandAdd(0x01, 0x0F, 0x02)) return false;

	// a[0x10] = a[0x08] - a[0x0F]; // = k[2] << 1
	if (!expandAdd(0x08, 0x10, 0x0F)) return false;
	if (!expandShl(0x10, 0x02, 1)) return false;

	// a[0x11] = a[0x10] ^ a[0x07]; // = k[0] ^ (k[2] << 1) ^ 0xFF
	if (!expandXor(0x11, 0x10, 0x07)) return false;

	// a[0x12] = a[0x0F] ^ 0xFF; // = 0xFF - k[1] + k[2]
	if (!expandXorConst(0x12, 0x0F, 0xFF)) return false;

	// a[0x13] = a[0x03] ^ 0x10; // = k[3] ^ 0x10
	if (!expandXorConst(0x13, 0x03, 0x10)) return false;

	// a[0x14] = a[0x04] - 0x32; // = k[4] - 0x32
	if (!expandAddConst(0x14, 0x04, 0xCE)) return false;

	// a[0x15] = a[0x05] + 0xED; // = k[5] + 0xED
	if (!expandAddConst(0x15, 0x05, 0xED)) return false;

	// a[0x16] = a[0x06] ^ 0xF3; // = k[6] ^ 0xF3
	if (!expandXorConst(0x16, 0x06, 0xF3)) return false;

	// a[0x17] = a[0x13] - a[0x0F]; // = (k[3] ^ 0x10) - k[1] + k[2]
	if (!expandAdd(0x13, 0x17, 0x0F)) return false;

	// a[0x18] = a[0x15] + a[0x07]; // = k[5] + 0xEC - k[0]
	if (!expandAdd(0x18, 0x15, 0x07)) return false;

	// a[0x19] = 0x21 - a[0x13]; // = 0x21 - (k[3] ^ 0x10)
	if (!expandConstSub(0x19, 0x13, 0x21)) return false;

	// a[0x1A] = a[0x14] ^ a[0x17]; // = ...
	if (!expandXor(0x1A, 0x14, 0x17)) return false;

	// a[0x1B] = a[0x16] + a[0x16]; // = (k[6] ^ 0xF3) << 1
	if (!expandShl(0x1B, 0x16, 1)) return false;

	// a[0x1C] = a[0x17] + 0x44; // = (k[3] ^ 0x10) - k[1] + k[2] + 0x44
	if (!expandAddConst(0x1C, 0x17, 0x44)) return false;

	// a[0x1D] = a[0x03] + a[0x04]; // = k[3] + k[4]
	if (!expandAdd(0x1D, 0x03, 0x04)) return false;

	// a[0x1E] = a[0x05] - a[0x16]; // = k[5] - (k[6] ^ 0xF3)
	if (!expandAdd(0x05, 0x1E, 0x16)) return false;

	// a[0x1F] = a[0x1D] ^ a[0x13]; // = (k[3] + k[4]) ^ k[3] ^ 0x10
	if (!expandXor(0x1F, 0x1D, 0x13)) return false;

	return true;
}

bool TestUsmVideoBlocks::setMask(int i, unsigned char value, unsigned char known) {
	const unsigned char k = isMaskKnown[i] & known;

	if ((mask[i] & k) != (value & k)) {
		printf("Error: a[%d] (0x%02X, known=0x%02X) = (0x%02X, known=0x%02X) is not possible\n", i, mask[i], isMaskKnown[i], value, known);
		return false;
	}

	mask[i] |= value & known;
	isMaskKnown[i] |= known;

	return true;
}

bool TestUsmVideoBlocks::setMaskByPossibility(int i, const unsigned char* possibility, unsigned int bits) {
	for (unsigned int k = 0; k < bits; k++) {
		if ((possibility[0] >> k) & 1) {
			if ((possibility[1] >> k) & 1) {
				// can't determine, skip
			}
			else {
				// it's 0
				if (!setMask(i, 0, 1 << k)) return false;
			}
		}
		else {
			if ((possibility[1] >> k) & 1) {
				// it's 1
				if (!setMask(i, 1 << k, 1 << k)) return false;
			}
			else {
				// no solution
				printf("Error: the bit %d of a[%d] (0x%02X, known=0x%02X) has no solution\n", k, i, mask[i], isMaskKnown[i]);
				return false;
			}
		}
	}

	return true;
}

bool TestUsmVideoBlocks::expandXorConst(int i, int j, unsigned char c) {
	const bool ret = setMask(i, mask[j] ^ c, isMaskKnown[j]) && setMask(j, mask[i] ^ c, isMaskKnown[i]);

	if (!ret) {
		printf("Error: a[%d] (0x%02X, known=0x%02X) = a[%d] (0x%02X, known=0x%02X)", i, mask[i], isMaskKnown[i], j, mask[j], isMaskKnown[j]);
		if (c) {
			printf(" ^ 0x%02X", c);
		}
		printf(" is not possible\n");
	}

	return ret;
}

bool TestUsmVideoBlocks::expandXor(int i, int j, int k) {
	const bool ret = setMask(i, mask[j] ^ mask[k], isMaskKnown[j] & isMaskKnown[k])
		&& setMask(j, mask[i] ^ mask[k], isMaskKnown[i] & isMaskKnown[k])
		&& setMask(k, mask[i] ^ mask[j], isMaskKnown[i] & isMaskKnown[j]);

	if (!ret) {
		printf("Error: a[%d] (0x%02X, known=0x%02X) = a[%d] (0x%02X, known=0x%02X) ^ a[%d] (0x%02X, known=0x%02X) is not possible\n",
			i, mask[i], isMaskKnown[i], j, mask[j], isMaskKnown[j], k, mask[k], isMaskKnown[k]);
	}

	return ret;
}

bool TestUsmVideoBlocks::expandAddConst(int i, int j, unsigned char c, unsigned int bits) {
	unsigned char possibility_i[2] = {}, possibility_j[2] = {};
	const unsigned int value_max = 1 << bits;

	for (unsigned int value_j = 0; value_j < value_max; value_j++) {
		unsigned int value_i = value_j + c;
		if ((value_i & isMaskKnown[i]) == (mask[i] & isMaskKnown[i]) && (value_j & isMaskKnown[j]) == (mask[j] & isMaskKnown[j])) {
			for (unsigned int k = 0; k < bits; k++) {
				possibility_i[(value_i >> k) & 1] |= 1 << k;
				possibility_j[(value_j >> k) & 1] |= 1 << k;
			}
		}
	}

	const bool ret = setMaskByPossibility(i, possibility_i, bits) && setMaskByPossibility(j, possibility_j, bits);

	if (!ret) {
		printf("Error: a[%d] (0x%02X, known=0x%02X) = a[%d] (0x%02X, known=0x%02X) + (0x%02X, known=0x%02X) is not possible\n",
			i, mask[i], isMaskKnown[i], j, mask[j], isMaskKnown[j], c, value_max - 1);
	}

	return ret;
}

bool TestUsmVideoBlocks::expandAdd(int i, int j, int k) {
	bool ret = true;

	if (ret) {
		unsigned int bits = 0;
		for (unsigned int x = 0; x < 8; x++) {
			if (((isMaskKnown[i] >> x) & 1) == 0) break;
			bits++;
		}
		if (bits > 0) ret = expandConstSub(j, k, mask[i], bits);
	}

	if (ret) {
		unsigned int bits = 0;
		for (unsigned int x = 0; x < 8; x++) {
			if (((isMaskKnown[j] >> x) & 1) == 0) break;
			bits++;
		}
		if (bits > 0) ret = expandAddConst(i, k, mask[j], bits);
	}

	if (ret) {
		unsigned int bits = 0;
		for (unsigned int x = 0; x < 8; x++) {
			if (((isMaskKnown[k] >> x) & 1) == 0) break;
			bits++;
		}
		if (bits > 0) ret = expandAddConst(i, j, mask[k], bits);
	}

	if (!ret) {
		printf("Error: a[%d] (0x%02X, known=0x%02X) = a[%d] (0x%02X, known=0x%02X) + a[%d] (0x%02X, known=0x%02X) is not possible\n",
			i, mask[i], isMaskKnown[i], j, mask[j], isMaskKnown[j], k, mask[k], isMaskKnown[k]);
	}

	return ret;
}

bool TestUsmVideoBlocks::expandConstSub(int i, int j, unsigned char c, unsigned int bits) {
	unsigned char possibility_i[2] = {}, possibility_j[2] = {};
	const unsigned int value_max = 1 << bits;

	for (unsigned int value_j = 0; value_j < value_max; value_j++) {
		unsigned int value_i = c - value_j;
		if ((value_i & isMaskKnown[i]) == (mask[i] & isMaskKnown[i]) && (value_j & isMaskKnown[j]) == (mask[j] & isMaskKnown[j])) {
			for (unsigned int k = 0; k < bits; k++) {
				possibility_i[(value_i >> k) & 1] |= 1 << k;
				possibility_j[(value_j >> k) & 1] |= 1 << k;
			}
		}
	}

	const bool ret = setMaskByPossibility(i, possibility_i, bits) && setMaskByPossibility(j, possibility_j, bits);

	if (!ret) {
		printf("Error: a[%d] (0x%02X, known=0x%02X) = (0x%02X, known=0x%02X) - a[%d] (0x%02X, known=0x%02X) is not possible\n",
			i, mask[i], isMaskKnown[i], c, value_max - 1, j, mask[j], isMaskKnown[j]);
	}

	return ret;
}

bool TestUsmVideoBlocks::expandShl(int i, int j, unsigned char c) {
	const bool ret = setMask(i, mask[j] << c, (isMaskKnown[j] << c) | ((1 << c) - 1))
		&& setMask(j, mask[i] >> c, isMaskKnown[i] >> c);

	if (!ret) {
		printf("Error: a[%d] (0x%02X, known=0x%02X) = a[%d] (0x%02X, known=0x%02X) << %d is not possible\n",
			i, mask[i], isMaskKnown[i], j, mask[j], isMaskKnown[j], c);
	}

	return ret;
}
