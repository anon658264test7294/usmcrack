# usmcrack: Known plaintext attack on certain encrypted video format based on VP9

## Build instruction

Only uses standard C++11 features. No other dependencies.

Build system: CMake.

## Usage

Usage: `usmcrack <options>... <input_file>`

Input file name can be put before or after options.

Command line options    | Description
------------------------|-------------
`-a <hex>`              | Specifies lower 32-bit of the key in little endian format (default `0`).
`-b <hex>`              | Specifies higher 32-bit of the key in little endian format (default `0`).
`-c, --crack`           | Try known plaintext attack on video blocks of specified `dataType`. With `-t` for verbose output.
`-d, --data-type <num>` | Specifies the `dataType` of video blocks need to be extracted (default `0`).
`-h, --help`            | Prints help message and quit.
`-k, --key <key>`       | Specifies the key, a 64-bit integer with only lower 56 bits used. Use `0xXX` for hex input.
`-l, --list`            | Prints the list of blocks (does not require key).
`-o, --output <file>`   | Decrypt the video blocks of specified `dataType` and output to specified file (require key).
`-t, --test`            | Decrypt the video blocks of specified `dataType` and print test results (require key).

Examples:

- `usmcrack ChangeWeather.usm -l` List the blocks in a file to stdout.
- `usmcrack ChangeWeather.usm -k 0x03C01410 -o ChangeWeather.ivf` Decrypt the video blocks using given key.
- `usmcrack ChangeWeather.usm -a 1014C003 -b 00000000 -o ChangeWeather.ivf` Another way to give key.
- `usmcrack ChangeWeather.usm -k 0x03C01410 -t` Decrypt and parse the VP9 blocks, then print to stdout.
  Will report parse failures as `Error`, which indicates input file corruption or incorrect key.
- `usmcrack ChangeWeather.usm -c` Crack the video using known plaintext attack.
  If successful, print the key information.
- `usmcrack ChangeWeather.usm -c -o ChangeWeather.ivf` Crack the video using known plaintext attack.
  If successful, decrypt the video blocks using obtained key.
  **NOTE: If there are any `Error` in output, the obtained key is not reliable, and the decryption output may be corrupted!**
