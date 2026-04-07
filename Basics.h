#pragma once
#include <string>
#include <vector>
#include <unordered_map>

enum class OpCode { ADD, SUB, ADDI, MUL, DIV, REM, LW, SW, BEQ, BNE, BLT, BLE, J, SLT, SLTI, AND, OR, XOR, ANDI, ORI, XORI };
enum class UnitType { ADDER, MULTIPLIER, DIVIDER, LOADSTORE, BRANCH, LOGIC };

struct Instruction {
    OpCode op;
    int dest;
    int src1;
    int src2;
    int imm;
    int pc;
    bool predicted_taken = false;
};

struct ProcessorConfig {
    int num_regs = 32;
    int rob_size = 64;
    int mem_size = 1024;

    int logic_lat = 1;
    int add_lat = 2;
    int mul_lat = 4;
    int div_lat = 5;
    int mem_lat = 4;

    int logic_rs_size = 4;
    int adder_rs_size = 4;
    int mult_rs_size = 2;
    int div_rs_size = 2;
    int br_rs_size = 2;
    int lsq_rs_size = 32;
    std::vector<int>* memory_ptr = nullptr; // pointer to processor's memory for load/store operations
};

struct ROBEntry {
    // valid bit, ready bit, architectural register ID
    // other fields as required
    bool validbit;
    bool readybit;
    int arch_reg_id;
    int reg_value;
    int inst_pc;
    bool is_branch;
    bool branch_taken;
    int branch_target;
    int branch_pc = -1;
    bool predicted_taken = false;
    bool has_exception = false;
};

struct RSEntry {
    // value, tag, ready ... for both operands
    // other fields as required
    bool in_pipeline = false;
    int src1_value;
    int src2_value;
    int src1_tag;
    int src2_tag;
    bool src1_ready;
    bool src2_ready;
    bool src1_valid;
    bool src2_valid;
    OpCode op;
    int dest_rob_id;
    bool busy = false;
    int target_pc = 0;
    //bool just_woke_up = false;
};

