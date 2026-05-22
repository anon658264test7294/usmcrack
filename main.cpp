#include "main.h"
#include "TestUsmVideoBlocks.h"
#include "UsmBlockInfo.h"
#include "UsmVideoDecrypt.h"
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <array>
#include <string>
#include <vector>

void usage(const char* self) {
	printf("Usage: %s <options>... <input_file>\n"
		"Available options:\n"
		" -a <hex>\n"
		"    Specifies a 4-byte hex string which is lower 32-bit of the key in little endian format.\n"
		" -b <hex>\n"
		"    Specifies a 3-byte hex string which is higher 32-bit of the key in little endian format.\n"
		" -c, --crack\n"
		"    Try known plaintext attack on video blocks of specified dataType. With -t for verbose output.\n"
		" -d, --data-type <num>\n"
		"    Specifies the dataType of video blocks need to be extracted (default 0).\n"
		" -h, --help\n"
		"    Prints this message and quit.\n"
		" -k, --key <key>\n"
		"    Specifies the key, a 64-bit integer with only lower 56 bits used. Use 0xXX for hex input.\n"
		" -l, --list\n"
		"    Prints the list of blocks.\n"
		" -o, --output <file>\n"
		"    Decrypt the video blocks of specified dataType and output to specified file.\n"
		" -t, --test\n"
		"    Decrypt the video blocks of specified dataType and print test results.\n"
		, self);
}

void printKey(unsigned long long key) {
	printf("key: %s (0x%08X%08X) (-a %02X%02X%02X%02X -b %02X%02X%02X00)\n",
		std::to_string(key).c_str(), (unsigned int)(key >> 32), (unsigned int)key,
		(unsigned char)key, (unsigned char)(key >> 8), (unsigned char)(key >> 16), (unsigned char)(key >> 24),
		(unsigned char)(key >> 32), (unsigned char)(key >> 40), (unsigned char)(key >> 48));
}

