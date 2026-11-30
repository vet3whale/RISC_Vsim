# RISC-V Simulator
**Name**: Karthikeyan Vetrivel  
**ID**: 515003924  
**Email**: vkarthikeyan@tulane.edu  

This project consists of 2 parts, Disassembler and Simulator.
Disassembler currently reads binary text and writes the decoded assembly instruction on each output line.

This project was run on WSL Ubuntu Linux.

**Assumptions:**  
This submission covers Part I: Disassembler.  
Output formatting follows fibonacci_out_rv32.txt, including lowercase register names, spacing, and line endings. Addresses begin at 496 and increase by four bytes per word.  

## Instruction Format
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

## Project Structure
```text
RISC-Vsim/
├── CMakeLists.txt
├── README.md
├── include/
│   └── riscv/
│       └── decoder.h
├── src/
│   ├── main.cpp
│   └── decoder/
│       ├── decoder.cpp
│       ├── r_type.cpp
│       ├── i_type.cpp
│       ├── s_type.cpp
│       ├── b_type.cpp
│       └── j_type.cpp
├── struct_images/
└── proj_files/
```

`main.cpp` handles the input and output.  
`decoder.cpp` dispatches by opcode, and each format file implements its instruction decoders.  
`decoder.h` declares the public decoder functions.  
`decoder/` holds the specific decoder functions for the different commands in the instruction set.  

## Build and Run

### Linux / WSL

Requires CMake, a C++ compiler, and Python 3 for the registered tests. Use the actual Linux project path if it differs from the example below. Run these commands in Bash; each command is a separate line.

```bash
cd /home/RISC_Vsim

cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure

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

Requires `g++` and `python` on PATH. Starting from the `proj2` folder shown in the terminal, enter its `RISC_Vsim` subfolder first. If already inside `RISC_Vsim`, skip the `Set-Location` command. The build script compiles with warnings enabled and automatically runs the Python validation suite.

```powershell
Set-Location .\RISC_Vsim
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

These commands create output files in `RISC_Vsim`. The selected-cycle output has its own filename so it does not overwrite the full trace. Simulation also prints the newly decoded assembly instructions to the terminal. The build directories are platform-specific: avoid reusing a Windows CMake build tree for Linux or vice versa.


## References

Waterman, A., & Asanović, K. (Eds.). (2017). *The RISC-V instruction set manual: Volume I: User-level ISA* (Document version 2.2). RISC-V Foundation. https://content.riscv.org/wp-content/uploads/2017/05/riscv-spec-v2.2.pdf
