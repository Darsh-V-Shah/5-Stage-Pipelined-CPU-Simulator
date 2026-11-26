# 5-Stage Pipelined CPU Simulator

A C-based simulation of a **5-stage pipelined processor inspired by the MIPS architecture**. This project demonstrates the fundamental concepts of CPU instruction execution, pipelining, data hazards, forwarding, and memory operations through a cycle-by-cycle execution simulator.

The simulator takes assembly-like instructions from a plain text input file, processes them through five pipeline stages, and displays the execution progress, pipeline timeline, register states, memory contents, and simulation statistics.

---

## 1. Project Overview

Modern processors use pipelining to improve instruction throughput by overlapping the execution of multiple instructions. Instead of completing one instruction before starting another, a pipelined processor divides instruction execution into multiple stages.

This project implements a simplified processor model based on the **MIPS instruction set architecture (ISA)**, using the traditional five-stage pipeline:

**IF → ID → EX → MEM → WB**

The simulator is designed as an educational model to demonstrate how instructions move through a processor pipeline, how data dependencies are handled, and how the processor maintains correct execution when hazards occur.

The current implementation focuses on arithmetic, logical, and memory-access instructions. Branching and jumping operations are intentionally excluded to keep the scope focused on understanding the fundamentals of pipelined execution.

## 2. Pipeline Architecture

The processor consists of five independent logical stages:

| Stage | Name | Function |
|---|---|---|
| IF | Instruction Fetch | Fetches the next instruction from instruction memory. |
| ID | Instruction Decode | Decodes the instruction and reads the required register values. |
| EX | Execute | Performs arithmetic/logical operations or calculates memory addresses. |
| MEM | Memory Access | Performs memory read or write operations when required. |
| WB | Write Back | Writes the final result back into the destination register. |

Each stage communicates with the next stage through pipeline registers (latches), allowing multiple instructions to be processed simultaneously.

### Pipeline Flow

```text
        ┌─────────────┐
        │ Instruction │
        │    Fetch    │
        │     (IF)    │
        └──────┬──────┘
               │
          IF/ID Latch
               │
        ┌──────▼──────┐
        │ Instruction │
        │    Decode   │
        │     (ID)    │
        └──────┬──────┘
               │
          ID/EX Latch
               │
        ┌──────▼──────┐
        │   Execute   │
        │     (EX)    │
        └──────┬──────┘
               │
         EX/MEM Latch
               │
        ┌──────▼──────┐
        │   Memory    │
        │   Access    │
        │    (MEM)    │
        └──────┬──────┘
               │
         MEM/WB Latch
               │
        ┌──────▼──────┐
        │ Write Back  │
        │     (WB)    │
        └─────────────┘
```

## 3. Supported Instruction Set

The simulator supports the following MIPS-inspired instructions:

### Arithmetic Instructions

| Instruction | Operation |
|---|---|
| `ADD Rd, Rs, Rt` | Adds the contents of Rs and Rt and stores the result in Rd. |
| `SUB Rd, Rs, Rt` | Subtracts Rt from Rs and stores the result in Rd. |
| `ADDI Rd, Rs, imm` | Adds an immediate value to Rs and stores the result in Rd. |

### Logical Instructions

| Instruction | Operation |
|---|---|
| `AND Rd, Rs, Rt` | Performs bitwise AND between Rs and Rt. |
| `OR Rd, Rs, Rt` | Performs bitwise OR between Rs and Rt. |

### Memory Instructions

| Instruction | Operation |
|---|---|
| `LW Rd, imm(Rs)` | Loads a value from memory into Rd. |
| `SW Rt, imm(Rs)` | Stores the value of Rt into memory. |

The effective memory address is calculated as:

`Effective Address = Rs + Immediate`

### Additional Instructions

| Instruction | Purpose |
|---|---|
| `NOP` | Represents a no-operation instruction. |
| `HALT` | Recognized as an instruction by the parser; it does not currently implement a dedicated processor shutdown mechanism. |

## 4. Key Functionalities

