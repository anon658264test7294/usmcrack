#include "UsmVideoDecrypt.h"

void UsmVideoDecrypt::init(unsigned long long key) {
	// the raw 56-bit key from input
	std::array<unsigned char, 7> k;
	for (int i = 0; i < 7; i++) k[i] = (unsigned char)(key >> (i * 8));

	// scramble, which is trivially invertible
	k[3] -= 0x34;
	k[4] += 0xF9;
	k[5] ^= 0x13;
	k[6] += 0x61;

	a[0x00] = k[0];
	a[0x01] = k[1];
	a[0x02] = k[2];
	a[0x03] = k[3];
	a[0x04] = k[4];
	a[0x05] = k[5];
	a[0x06] = k[6];
	a[0x07] = a[0x00] ^ 0xFF; // = k[0] ^ 0xFF = 0xFF - k[0]
	a[0x08] = a[0x02] + a[0x01]; // = k[1] + k[2]
	a[0x09] = a[0x01] - a[0x07]; // = k[0] + k[1] + 1
	a[0x0A] = a[0x02] ^ 0xFF; // = k[2] ^ 0xFF = 0xFF - k[2]
	a[0x0B] = a[0x01] ^ 0xFF; // = k[1] ^ 0xFF = 0xFF - k[1]
	a[0x0C] = a[0x0B] + a[0x09]; // = k[0]
	a[0x0D] = a[0x08] - a[0x03]; // = k[1] + k[2] - k[3]
	a[0x0E] = a[0x0D] ^ 0xFF; // = 0xFF - k[1] - k[2] + k[3]
	a[0x0F] = a[0x0A] - a[0x0B]; // = k[1] - k[2]
	a[0x10] = a[0x08] - a[0x0F]; // = k[2] << 1
	a[0x11] = a[0x10] ^ a[0x07]; // = k[0] ^ (k[2] << 1) ^ 0xFF
	a[0x12] = a[0x0F] ^ 0xFF; // = 0xFF - k[1] + k[2]
	a[0x13] = a[0x03] ^ 0x10; // = k[3] ^ 0x10
	a[0x14] = a[0x04] - 0x32; // = k[4] - 0x32
	a[0x15] = a[0x05] + 0xED; // = k[5] + 0xED
	a[0x16] = a[0x06] ^ 0xF3; // = k[6] ^ 0xF3
	a[0x17] = a[0x13] - a[0x0F]; // = (k[3] ^ 0x10) - k[1] + k[2]
	a[0x18] = a[0x15] + a[0x07]; // = k[5] + 0xEC - k[0]
	a[0x19] = 0x21 - a[0x13]; // = 0x21 - (k[3] ^ 0x10)
	a[0x1A] = a[0x14] ^ a[0x17]; // = ...
	a[0x1B] = a[0x16] + a[0x16]; // = (k[6] ^ 0xF3) << 1
	a[0x1C] = a[0x17] + 0x44; // = (k[3] ^ 0x10) - k[1] + k[2] + 0x44
	a[0x1D] = a[0x03] + a[0x04]; // = k[3] + k[4]
	a[0x1E] = a[0x05] - a[0x16]; // = k[5] - (k[6] ^ 0xF3)
	a[0x1F] = a[0x1D] ^ a[0x13]; // = (k[3] + k[4]) ^ k[3] ^ 0x10

	for (unsigned int i = 0; i < 0x20; i++) b[i] = a[i] ^ 0xFF; // = 0xFF - a[i]
}

void UsmVideoDecrypt::initForPartialDecrypt() {
	a.fill(0);
	b.fill(0xFF);
}

void UsmVideoDecrypt::decryptVideoBlock(unsigned char* data, unsigned int size) const {
	if (size < 0x240) return;

	for (unsigned int i = 0; i < 0x20; i++) {
		unsigned char mask = b[i];
		for (unsigned int j = 0x140 + i; j < size; j += 0x20) {
			data[j] ^= mask;
			mask = data[j] ^ b[i];
		}
		mask = a[i];
		for (unsigned int j = 0x40 + i; j < 0x140; j += 0x20) {
			mask ^= data[j + 0x100];
			data[j] ^= mask;
		}
	}
}

void UsmVideoDecrypt::partialDecrypt(unsigned char* data, unsigned int size) {
	if (size < 0x240) return;

	UsmVideoDecrypt crypt;
	crypt.initForPartialDecrypt();
	crypt.decryptVideoBlock(data, size);
}

void UsmVideoDecrypt::partialDecryptStep2(unsigned char* data, unsigned int size) const {
	if (size < 0x240) return;

	for (unsigned int i = 0; i < 0x20; i++) {
		unsigned char mask = a[i];
		for (unsigned int j = 0x140 + i; j < size; j += 0x40) {
			data[j] ^= mask;
		}
		data[0x80 + i] ^= mask;
		data[0xA0 + i] ^= mask;
		data[0x100 + i] ^= mask;
		data[0x120 + i] ^= mask;
	}
}

int UsmVideoDecrypt::getMaskIndex(unsigned int offset) {
	if (offset >= 0x140) {
		offset &= 0x3F;
		return (offset < 0x20) ? int(offset) : -1;
	}
	else if ((offset >= 0x80 && offset < 0xC0) || (offset >= 0x100 && offset < 0x140)) {
		return offset & 0x1F;
	}
	else {
		return -1;
	}
}
