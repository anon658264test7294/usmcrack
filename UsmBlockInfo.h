#pragma once

#include "UsmVideoDecrypt.h"
#include <stdio.h>
#include <string>
#include <vector>

struct UsmBlockInfo {
	unsigned int signature;
	unsigned int size; // The real size, computed by the data in the file
	unsigned int offset; // The real absolute offset, computed by the data in the file
	unsigned char chno;
	unsigned char dataType;
	unsigned int frameTime;
	unsigned int frameRate;

	std::string toString() const;
};

// Read all block information from a usm file.
bool loadUsmBlockInfo(FILE *f, std::vector<UsmBlockInfo>& out);

// Append all video blocks with specified dataType to output file. Only works when the encryption key is known.
bool extractUsmVideoBlocks(FILE *f, FILE *fout, const std::vector<UsmBlockInfo>& info, unsigned char dataType, const UsmVideoDecrypt& crypt);
