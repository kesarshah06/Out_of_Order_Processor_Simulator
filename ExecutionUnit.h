#pragma once
#include <iostream>
#include <vector>
#include <string>
#include <optional>
#include "Basics.h"

struct PipelineStage {
    bool busy;
    Instruction instr;
    int tag;        // ROB tag
    int r1, r2;     // operands
    bool v1, v2;    // operand ready flags
    // for branch
    bool taken;
    int target_pc;
};
<<<<<<< Updated upstream
=======

>>>>>>> Stashed changes
struct Result {
    int tag;
    bool is_branch;
    long long value;  // valid if not branch
    bool taken;       // valid if branch
    int target_pc;    // valid if branch
};

class CommonDataBus {
public:
    std::vector<Result> broadcasts;
    void addResult(const Result& res);
    const std::vector<Result>& getResults() const;
    void clear();
    bool hasResult() const;
};

class ExecutionUnit {
public:
    // per-unit reservation station
    UnitType name;
    int latency;
    
    bool has_result = false; // result flag
    bool has_exception = false; // exception flag
    // dependency handling
    void captureResult(const Result& res);
    void captureFromCDB(const CommonDataBus& cdb);
    //core cycle
    void executeCycle();
    //pipline helpers
    void advancePipeline();
    void issueToPipeline(const RSEntry& entry);
    bool isPipelineEmpty() const;;
    //pipeline
    std::vector<std::optional<PipelineStage>> Pipeline; // size = latency
    //RS
    void addToRS(const Instruction& instr, int rob_tag);
    int selectOldestReadyInstruction() const;
    void removeFromRS(int index);
    bool hasFreeRSEntry() const;
    //execution
    void produceResult(CommonDataBus& cdb, const PipelineStage& stage);

};

