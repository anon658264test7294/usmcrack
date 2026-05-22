reference: <https://github.com/ToaHartor/GI-cutscenes/blob/main/src/FileTypes/USM.cs>

### init video mask

```cpp
// the raw 56-bit key from input
std::array<unsigned char, 7> k;

// scramble, which is trivially invertible
k[3] -= 0x34;
k[4] += 0xF9;
k[5] ^= 0x13;
k[6] += 0x61;

// the video mask 1 and 2, with video mask 2 = video mask 1 ^ 0xFF (= 0xFF - video mask 1)
std::array<unsigned char, 0x20> a, b;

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
```

# video chunk decrypt code

first

```cpp
unsigned char* data; // the input and output data
unsigned int size; // the size of data

if (size < 0x240) return;
```

then

```cpp
std::array<unsigned char, 0x20> mask;

mask = b;

for (unsigned int j = 0x140; j < size; j++) {
	data[j] ^= mask[j & 0x1F];
	mask[j & 0x1F] = data[j] ^ b[j & 0x1F];
}

mask = a;

for (unsigned int j = 0x40; j < 0x140; j++) {
	mask[j & 0x1F] ^= data[j + 0x100];
	data[j] ^= mask[j & 0x1F];
}
```

or equivalently

```cpp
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
```

note that in the loop

```cpp
mask = b[i];                   // mask = b[i];

data[0x140 + i] ^= mask;       // out[0x140 + i] = in[0x140 + i] ^ b[i];
mask = data[0x140 + i] ^ b[i]; // mask = in[0x140 + i];
data[0x160 + i] ^= mask;       // out[0x160 + i] = in[0x140 + i] ^ in[0x160 + i]; // can be decrypted without key
mask = data[0x160 + i] ^ b[i]; // mask = in[0x140 + i] ^ in[0x160 + i] ^ b[i];
data[0x180 + i] ^= mask;       // out[0x180 + i] = in[0x140 + i] ^ in[0x160 + i] ^ in[0x180 + i] ^ b[i];
mask = data[0x180 + i] ^ b[i]; // mask = in[0x140 + i] ^ in[0x160 + i] ^ in[0x180 + i];
data[0x1A0 + i] ^= mask;       // out[0x1A0 + i] = in[0x140 + i] ^ in[0x160 + i] ^ in[0x180 + i] ^ in[0x1A0 + i]; // can be decrypted without key
mask = data[0x1A0 + i] ^ b[i]; // ...
// ...

mask = a[i];             // mask = b[i] ^ 0xFF;

mask ^= data[0x140 + i]; // mask = in[0x140 + i] ^ 0xFF;
data[0x40 + i] ^= mask;  // out[0x40 + i] = in[0x40 + i] ^ in[0x140 + i] ^ 0xFF; // can be decrypted without key
mask ^= data[0x160 + i]; // mask = in[0x160 + i] ^ 0xFF;
data[0x60 + i] ^= mask;  // out[0x60 + i] = in[0x60 + i] ^ in[0x160 + i] ^ 0xFF; // can be decrypted without key
mask ^= data[0x180 + i]; // mask = in[0x140 + i] ^ in[0x180 + i] ^ b[i] ^ 0xFF;
data[0x80 + i] ^= mask;  // out[0x80 + i] = in[0x80 + i] ^ in[0x140 + i] ^ in[0x180 + i] ^ b[i] ^ 0xFF;
// ...
```

one sees that only half of the data are encrypted using key, with the first one starts at `data[0x80]`.

in fact the video chunk decrypt code is equivalent to that

- first decrypt using `a[i] = 0` and `b[i] = 0xFF` for all `i`
- then XOR with actual `a[i]` for `0x80 <= j < 0xC0`, `0x100 <= j < 0x140`,
  and `0x140 + i * 0x40 <= j < 0x160 + i * 0x40` for `i = 0, 1, 2...`.

so it's possible to do a partial decrypt, then do known plaintext attack on raw VP9 streams.
