# Out-of-Order RISC-V Processor (Tomasulo)

This project implements a **32-bit out-of-order RISC-V processor** using Tomasulo’s algorithm with support for **precise exceptions**.

## Features

* Register Alias Table (RAT)
* Reservation Stations (per execution unit)
* Reorder Buffer (ROB) for in-order commit
* Load Store Queue (LSQ)
* Multiple pipelined execution units
* 2-bit branch predictor
* Precise exception handling (e.g., divide-by-zero, memory bounds)

## Supported Instructions

* Arithmetic: add, sub, addi, mul, div, rem
* Logical: and, or, xor, slt, slti, andi, ori, xori
* Memory: lw, sw
* Branch: beq, bne, blt, ble, j

## Pipeline Stages

1. Fetch (with branch prediction)
2. Decode (ROB + RS allocation, RAT update)
3. Execute & Broadcast
4. Commit (in-order, handles exceptions & mispredictions)

## Build & Run

```bash
make compile FILE=main.cpp
make run FILE=program.s
./main program.s
```

## Notes

* All architectural updates occur **only at commit stage**
* Memory is modeled as a simple array
* Execution halts on exception or when ROB is empty

---

Based on Assignment 2: Out-of-Order Execution 
