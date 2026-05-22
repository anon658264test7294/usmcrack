#pragma once

#include "UsmBlockInfo.h"
#include "UsmVideoDecrypt.h"
#include <stdio.h>
#include <array>
#include <vector>

// A class to parse VP9 data from video blocks and run known plaintext attack
struct TestUsmVideoBlocks {
	bool tryCrack;
	UsmVideoDecrypt crypt;
	std::array<unsigned char, 0x20> mask;
	std::array<unsigned char, 0x20> isMaskKnown;

	unsigned int width;
	unsigned int height;
	unsigned int spfDenominator;
	unsigned int spfNumerator;
	unsigned int numBlocks;

	char profileLow, profileHigh, bitDepthFlag, colorspace, yuvRangeFlag, subsamplingX, subsamplingY; // These should stay the same for all VP9 blocks
	char log2TileCols, log2TileRows;  unsigned int compressedHeaderSize; // These will change for each VP9 block

	TestUsmVideoBlocks(bool tryCrack, unsigned long long key = 0);

	// Test all video blocks with specified dataType in the given file. Optionally print the output to stdout. Run known plaintext attack if possible.
	bool testUsmVideoBlocks(FILE *f, const std::vector<UsmBlockInfo>& info, unsigned char dataType, bool printOutput);

	// Get the key obtained by known plaintext attack. Only works in tryCrack mode and the key is known. Returns -1 if failed.
	long long getKey() const;

	// Expand the mask according to constraints. Return false if there are contradictions. 
	bool expandMask();

	bool setMask(int i, unsigned char value, unsigned char known);

	bool setMaskByPossibility(int i, const unsigned char* possibility, unsigned int bits = 8);

	// Expand a[i] = a[j] ^ c (in particular c = 0 means a[i] = a[j])
	bool expandXorConst(int i, int j, unsigned char c);

	// Expand a[i] = a[j] ^ a[k]
	bool expandXor(int i, int j, int k);

	// Expand a[i] = a[j] + c
	bool expandAddConst(int i, int j, unsigned char c, unsigned int bits = 8);

	// Expand a[i] = a[j] + a[k]
	bool expandAdd(int i, int j, int k);

	// Expand a[i] = c - a[j]
	bool expandConstSub(int i, int j, unsigned char c, unsigned int bits = 8);

	// Expand a[i] = a[j] << c
	bool expandShl(int i, int j, unsigned char c);
};
