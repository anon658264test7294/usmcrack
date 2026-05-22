#pragma once

template <class T>
inline T readLE(const unsigned char* ptr, int numBytes = sizeof(T)) {
	T ret = 0;
	for (int i = 0; i < numBytes; i++) {
		ret |= ((T)(ptr[i])) << (i * 8);
	}
	return ret;
}

template <class T>
inline T readBE(const unsigned char* ptr, int numBytes = sizeof(T)) {
	T ret = 0;
	for (int i = 0; i < numBytes; i++) {
		ret |= ((T)(ptr[i])) << ((numBytes - 1 - i) * 8);
	}
	return ret;
}

#if 0

template <class T>
inline T readLEorBE(const unsigned char* ptr, bool isBE, int numBytes = sizeof(T)) {
	return isBE ? readBE<T>(ptr, numBytes) : readLE<T>(ptr, numBytes);
}

#endif