### 4.1 Five-Stage Pipeline Execution
- Implements the complete IF, ID, EX, MEM, and WB execution stages.
- Uses pipeline registers to transfer instruction information and intermediate results between stages.
- Allows multiple instructions to occupy different pipeline stages simultaneously.
- Simulates execution using individual clock cycles.

### 4.2 Data Hazard Detection
- Detects Read After Write (RAW) dependencies.
- Implements load-use hazard detection.
- Identifies situations where an instruction depends on data that has not yet been made available.
- Injects a pipeline bubble when a load-use hazard is detected.
- Freezes instruction fetching and decoding during the detected stall.

### 4.3 Data Forwarding
Implements forwarding logic to reduce unnecessary pipeline stalls.

The simulator supports two forwarding sources:

- **EX-stage forwarding:** Forwards an available ALU result from the preceding pipeline stage.
- **WB-stage forwarding:** Uses the result available from the write-back pipeline register.

Forwarding helps resolve data dependencies without always waiting for the result to be written back to the register file.

### 4.4 Register File
- Contains 32 general-purpose registers (R0–R31).
- Supports register initialization through the input file.
- Displays non-zero register values after execution.
- Prevents the write-back stage from modifying R0.

### 4.5 Data Memory
- Implements a data memory containing 256 integer entries.
- Supports memory read operations through `LW`.
- Supports memory write operations through `SW`.
- Allows initial memory values to be specified in the input file.

### 4.6 File-Based Program Input
- Reads instructions from a plain text file named `program.txt`.
- Supports register and memory initialization.
- Ignores blank lines and comments beginning with `#`.
- Displays warnings for unrecognized instruction lines.

### 4.7 Pipeline Timeline
Generates a cycle-by-cycle pipeline execution table.

The timeline uses the following notation:

| Symbol | Meaning |
|---|---|
| I | Instruction Fetch |
| D | Instruction Decode |
| E | Execute |
| M | Memory Access |
| W | Write Back |
| S | Pipeline Stall |
| . | Idle / No activity |

This makes it easier to understand instruction progression, pipeline overlap, and the occurrence of stalls.

### 4.8 Simulation Statistics

At the end of execution, the simulator displays:

- Total clock cycles.
- Number of completed instructions.
- Number of pipeline stalls injected.
- Number of forwarding events used.
- Final non-zero register values.
- Final non-zero data memory values.
- Complete pipeline execution timeline.

## 5. Functionalities Not Currently Implemented

To maintain a manageable scope for the project, certain processor functionalities have deliberately been left out.

| Functionality | Current Status |
|---|---|
| Arithmetic operations | Implemented |
| Logical operations | Implemented |
| Immediate arithmetic | Implemented |
| Load and Store operations | Implemented |
| Five-stage pipelining | Implemented |
| RAW hazard detection | Partially covered through implemented dependency checks |
| Data forwarding | Implemented |
| Load-use stall insertion | Implemented |
| Branch instructions (BEQ/BNE) | Not implemented |
| Jump instructions | Not implemented |
| Branch prediction | Not implemented |
| Control hazard handling | Not implemented |
| Cache hierarchy | Not implemented |
| Interrupt handling | Not implemented |
| Superscalar execution | Not implemented |

The current simulator focuses exclusively on sequential instruction execution without control-flow changes. Consequently, instructions are fetched in their original program order.

## 6. Input File Format

The simulator accepts instructions and initial hardware values through a plain text file named `program.txt`.

The file must be placed in the same directory as the executable.

### Example: program.txt

```asm
# Initial register values
R1 = 10
R2 = 20
R3 = 5

# Initial memory values
MEM[10] = 100
MEM[20] = 200

# Arithmetic operations
ADD R4, R1, R2
SUB R5, R2, R3
AND R6, R1, R3
OR R7, R1, R3

# Immediate operation
ADDI R8, R1, 15

# Memory operations
LW R9, 0(R1)
SW R4, 5(R2)

# Pipeline utility instructions
NOP
HALT
```

### Input Format Rules

