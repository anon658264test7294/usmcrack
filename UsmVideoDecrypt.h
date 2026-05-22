#pragma once

#include <array>

struct UsmVideoDecrypt {
	// the video mask 1 and 2, with video mask 2 = video mask 1 ^ 0xFF (= 0xFF - video mask 1)
	std::array<unsigned char, 0x20> a, b;

	void init(unsigned long long key);
	void initForPartialDecrypt();

	// Decrypt a video block using given key. See <https://github.com/ToaHartor/GI-cutscenes/blob/main/src/FileTypes/USM.cs>.
	// In fact it is equivalent to first partialDecrypt() which does not use key,
	// then partialDecryptStep2() which simply XOR with a[i].
	void decryptVideoBlock(unsigned char* data, unsigned int size) const;

	// Decrypt a video block using a[i] = 0 and b[i] = 0xFF for all i.
	static void partialDecrypt(unsigned char* data, unsigned int size);

	// This function simply XOR some part of data with a[i].
	void partialDecryptStep2(unsigned char* data, unsigned int size) const;

	// Get the mask index used in partialDecryptStep2(), -1 means unencrypted.
	// NOTE: This is only valid when the size >= 0x240, otherwise it should be always -1.
	static int getMaskIndex(unsigned int offset);
};
