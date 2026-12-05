# Huffman Encoder and Decoder in C

A command-line file compression and decompression utility built in C using Huffman coding, a lossless data compression algorithm. The program analyzes symbol frequencies and assigns variable-length binary codes to reduce the number of bits required to represent a file. Built from scratch using standard C libraries, the project demonstrates the practical application of data structures, greedy algorithms, binary file manipulation, and bitwise operations.

## Project Highlights

- **Lossless compression:** Implements Huffman encoding and decoding to compress files and reconstruct their original contents.
- **Custom data structures:** Implements a frequency-sorted linked list, binary Huffman tree, and symbol lookup table from scratch.
- **Bit-level optimization:** Packs variable-length Huffman codes into 8-bit buffers rather than storing individual bits as characters.
- **Self-contained encoded files:** Stores a 256-entry frequency table alongside the compressed data, allowing the decoder to reconstruct the Huffman tree without a separate metadata file.
- **Performance measurement:** Reports CPU execution time for both encoding and decoding operations.
- **Minimal dependencies:** Uses only standard C libraries, requiring no external compression libraries.

## Author

- Ethan Lahr — [@NeefMan](https://github.com/NeefMan)

## Setup and Installation

### Requirements

- GCC or Clang compiler with C99 or later support
- Git
- Command-line terminal

No external libraries, API credentials, or additional datasets are required.

### Installation

Clone the repository:

```bash
git clone https://github.com/NeefMan/huffman-encoder-decoder.git
cd huffman-encoder-decoder
```

Compile the program:

```bash
gcc -std=c99 HuffmanEncoderDecoder.c -o huffman
```

On Windows, using GCC:

```bash
gcc -std=c99 HuffmanEncoderDecoder.c -o huffman.exe
```

### Running the Project

The program accepts two command-line arguments: the operation to perform and the input filename.

```bash
./huffman [encode/decode] [file-name]
```

#### Encoding a File

```bash
./huffman encode test.txt
```

The program generates `output.txt`, which contains the symbol frequency table followed by the compressed binary data.

Despite its `.txt` extension, this file contains binary data and is not intended to be read using a text editor.

#### Decoding a File

```bash
./huffman decode output.txt
```

The program generates `decoded_output.txt`, containing the reconstructed text.

#### Verifying the Output

On macOS or Linux, compare the original and decoded files:

```bash
cmp test.txt decoded_output.txt
```

If the files are identical, the command produces no output.

On Windows:

```powershell
fc.exe /b test.txt decoded_output.txt
```

Both encoding and decoding operations report their CPU execution time upon completion.

## How It Works

### System Workflow

#### Encoding

1. **Frequency analysis:** Read the input file and count occurrences of each possible byte value using a 256-entry frequency array.
2. **Priority ordering:** Create a sorted linked list containing nodes for every symbol with a nonzero frequency.
3. **Huffman tree construction:** Repeatedly remove the two lowest-frequency nodes, combine them into a parent node, and insert the parent back into the sorted list until a single tree remains.
4. **Code generation:** Recursively traverse the Huffman tree, assigning `0` to left branches and `1` to right branches. Store each symbol's binary code and bit length in a lookup table.
5. **Bit packing:** Replace each input symbol with its corresponding Huffman code and accumulate individual bits into an 8-bit buffer before writing them to the output file.
6. **File generation:** Store the frequency table and compressed binary data in the output file, padding the final byte when necessary.

#### Decoding

1. **Metadata extraction:** Read the frequency table stored at the beginning of the compressed file.
2. **Tree reconstruction:** Rebuild the original Huffman tree using the stored symbol frequencies and the same node insertion rules.
3. **Bit-count calculation:** Calculate the total number of meaningful encoded bits using each symbol's frequency and Huffman code length.
4. **Bit-level traversal:** Read the compressed data one byte at a time, traversing the Huffman tree according to each individual bit.
5. **Symbol reconstruction:** Write the corresponding symbol whenever a leaf node is reached, then return to the root of the tree.
6. **File generation:** Write the reconstructed contents to the decoded output file.

### System Architecture

```mermaid
flowchart TD
    A[Original File] --> B[Symbol Frequency Analysis]
    B --> C[Sorted Linked List]
    C --> D[Huffman Tree]
    D --> E[Symbol Code Lookup Table]
    E --> F[Bit Packing]
    B --> G[Compressed File]
    F --> G
    G --> H[Extract Frequency Table]
    H --> I[Reconstruct Huffman Tree]
    G --> J[Read Encoded Bits]
    I --> K[Tree Traversal]
    J --> K
    K --> L[Decoded File]
```

### Key Design Decisions

| Decision | Why it was chosen | Trade-offs or alternatives |
| --- | --- | --- |
| Huffman coding | Assigns shorter codes to frequently occurring symbols while maintaining lossless compression. | Compression effectiveness depends on the distribution of symbols in the input file. |
| Sorted linked list | Provides direct access to the lowest-frequency nodes and simplifies the implementation of tree construction. | A min-heap would improve the efficiency of node insertion and tree construction. |
| 256-entry frequency array | Provides constant-time access to the frequency of any possible byte value. | Allocates space for symbols that may never appear in the input. |
| Symbol code lookup table | Avoids repeatedly traversing the Huffman tree during encoding. | Requires additional memory to store generated codes. |
| Bitwise operations | Allows variable-length codes to be packed into binary bytes instead of storing individual bits as characters. | Requires careful management of bit positions, buffering, and padding. |
| Embedded frequency table | Allows the decoder to reconstruct the Huffman tree independently of the encoder. | Introduces 1,024 bytes of overhead on systems with 4-byte integers and limits portability between different architectures. |
| Calculated encoded bit count | Allows the decoder to distinguish meaningful data from padding in the final byte without storing a separate bit-count field. | Depends on reconstructing the same Huffman tree and calculating code lengths correctly. |
| Standard C libraries | Provides direct control over memory management, binary operations, and file I/O without external dependencies. | Requires manual implementation and management of data structures and memory. |

### Algorithm Complexity

Let `n` represent the number of input symbols, `k` represent the number of distinct symbols, and `b` represent the number of encoded bits.

| Operation | Time Complexity |
| --- | --- |
| Frequency analysis | O(n) |
| Sorted linked list construction | O(k²) |
| Huffman tree construction | O(k²) |
| Symbol code generation | O(k) |
| Encoding | O(n + b) |
| Decoding | O(b) |

Because the program uses a byte-based symbol alphabet, `k` is bounded by 256.

### Testing and Iteration

The repository includes a sample text file, `test.txt`, that can be used to evaluate the complete encoding and decoding workflow.

Correctness can be evaluated through round-trip testing: encoding an input file, decoding the compressed output, and comparing the reconstructed file against the original.

Compression effectiveness can be evaluated using the percentage reduction in file size:

```text
Compression Savings (%) =
    (1 - Compressed Size / Original Size) × 100
```

The program also includes CPU execution-time measurement, allowing encoding and decoding performance to be evaluated across different input sizes.

An important implementation consideration is handling the final partially filled byte. Because Huffman codes have variable lengths, the compressed bitstream may not align with byte boundaries. The encoder pads the remaining bits, while the decoder calculates the expected number of meaningful bits from the reconstructed Huffman tree and frequency table.

### Current Limitations and Future Improvements

- Replace the sorted linked list with a min-heap priority queue to improve Huffman tree construction.
- Improve handling of empty files and files containing only one distinct symbol.
- Use binary file modes throughout to reliably support arbitrary binary file formats.
- Reduce metadata overhead by storing only nonzero symbol frequencies or serializing the Huffman tree directly.
- Replace native integer serialization with a platform-independent file format.
- Support Huffman codes exceeding the width of an unsigned integer.
- Improve memory management and error handling for malformed compressed files.
- Add automated round-trip tests and compression benchmarks.
- Allow users to specify custom output filenames.