1. Each instruction must be written on a separate line.
2. Register initialization follows the format `Rn = value`.
3. Memory initialization follows the format `MEM[address] = value`.
4. Comments can be added using `#`.
5. Blank lines are ignored.
6. Register numbers must be within the supported range of R0–R31.
7. Memory addresses must remain within the implemented memory range of 0–255.

## 7. Technologies Used

- **Programming Language:** C
- **Architecture Reference:** MIPS-inspired instruction set architecture
- **Core Concepts:** Computer Organization and Architecture, Instruction Pipelining, Hazard Detection, Data Forwarding, Register Files, and Memory Operations.
- **Input Method:** Plain Text File
- **Execution Environment:** GCC-compatible C compiler

## 8. How to Compile and Run

### Prerequisites

- GCC compiler or another C compiler supporting C99.
- Terminal or command prompt.

### Step 1: Clone the Repository

```bash
git clone https://github.com/YOUR-USERNAME/YOUR-REPOSITORY.git
```

### Step 2: Navigate to the Project Directory

```bash
cd YOUR-REPOSITORY
```

### Step 3: Compile the Source Code

```bash
gcc -std=c99 -Wall -Wextra CPU_pipeline_final.c -o cpu_sim
```

### Step 4: Prepare the Input File

Create a file named `program.txt` in the same directory as the executable and add your instructions.

### Step 5: Run the Simulator

**Linux / macOS:**

```bash
./cpu_sim
```

**Windows:**

```bash
cpu_sim.exe
```

The simulator will execute the instructions and display the pipeline activity, execution statistics, final register states, memory contents, and pipeline timeline.

## 9. Future Scope and Possible Improvements

Although the current implementation demonstrates the fundamental concepts of pipelined CPU execution, several improvements can extend its functionality.

### 9.1 Control Hazard Handling
- Introduce branch instructions such as BEQ and BNE.
- Implement jump instructions.
- Add control hazard detection and handling.
- Introduce branch prediction mechanisms.

### 9.2 Advanced Hazard Management
- Extend hazard detection to cover additional dependency scenarios.
- Improve forwarding logic for different instruction combinations.
- Implement more comprehensive pipeline interlocking.

### 9.3 Cache Memory Simulation
- Introduce instruction and data caches.
- Simulate cache hits and misses.
- Model memory access delays and their impact on pipeline performance.

### 9.4 Performance Analysis
- Calculate Clock Cycles Per Instruction (CPI).
- Compare pipelined and non-pipelined execution.
- Measure the impact of forwarding and stalls on performance.
- Generate more detailed execution statistics.

### 9.5 Improved Visualization
- Develop a graphical interface to visualize the five pipeline stages.
- Display instruction movement between stages in real time.
- Highlight hazards, forwarding paths, and inserted bubbles.
- Provide interactive, cycle-by-cycle execution.

### 9.6 Extended Instruction Set
- Add additional MIPS instructions.
- Introduce shift operations and other ALU functionalities.
- Extend the processor model to support a wider range of instruction types.

## 10. Project Objectives and Learning Outcomes

The primary objective of this project is to develop a practical understanding of how a pipelined processor operates.

Through this implementation, the project demonstrates:

- How instruction execution is divided into multiple pipeline stages.
- How multiple instructions can execute concurrently within a pipeline.
- How register dependencies create data hazards.
- How forwarding mechanisms reduce data dependency delays.
- How load-use hazards require pipeline stalls.
- How arithmetic, logical, and memory operations are handled by different processor stages.
- How clock cycles influence overall instruction execution.

The project provides a simplified software model of processor execution and serves as a foundation for exploring more advanced computer architecture concepts.

## 11. Conclusion

This project implements a functional five-stage pipelined CPU simulation modelled on the fundamental principles of the MIPS architecture.

By combining instruction fetching, decoding, execution, memory access, and write-back with hazard detection, forwarding, and pipeline stall insertion, it demonstrates several important mechanisms involved in modern processor design.

While the current implementation intentionally excludes branching and jumping operations, it establishes a foundation that can be extended with more advanced architectural features in the future.

---

**Project Type:** College Group Project  
**Domain:** Computer Organization and Architecture  
**Language:** C  
**Architecture:** MIPS-Inspired Five-Stage Pipeline