int main(int argc, char** argv) {
	bool printUsage = false, printList = false, hasKey = false, tryCrack = false, test = false, crackFailed = false;
	unsigned char dataType = 0;
	unsigned long long key = 0;
	std::string inputFile, outputFile;

	for (int i = 1; i < argc; i++) {
		std::string s = argv[i];
		if (s.empty()) continue;
		if (s[0] == '-') {
			if (s == "-l" || s == "--list") {
				printList = true;
			}
			else if (s == "-k" || s == "--key") {
				i++;
				if (i >= argc) {
					printUsage = true;
					break;
				}
				key = strtoull(argv[i], NULL, 0) & ((1ULL << 56) - 1);
				hasKey = true;
			}
			else if (s == "-d" || s == "--data-type") {
				i++;
				if (i >= argc) {
					printUsage = true;
					break;
				}
				dataType = (unsigned char)strtol(argv[i], NULL, 0);
			}
			else if (s == "-o" || s == "--output") {
				i++;
				if (i >= argc) {
					printUsage = true;
					break;
				}
				outputFile = argv[i];
			}
			else if (s == "-t" || s == "--test") {
				test = true;
			}
			else if (s == "-c" || s == "--crack") {
				tryCrack = true;
			}
			else if (s == "-a") {
				i++;
				if (i >= argc) {
					printUsage = true;
					break;
				}
				std::string s = argv[i];
				if (s.size() < 8) {
					printf("Error: the input should be a hex string of length 8\n\n");
					printUsage = true;
					break;
				}
				key &= ~((1ULL << 32) - 1);
				for (int j = 0; j < 4; j++) {
					std::string s1 = "0x" + s.substr(j * 2, 2);
					key |= (strtoull(s1.c_str(), NULL, 0) & 0xFF) << (j * 8);
				}
			}
			else if (s == "-b") {
				i++;
				if (i >= argc) {
					printUsage = true;
					break;
				}
				std::string s = argv[i];
				if (s.size() < 6) {
					printf("Error: the input should be a hex string of length 6\n\n");
					printUsage = true;
					break;
				}
				key &= (1ULL << 32) - 1;
				for (int j = 0; j < 3; j++) {
					std::string s1 = "0x" + s.substr(j * 2, 2);
					key |= (strtoull(s1.c_str(), NULL, 0) & 0xFF) << ((j + 4) * 8);
				}
			}
			else {
				printUsage = true;
				break;
			}
		}
		else {
			inputFile = s;
		}
	}

	if (inputFile.empty()) printUsage = true;

	if (printUsage) {
		usage(argv[0]);
		return 1;
	}

	FILE *f = fopen(inputFile.c_str(), "rb");
	if (f == NULL) {
		printf("Error: failed to open file '%s' for read\n", inputFile.c_str());
		return 1;
	}

	std::vector<UsmBlockInfo> info;
	loadUsmBlockInfo(f, info);

	if (printList) {
		for (auto i : info) {
			printf("%s\n", i.toString().c_str());
		}
	}

	if (tryCrack) {
		TestUsmVideoBlocks tester(true, 0);
		for (;;) {
			auto bak = tester.isMaskKnown;
			tester.testUsmVideoBlocks(f, info, dataType, test);
			bool err = false;
			for (;;) {
				auto bak = tester.isMaskKnown;
				if (!tester.expandMask()) {
					err = true;
					break;
				}
				if (bak == tester.isMaskKnown) break;
			}
			if (err || bak == tester.isMaskKnown) break;
		}

		printf("       mask: ");
		for (auto c : tester.mask) {
			printf("%02X", c);
		}
		printf("\nisMaskKnown: ");
		for (auto c : tester.isMaskKnown) {
			printf("%02X", c);
		}
		printf("\n");

		long long crackedKey = tester.getKey();
		if (crackedKey < 0) {
			key = 0;
			crackFailed = true;
			printf("Error: failed to crack the key by known plaintext attack\n");
		}
		else {
			key = crackedKey;
			printKey(key);
		}

		unsigned long long keyFromFilename = 0;
		std::string filename = inputFile;
		auto lps = filename.find_last_of("\\/");
		if (lps != std::string::npos) filename = filename.substr(lps + 1);
		lps = filename.find_first_of('.');
		if (lps != std::string::npos) filename = filename.substr(0, lps);
		if (filename == "MDAQ001_OPNew_Part1" || filename == "MDAQ001_OPNew_Part2_PlayerBoy" || filename == "MDAQ001_OPNew_Part2_PlayerGirl") {
			filename = "MDAQ001_OP";
		}
		for (char c : filename) {
			keyFromFilename = 3 * keyFromFilename + c;
		}
		keyFromFilename &= (1ULL << 56) - 1;
		printf("file name: %s\nkey from file name: %s (0x%08X%08X)\n", filename.c_str(),
			std::to_string(keyFromFilename).c_str(), (unsigned int)(keyFromFilename >> 32), (unsigned int)keyFromFilename);

		if (crackedKey >= 0) {
			unsigned long long keyInJson = (key - keyFromFilename) & ((1ULL << 56) - 1);
			printf("key in json: %s (0x%08X%08X)\n",
				std::to_string(keyInJson).c_str(), (unsigned int)(keyInJson >> 32), (unsigned int)keyInJson);
		}
	}
	else if (test) {
		printKey(key);
		TestUsmVideoBlocks tester(false, key);
		tester.testUsmVideoBlocks(f, info, dataType, true);
	}

	if (!outputFile.empty()) {
		if (crackFailed) {
			printf("Error: can't output video, because crack failed and the key is unknown\n");
		}
		else {
			FILE *fout = fopen(outputFile.c_str(), "wb");
			if (fout == NULL) {
				printf("Error: failed to open file '%s' for write\n", outputFile.c_str());
			}
			else {
				if (!tryCrack) printKey(key);
				UsmVideoDecrypt crypt;
				crypt.init(key);
				extractUsmVideoBlocks(f, fout, info, dataType, crypt);
				fclose(fout);
				printf("Video output to '%s'\n", outputFile.c_str());
			}
		}
	}

	fclose(f);

	return 0;
}
