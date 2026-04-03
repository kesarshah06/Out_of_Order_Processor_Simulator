#include "Basics.h"
#include "ExecutionUnit.h"
#include "BranchPredictor.h"
#include "helpers.h"
#include <iostream>
#include <cstdint>
#include <stdexcept>
using namespace std;

ExecutionUnit::ExecutionUnit(UnitType unit_name, const ProcessorConfig& cfg) : name(unit_name), config(cfg) {
    RS[UnitType::ADDER].resize(config.adder_rs_size);
    RS[UnitType::MULTIPLIER].resize(config.mult_rs_size);
    RS[UnitType::DIVIDER].resize(config.div_rs_size);
    RS[UnitType::LOGIC].resize(config.logic_rs_size);
    RS[UnitType::LOADSTORE].resize(config.lsq_rs_size);
    RS[UnitType::BRANCH].resize(config.br_rs_size);

    switch (name) {
        case UnitType::ADDER:
            latency = config.add_lat;
            break;
        case UnitType::MULTIPLIER:
            latency = config.mul_lat;
            break;
        case UnitType::DIVIDER:
            latency = config.div_lat;
            break;
        case UnitType::LOADSTORE:
            latency = config.mem_lat;
            break;
        case UnitType::LOGIC:
            latency = config.logic_lat;
            break;
        case UnitType::BRANCH:
            latency = config.add_lat;
            break;
    }
    if (latency < 1) {
        latency = 1;
    }
    Pipeline.resize(latency);
}

int RegisterFile::read(int reg) const {
    return regs[reg];
}

void RegisterFile::write(int reg, int value) {
    regs[reg] = value;
}

void CommonDataBus::addResult(const Result& res) {
    broadcasts.push_back(res);
}

const std::vector<Result>& CommonDataBus::getResults() const {
    return broadcasts;
}

void CommonDataBus::clear() {
    broadcasts.clear();
}

bool CommonDataBus::hasResult() const {
    return !broadcasts.empty();
}

bool CommonDataBus::hasExceptionBroadcast() const {
    for (const Result& res : broadcasts) {
        if (res.has_exceptions) {
            return true;
        }
    }
    return false;
}

void ExecutionUnit::executeCycle(CommonDataBus& cdb) {
    advancePipeline(cdb);
}

void ExecutionUnit::captureResult(const Result& res) {
    for (auto& [unit, slots] : RS) {
        for (auto& slot : slots) {
            if (!slot.busy) continue;
            if (!slot.src1_ready && slot.src1_tag == res.tag) {
                slot.src1_value = res.value;
                slot.src1_ready = true;
            }
            if (!slot.src2_ready && slot.src2_tag == res.tag) {
                slot.src2_value = res.value;
                slot.src2_ready = true;
            }
        }
    }
}


void ExecutionUnit::captureFromCDB(const CommonDataBus& cdb) {
    for (const Result& res : cdb.getResults()) {
        captureResult(res);
    }
}

void ExecutionUnit::advancePipeline(CommonDataBus& cdb) {
    if (Pipeline.empty()) {
        return;
    }
    if (Pipeline[0].has_value()) {
        //std::cerr << "  [PRODUCE] unit pipeline firing tag=" << Pipeline[0]->tag << "\n";
        if (Pipeline[0].has_value()) {
            /*std::cerr << "  [PRODUCE] tag=" << Pipeline[0]->tag 
                    << " op=" << (int)Pipeline[0]->op
                    << " r1=" << Pipeline[0]->r1
                    << " r2=" << Pipeline[0]->r2 << "\n";*/
            produceResult(cdb, Pipeline[0].value());
        }
    }
    for (size_t i = 0; i + 1 < Pipeline.size(); ++i) {
        Pipeline[i] = Pipeline[i + 1];
    }
    Pipeline.back() = std::nullopt;

}

void ExecutionUnit::issueToPipeline(const RSEntry& entry) {
    if (Pipeline.empty() || Pipeline.back().has_value()) {
        return;
    }
    if (!entry.src1_ready || !entry.src2_ready) {
        return;
    }

    if (Pipeline.back().has_value()) return;

    PipelineStage stage{};
    stage.busy = true;
    stage.op = entry.op;
    stage.tag = entry.dest_rob_id;
    stage.r1 = entry.src1_value;
    stage.r2 = entry.src2_value;
    stage.v1 = entry.src1_ready;
    stage.v2 = entry.src2_ready;
    stage.taken = false;
    stage.target_pc = entry.target_pc; // for branch instructions, the target PC is stored in the RSEntry

    Pipeline.back() = stage;
}

bool ExecutionUnit::isPipelineEmpty() const {
    for (const auto& stage : Pipeline) {
        if (stage.has_value()) {
            return false;
        }
    }
    return true;
}
//std::unordered_map<UnitType, std::vector<RSEntry>> RS;
bool ExecutionUnit::addToRS(const Instruction& instr, int rob_tag,int src1_val, bool src1_ready,int src1_tag,int src2_val, bool src2_ready, int src2_tag) {
    UnitType unit = getUnitType(instr);
    auto& slots = RS[unit];

    for (auto& slot : slots) {
        if (!slot.busy) {
             //std::cerr << "  [ADDTORS] unit=" << (int)unit << " op=" << (int)instr.op << " tag=" << rob_tag << "\n";
            slot.busy        = true;
            slot.op          = instr.op;
            slot.dest_rob_id = rob_tag;
            slot.src1_value  = src1_val;
            slot.src1_ready  = src1_ready;
            slot.src2_value  = src2_val;
            slot.src2_ready  = src2_ready;
            slot.src1_tag    = src1_tag;
            slot.src2_tag    = src2_tag;
            slot.target_pc   = instr.imm;
            return true;
        }
    }
    //RS full, must stall
    return false;
}

