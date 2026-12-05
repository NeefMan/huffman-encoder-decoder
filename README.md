# Huffman Encoder and Decoder in C

A command-line Huffman compressor for files. It reads and writes arbitrary bytes and uses only the C standard library plus POSIX file identity checks.

## Build

```sh
cc -std=c99 -Wall -Wextra -Wpedantic -O2 HuffmanEncoderDecoder.c -o huffman
```

## Use

```sh
./huffman encode sample3.txt
./huffman decode output.txt
cmp sample3.txt decoded_output.txt
```

The default archive is `output.txt`; the default decoded file is `decoded_output.txt`. The archive contains binary data despite its `.txt` extension. You can provide an output path as a fourth argument:

```sh
./huffman encode sample3.txt sample3.huf
./huffman decode sample3.huf restored.txt
```

The program refuses to use the same file for input and output, including hard links and symbolic links. It prints elapsed CPU time on success and returns a nonzero exit status on failure.

## Archive format

New archives use the `HUF1` format:

1. Four ASCII bytes: `HUF1`.
2. The encoded-bit count as one unsigned 64-bit little-endian integer.
3. A frequency table of 256 unsigned 64-bit integers in little-endian order, one for each possible byte value.
4. Huffman bits packed most-significant bit first. Unused bits in the final byte are zero.

The header is always 2,060 bytes. The decoder rebuilds the tree from the frequency table and stops after producing the specified number of bytes. An empty input has no encoded body. A file containing one distinct byte uses a single zero bit per input byte. Equal-frequency nodes are inserted after existing nodes of the same frequency, making reconstruction deterministic.

The decoder rejects invalid headers, truncated data, nonzero padding, extra data, and decoded byte counts that disagree with the header. Like most Huffman formats without a checksum, it cannot detect every possible corruption that preserves those properties.

**Compatibility:** The original program wrote a native `int[256]` header. `HUF1` archives are portable across platforms, but the new decoder does not read archives made by the old version. Re-encode the original source file to create a `HUF1` archive.

The fixed frequency table makes small files larger; this project emphasizes the Huffman algorithm rather than optimized archive size.

## How it works

The encoder counts each byte, repeatedly combines the two least frequent tree nodes, and assigns a bit path to every byte. Codes are stored as arrays of bits, allowing the longest possible 255-bit Huffman code. It then rereads the input and writes packed bits. The decoder traverses the reconstructed tree until it has written the number of bytes specified by the header.

## Tests

```sh
python3 -m unittest discover -s tests -v
```

The tests cover the included samples, empty and single-symbol files, binary input, long codes, malformed archives, and input/output aliases.

## Author

Ethan Lahr — [@NeefMan](https://github.com/NeefMan)
