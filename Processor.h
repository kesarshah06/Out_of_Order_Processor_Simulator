#pragma once
#include <iostream>
#include <fstream>
#include <vector>
#include <iomanip>
#include "Basics.h"
#include "ExecutionUnit.h"
#include "BranchPredictor.h"
#include "LoadStoreQueue.h"

class Processor {
public:
    int pc;
    int clock_cycle;
    uint64_t next_instruction_id = 0;
    int rob_size;
    int logic_rs_size;
    int adder_rs_size;
    int mult_rs_size;
    int div_rs_size;
    int br_rs_size;
    int lsq_rs_size;

    // pipeline registers

    std::vector<Instruction> inst_memory;

    // architectural state (do not change)
    std::vector<int> ARF; // regFile
    std::vector<int> RAT;
    std::vector<int> Memory; // Memory
    bool exception = false; // exception bit
    int exception_inst_num = 0; // 1-indexed instruction number that caused exception

    // register alias table / reorder buffer

    std::vector<ExecutionUnit> units;
    std::unordered_map<std::string, int> label_to_pc;
    std::unordered_map<std::string, int> label_to_mem;
    BranchPredictor bp;

    std::vector<Instruction> fetch_buffer;

    std::vector<ROBEntry> ROB;
    std::unordered_map<UnitType, std::vector<RSEntry>> RS;
    LoadStoreQueue lsq;
    Processor(ProcessorConfig& config);
    CommonDataBus cdb;


    void loadProgram(const std::string& filename);

    void flush();

    void broadcastOnCDB();

    ExecutionUnit* findExecutionUnitByType(std::vector<ExecutionUnit>& units, UnitType type);

    void stageFetch();

    void stageDecode();

    void stageExecuteAndBroadcast();

    bool stageCommit();

    bool step();

    void dumpArchitecturalState();

    void debugPrintCycle();
};
