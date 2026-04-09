#pragma once
#include <iostream>
#include <vector>
#include <string>
#include <optional>
#include "Basics.h"

class RegisterFile {
public:
    std::vector<int> regs;

    int read(int reg) const;
    void write(int reg, int value);
};
struct PipelineStage {
    bool busy;
    OpCode op;
    int tag;        // ROB tag
    int r1, r2;     // operands
    bool v1, v2;    // operand ready flags
    // for branch
    bool taken;
    int target_pc;
};
struct Result {
    int tag;
    bool is_branch;
    long long value;  // valid if not branch
    bool taken;       // valid if branch
    int target_pc;    // valid if branch
    bool has_exceptions = false; // flag for exception
};

class CommonDataBus {
public:
    std::vector<Result> broadcasts;
    void addResult(const Result& res);
    const std::vector<Result>& getResults() const;
    void clear();
    bool hasResult() const;
    bool hasExceptionBroadcast() const;
};

class ExecutionUnit {
public:
    ExecutionUnit(UnitType unit_name, const ProcessorConfig& cfg);
    // per-unit reservation station
    UnitType name;
    int latency;
    ProcessorConfig config;
    std::unordered_map<UnitType, std::vector<RSEntry>> RS;
    //std::unordered_map<UnitType, int> latencies;

    // dependency handling
    void captureResult(const Result& res);
    void captureFromCDB(const CommonDataBus& cdb);
    //core cycle
    void executeCycle(CommonDataBus& cdb);
    //pipline helpers
    void advancePipeline(CommonDataBus& cdb);
    void issueToPipeline(const RSEntry& entry, CommonDataBus& cdb);
    bool isPipelineEmpty() const;;
    //pipeline
    std::vector<std::optional<PipelineStage>> Pipeline; // size = latency
    //RS
    bool addToRS(const Instruction& instr, int rob_tag,int src1_val, bool src1_ready,int src1_tag, int src2_val, bool src2_ready, int src2_tag);
    int selectOldestReadyInstruction(UnitType unit) const;
    void removeFromRS(size_t index, UnitType unit);
    void removeFromRSByTag(int tag, UnitType unit);
    // RS removal tracking
    std::vector<std::pair<int, UnitType>> pending_removals;
    //execution
    void produceResult(CommonDataBus& cdb, const PipelineStage& stage);
    UnitType getUnitTypeFromOp(OpCode op) const;
    void decrementPendingTags();
};

