# RISC-V Simulator
**Name**: Karthikeyan Vetrivel  
**ID**: 515003924  
**Email**: vkarthikeyan@tulane.edu  

This project consists of 2 parts, Disassembler and Simulator.
The disassembler converts binary text into assembly; the simulator executes an eight-stage pipeline with stalls and forwarding.

This project was run on WSL Ubuntu Linux.

## Build and Run

### Linux / WSL

Requires CMake 3.16 or newer and a C++14 compiler. Use the actual Linux project path if it differs from the example below. Run these commands in Bash; each command is a separate line.

```bash
cd /home/vetri/RISC_Vsim

cmake -S . -B build
cmake --build build

# Part 1: disassembly and comparison (no diff output means a match)
./build/RISC-Vsim proj_files/part1/sample_input.txt part1_check.txt dis
diff proj_files/part1/sample_output.txt part1_check.txt

# Part 2: full trace
./build/RISC-Vsim proj_files/part1/fibonacci_input.txt part2_check.txt sim

# Part 2: selected cycles
./build/RISC-Vsim proj_files/part1/fibonacci_input.txt part2_selected.txt sim -T 0:40

# Part 2: summary only
./build/RISC-Vsim proj_files/part1/fibonacci_input.txt part2_summary.txt sim -T 0:0
```

### Windows PowerShell

Requires `g++` on PATH. The build script compiles in C++14 mode with warnings enabled and stops if compilation fails.

```powershell
.\build.ps1

# Part 1: disassembly and byte-for-byte comparison
.\build\powershell\RISC-Vsim.exe proj_files/part1/sample_input.txt part1_check.txt dis
cmd /c fc /b proj_files\part1\sample_output.txt part1_check.txt

# Part 2: full trace
.\build\powershell\RISC-Vsim.exe proj_files/part1/fibonacci_input.txt part2_check.txt sim

# Part 2: selected cycles
.\build\powershell\RISC-Vsim.exe proj_files/part1/fibonacci_input.txt part2_selected.txt sim -T 0:40

# Part 2: summary only
.\build\powershell\RISC-Vsim.exe proj_files/part1/fibonacci_input.txt part2_summary.txt sim -T 0:0
```


## Project Structure

```text
RISC_Vsim/
|-- CMakeLists.txt          # Linux / WSL CMake build
|-- build.ps1              # Windows PowerShell build
|-- README.md
|-- include/riscv/
|   |-- decoder.h          # Text and structured decoding interfaces
|   |-- instruction.h      # Operations and register-use metadata
|   |-- simulator.h        # Registers, memory, PC, and ALU interface
|   |-- pipeline.h         # Pipeline slots, forwarding paths, and counters
|   `-- trace.h            # Cycle and summary output interfaces
|-- src/
|   |-- main.cpp           # Command-line parsing and dis/sim execution
|   |-- decoder/
|   |   |-- decoder.cpp    # Opcode dispatch and structured decoding
|   |   |-- r_type.cpp
|   |   |-- i_type.cpp
|   |   |-- s_type.cpp
|   |   |-- b_type.cpp
|   |   `-- j_type.cpp
|   `-- simulator/
|       |-- simulator.cpp  # Program loading and ALU operations
|       |-- pipeline.cpp   # Stage advancement, hazards, and forwarding
|       `-- trace.cpp      # Trace snapshots and final summary
|-- proj_files/
|   |-- part1/             # Binary inputs, expected disassembly, and specs
|   `-- part2/             # Pipeline specification and example traces
|-- struct_images/         # Instruction-format diagrams
`-- build/                 # Generated locally; not included in the repository
```

## Assumptions

This submission covers Part I (disassembler) and Part II (pipeline simulator). Addresses begin at 496 and increase by four bytes per input word. Words following RET remain signed data at their original addresses; the displayed data region starts at 600, or after longer code.

The simulator follows the assignment's IF, IS, ID, RF, EX, DF, DS, and WB stages, with cache hits assumed and single-cycle integer execution. Taken branches and jumps flush four younger stages; there is no delay slot. RET acts as the assignment's BREAK: fetching stops at ID and simulation finishes when RET completes WB.

Trace snapshots show the end of each cycle. Cycle zero is empty, the first independent instruction completes WB in cycle 8, and initial IF/IS.NPC is zero until the first fetch. Branch flushes appear in the resolving cycle's snapshot; unused operand fields display zero. These conventions can differ from the partial MIPS sample, while instruction encodings and offsets are RISC-V. Part I preserves the supplied disassembly formatting; Part II uses LF line endings.

## Instruction Decoding Format
The following list of Instructions had to be supported:
- `JAL`, `JALR`, `BEQ`, `BNE`, `BGE`, `BLT`
- `ADDI`
- `RET`  // `JALR x0, x1, 0`
- `SLT`
- `SW`, `LW`
- `SLL`, `SRL`
- `SUB`,  `ADD`
- `AND`, `OR`, `XOR`
- `SLTI`

The decoders in the disassemblers were written with reference to the following format, found in the "The RISC-V Instruction Set Manual".  

`rd` is the destination register.
`rs1` and `rs2` are source registers.
`imm` is the immediate value. 
`opcode`, `funct3`, and `funct7` identify the instruction.

---

### ADD, SUB, SLT, SLL, SRL, AND, OR, XOR - R-Type  
![R-type fields for ADD, SUB, SLT, SLL, SRL, AND, OR, and XOR](struct_images/ADD_SUB_SLT_AND_OR_XOR_struct.png)

Implemented in [r_type.cpp](src/decoder/r_type.cpp) using `extractRTypeFields()`.

---

### ADDI, SLTI - I-type  

![I-type fields for ADDI and SLTI](struct_images/ADDI_struct.png)

Implemented in [i_type.cpp](src/decoder/i_type.cpp) using `extractITypeFields()`. Assembly operands are `rd, rs1, immediate`. The immediate is a signed 12-bit value.

---

### LW, SW - I-type and S-type  
![Load and store fields: I-type above and S-type below](struct_images/load_store_struct.png)

`LW` calls `extractITypeFields()` in [i_type.cpp](src/decoder/i_type.cpp), while `SW` calls `extractSTypeFields()` in [s_type.cpp](src/decoder/s_type.cpp). 

> **Note**: Stores have no destination register: `rs2` supplies the value to store.
---
### BEQ, BNE, BGE, BLT - B-type  
![B-type fields for BEQ, BNE, BGE, and BLT](struct_images/Branch_struct.png)

Implemented in [b_type.cpp](src/decoder/b_type.cpp) using `extractBTypeFields()`.

---

### JAL - J-type  

![J-type fields for JAL](struct_images/JAL_struct.png)

Implemented by `decodeJal()` in [j_type.cpp](src/decoder/j_type.cpp), using `extractJTypeFields()`. 

---

### JALR, RET - I-type  

![I-type fields for JALR and the RET encoding](struct_images/JALR_struct.png)

Implemented by `decodeJalr()` in [i_type.cpp](src/decoder/i_type.cpp), using `extractITypeFields()`.
> Note: The program prints `RET` for `JALR x0, x1, 0`. Words after `RET` are displayed as signed 32-bit integers.

---

### Complete Encoding Reference  
![RV32I instruction formats and encoding values](struct_images/complete_struct.png)

## References

Waterman, A., & Asanović, K. (Eds.). (2017). *The RISC-V instruction set manual: Volume I: User-level ISA* (Document version 2.2). RISC-V Foundation. https://content.riscv.org/wp-content/uploads/2017/05/riscv-spec-v2.2.pdf