int ExecutionUnit::selectOldestReadyInstruction(UnitType unit) const {
    const auto& rs_entries = RS.at(unit);
    int oldest_index = -1;
    int lowest_rob_tag = INT32_MAX;
    for (size_t i = 0; i < rs_entries.size(); ++i) {
        if (!rs_entries[i].busy) {
            continue;
        }
        if (rs_entries[i].src1_ready && rs_entries[i].src2_ready) {
            if (rs_entries[i].dest_rob_id < lowest_rob_tag) {
                lowest_rob_tag = rs_entries[i].dest_rob_id;
                oldest_index = static_cast<int>(i);
            }
        }
    }
    return oldest_index;
}

void ExecutionUnit::removeFromRS(size_t index, UnitType unit) {
    auto& rs_entries = RS[unit];
    if ( index < rs_entries.size()) {
        rs_entries[index].busy = false; // mark the slot as free
        //std::cerr << "  [REMOVERS] unit=" << (int)unit << " tag=" << rs_entries[index].dest_rob_id << "\n";
    }
}


void ExecutionUnit::produceResult(CommonDataBus& cdb, const PipelineStage& stage) {
    const OpCode op = stage.op;
    const int tag = stage.tag;
    const auto broadcastException = [&]() {
        cdb.addResult(Result{tag, false, 0, false, 0, true});
    };

    switch (op) {
        case OpCode::ADD:
        case OpCode::ADDI: {
            long long tmp = static_cast<long long>(stage.r1) + static_cast<long long>(stage.r2);
            if (tmp > INT32_MAX || tmp < INT32_MIN) {
                broadcastException();
                break;
            }
            cdb.addResult(Result{tag, false, tmp, false, 0, false});
            break;
        }
        case OpCode::SUB: {
            long long tmp = static_cast<long long>(stage.r1) - static_cast<long long>(stage.r2);
            if (tmp > INT32_MAX || tmp < INT32_MIN) {
                broadcastException();
                break;
            }
            cdb.addResult(Result{tag, false, tmp, false, 0, false});
            break;
        }
        case OpCode::REM: {
            if (stage.r2 == 0) {
                broadcastException();
                break;
            }
            cdb.addResult(Result{tag, false, stage.r1 % stage.r2, false, 0, false});
            break;
        }
        case OpCode::MUL: {
            long long tmp = static_cast<long long>(stage.r1) * static_cast<long long>(stage.r2);
            if (tmp > INT32_MAX || tmp < INT32_MIN) {
                broadcastException();
                break;
            }
            cdb.addResult(Result{tag, false, tmp, false, 0, false});
            break;
        }
        case OpCode::DIV: {
            if (stage.r2 == 0) {
                //cout << "Division by zero exception in ROB entry " << tag << endl;
                broadcastException();
                break;
            }
            cdb.addResult(Result{tag, false, stage.r1 / stage.r2, false, 0, false});
            break;
        }
        case OpCode::LW: {
            int addr = stage.r1 + stage.r2;
            if (addr < 0 || addr >= (int)config.mem_size) {
                broadcastException();
                break;
            }
            cdb.addResult(Result{tag, false, addr, false, 0, false});
            break;
        }
        case OpCode::SW: {
            int addr = stage.r1 + stage.r2;
            if (addr < 0 || addr >= (int)config.mem_size) {
                broadcastException();
                break;
            }
            cdb.addResult(Result{tag, false, addr, false, 0, false});
            break;
        }
        case OpCode::BEQ:
        case OpCode::BNE:
        case OpCode::BLT:
        case OpCode::BLE: {
            bool taken = false;
            if (op == OpCode::BEQ) {
                taken = (stage.r1 == stage.r2);
            } else if (op == OpCode::BNE) {
                taken = (stage.r1 != stage.r2);
            } else if (op == OpCode::BLT) {
                taken = (stage.r1 < stage.r2);
            } else {
                taken = (stage.r1 <= stage.r2);
            }
            cdb.addResult(Result{tag, true, 0, taken, stage.target_pc, false});
            break;
        }
        case OpCode::SLT:
        case OpCode::SLTI: {
            cdb.addResult(Result{tag, false, (stage.r1 < stage.r2) ? 1 : 0, false, 0, false});
            break;
        }
        case OpCode::J: {
            cdb.addResult(Result{tag, true, 0, true, stage.target_pc, false});
            break;
        }
        case OpCode::AND:
        case OpCode::ANDI: {
            cdb.addResult(Result{tag, false, stage.r1 & stage.r2, false, 0, false});
            break;
        }
        case OpCode::OR:
        case OpCode::ORI: {
            cdb.addResult(Result{tag, false, stage.r1 | stage.r2, false, 0, false});
            break;
        }
        case OpCode::XOR:
        case OpCode::XORI: {
            cdb.addResult(Result{tag, false, stage.r1 ^ stage.r2, false, 0, false});
            break;
        }
    }

}