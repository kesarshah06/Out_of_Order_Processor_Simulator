#include "BranchPredictor.h"

int BranchPredictor::predict(int current_pc, int imm, OpCode op) {
    if (op == OpCode::BEQ || op == OpCode::BNE || op == OpCode::BLT || op == OpCode::BLE) {
        if (state.find(current_pc) != state.end() && state.at(current_pc) < 2) {
            return current_pc + imm;
        }else {
            return current_pc + 1;
        }
    }
    return current_pc + 1;
}

void BranchPredictor::update(int pc, int actual_target, bool taken, bool was_correct) {
    total_branches++;
    if (was_correct) {
        correct_predictions++;
    }
    if (taken){
        if (state.find(pc) != state.end()) {
            state[pc] = state[pc] - 1 > 0 ? state[pc] - 1 : 0;
        }
    } else {
        if (state.find(pc) != state.end()) {
            state[pc] = state[pc] + 1 < 3 ? state[pc] + 1 : 3;
        }
    }
}
