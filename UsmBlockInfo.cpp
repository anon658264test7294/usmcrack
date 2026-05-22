#include "UsmBlockInfo.h"
#include "util.h"

std::string UsmBlockInfo::toString() const {
	std::string ret = "\"";
	for (int i = 0; i < 4; i++) {
		unsigned char c = signature >> (i * 8);
		if (c == '\"' || c == '\\') {
			ret += "\\" + c;
		}
		else if (c >= 32 && c <= 126) {
			ret += c;
		}
		else {
			char tmp[8];
			sprintf(tmp, "\\x%02X", c);
			ret += tmp;
		}
	}
	ret += "\" size=" + std::to_string(size) + " offset=" + std::to_string(offset)
		+ " chno=" + std::to_string(chno) + " dataType=" + std::to_string(dataType)
		+ " frameTime=" + std::to_string(frameTime) + " frameRate=" + std::to_string(frameRate);
	return ret;
}

bool loadUsmBlockInfo(FILE *f, std::vector<UsmBlockInfo>& out) {
	fseek(f, 0, SEEK_END);
	unsigned int offset = 0;
	const unsigned int fileSize = ftell(f);
	fseek(f, 0, SEEK_SET);

	out.clear();

	while (offset < fileSize) {
		unsigned char buf[32];
		unsigned int readCount = fread(buf, 1, 32, f);
		if (readCount < 32) {
			printf("Error: only read %u bytes (32 expected) at offset %u\n", readCount, offset);
			return false;
		}
		offset += 32;

		UsmBlockInfo info = {};
		info.signature = readLE<unsigned int>(&(buf[0]));
		unsigned int dataSize = readBE<unsigned int>(&(buf[4]));
		unsigned int dataOffset = buf[9];
		unsigned int paddingSize = readBE<unsigned short>(&(buf[10]));
		info.chno = buf[12];
		info.dataType = buf[15];
		info.frameTime = readBE<unsigned int>(&(buf[16]));
		info.frameRate = readBE<unsigned int>(&(buf[20]));

		if (dataOffset < 0x18) {
			printf("Error: dataOffset %u too small, should be at least 24\n", dataOffset);
			return false;
		}

		if (dataOffset + paddingSize > dataSize) {
			printf("Error: dataSize %u too small, should be at least %u\n", dataSize, dataOffset + paddingSize);
			return false;
		}

		info.size = dataSize - dataOffset - paddingSize;
		info.offset = offset + (dataOffset - 0x18);
		fseek(f, dataSize - 0x18, SEEK_CUR);
		offset += dataSize - 0x18;

		if (offset > fileSize) {
			printf("Error: block exceeds end of file\n");
			return false;
		}

		out.push_back(info);
	}

	return true;
}

bool extractUsmVideoBlocks(FILE *f, FILE *fout, const std::vector<UsmBlockInfo>& info, unsigned char dataType, const UsmVideoDecrypt& crypt) {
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
			crypt.decryptVideoBlock(data.data(), i.size);
			fwrite(data.data(), 1, i.size, fout);
			blocks++;
			size += i.size;
		}
	}

	printf("Extracted %u blocks (%u bytes) of dataType=%u\n", blocks, size, dataType);

	return true;
}
