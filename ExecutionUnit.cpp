#include "Basics.h"
#include "ExecutionUnit.h"
#include "BranchPredictor.h"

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

void ExecutionUnit::executeCycle() {
    advancePipeline();
}

void ExecutionUnit::captureResult(const Result& res) {
    // Hook point for waking dependent RS entries from a broadcast.
    (void)res;
}

void ExecutionUnit::captureFromCDB(const CommonDataBus& cdb) {
    for (const Result& res : cdb.getResults()) {
        captureResult(res);
    }
}

void ExecutionUnit::advancePipeline() {
    if (Pipeline.empty()) {
        return;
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

    PipelineStage stage{};
    stage.busy = true;
    stage.tag = entry.dest_rob_id;
    stage.r1 = entry.src1_value;
    stage.r2 = entry.src2_value;
    stage.v1 = entry.src1_ready;
    stage.v2 = entry.src2_ready;
    stage.taken = false;
    stage.target_pc = 0;
    stage.instr.op = entry.op;
    stage.instr.dest = entry.dest_rob_id;
    stage.instr.src1 = entry.src1_value;
    stage.instr.src2 = entry.src2_value;
    stage.instr.imm = 0;
    stage.instr.pc = 0;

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

void ExecutionUnit::addToRS(const Instruction& instr, int rob_tag) {
    
}

int ExecutionUnit::selectOldestReadyInstruction() const {
    return -1; //implement
}

void ExecutionUnit::removeFromRS(int index) {
    
}

bool ExecutionUnit::hasFreeRSEntry() const {
    return true; //implement
}

void ExecutionUnit::produceResult(CommonDataBus& cdb, const PipelineStage& stage) {
    const Instruction& instr = stage.instr;
    const int tag = stage.tag;

    has_result = false;
    has_exception = false;

    switch (instr.op) {
        case OpCode::ADD: {
            long long tmp = static_cast<long long>(instr.src1) + static_cast<long long>(instr.src2);
            if (tmp > INT32_MAX || tmp < INT32_MIN) {
                has_exception = true;
                break;
            }
            has_result = true;
            cdb.addResult(Result{tag, false, tmp, false, 0});
            break;
        }
        case OpCode::ADDI: {
            long long tmp = static_cast<long long>(instr.src1) + static_cast<long long>(instr.imm);
            if (tmp > INT32_MAX || tmp < INT32_MIN) {
                has_exception = true;
                break;
            }
            has_result = true;
            cdb.addResult(Result{tag, false, tmp, false, 0});
            break;
        }
        case OpCode::SUB: {
            long long tmp = static_cast<long long>(instr.src1) - static_cast<long long>(instr.src2);
            if (tmp > INT32_MAX || tmp < INT32_MIN) {
                has_exception = true;
                break;
            }
            has_result = true;
            cdb.addResult(Result{tag, false, tmp, false, 0});
            break;
        }
        case OpCode::REM: {
            if (instr.src2 == 0) {
                has_exception = true;
                break;
            }
            has_result = true;
            cdb.addResult(Result{tag, false, instr.src1 % instr.src2, false, 0});
            break;
        }
        case OpCode::MUL: {
            long long tmp = static_cast<long long>(instr.src1) * static_cast<long long>(instr.src2);
            if (tmp > INT32_MAX || tmp < INT32_MIN) {
                has_exception = true;
                break;
            }
            has_result = true;
            cdb.addResult(Result{tag, false, tmp, false, 0});
            break;
        }
        case OpCode::DIV: {
            if (instr.src2 == 0) {
                has_exception = true;
                break;
            }
            has_result = true;
            cdb.addResult(Result{tag, false, instr.src1 / instr.src2, false, 0});
            break;
        }
        case OpCode::LW:
        case OpCode::SW: {
            int addr = instr.src1 + instr.imm;
            if (addr < 0 || addr >= 1024) {
                has_exception = true;
                break;
            }
            has_result = true;
            cdb.addResult(Result{tag, false, addr, false, 0});
            break;
        }
        case OpCode::BEQ: {
            bool taken = (instr.src1 == instr.src2);
            BranchPredictor bp;
            bp.update(instr.pc, taken ? instr.pc + instr.imm : instr.pc + 1, taken, true);
            has_result = true;
            cdb.addResult(Result{tag, true, 0, taken, taken ? instr.pc + instr.imm : instr.pc + 1});
            break;
        }
        case OpCode::BNE: {
            bool taken = (instr.src1 != instr.src2);
            BranchPredictor bp;
            bp.update(instr.pc, taken ? instr.pc + instr.imm : instr.pc + 1, taken, true);
            has_result = true;
            cdb.addResult(Result{tag, true, 0, taken, taken ? instr.pc + instr.imm : instr.pc + 1});
            break;
        }
        case OpCode::BLT: {
            bool taken = (instr.src1 < instr.src2);
            BranchPredictor bp;
            bp.update(instr.pc, taken ? instr.pc + instr.imm : instr.pc + 1, taken, true);
            has_result = true;
            cdb.addResult(Result{tag, true, 0, taken, taken ? instr.pc + instr.imm : instr.pc + 1});
            break;
        }
        case OpCode::BLE: {
            bool taken = (instr.src1 <= instr.src2);
            BranchPredictor bp;
            bp.update(instr.pc, taken ? instr.pc + instr.imm : instr.pc + 1, taken, true);
            has_result = true;
            cdb.addResult(Result{tag, true, 0, taken, taken ? instr.pc + instr.imm : instr.pc + 1});
            break;
        }
        case OpCode::SLT: {
            has_result = true;
            cdb.addResult(Result{tag, false, (instr.src1 < instr.src2) ? 1 : 0, false, 0});
            break;
        }
        case OpCode::SLTI: {
            has_result = true;
            cdb.addResult(Result{tag, false, (instr.src1 < instr.imm) ? 1 : 0, false, 0});
            break;
        }
        case OpCode::J: {
            has_result = true;
            cdb.addResult(Result{tag, true, 0, true, instr.pc + instr.imm});
            break;
        }
        case OpCode::AND: {
            has_result = true;
            cdb.addResult(Result{tag, false, instr.src1 & instr.src2, false, 0});
            break;
        }
        case OpCode::OR: {
            has_result = true;
            cdb.addResult(Result{tag, false, instr.src1 | instr.src2, false, 0});
            break;
        }
        case OpCode::XOR: {
            has_result = true;
            cdb.addResult(Result{tag, false, instr.src1 ^ instr.src2, false, 0});
            break;
        }
        case OpCode::ANDI: {
            has_result = true;
            cdb.addResult(Result{tag, false, instr.src1 & instr.imm, false, 0});
            break;
        }
        case OpCode::ORI: {
            has_result = true;
            cdb.addResult(Result{tag, false, instr.src1 | instr.imm, false, 0});
            break;
        }
        case OpCode::XORI: {
            has_result = true;
            cdb.addResult(Result{tag, false, instr.src1 ^ instr.imm, false, 0});
            break;
        }
    }

}
