#include "BranchPredictor.h"

bool BranchPredictor::predict(int current_pc, int imm, OpCode op) {
    if (op == OpCode::BEQ || op == OpCode::BNE || op == OpCode::BLT || op == OpCode::BLE) {
        if (state.find(current_pc) != state.end() && state.at(current_pc) >= 2) {
            return true;
        }else {
            return false;
        }
    }
    return false; // default to not taken for non-branch instructions, though ideally this function should only be called for branches
}

void BranchPredictor::update(int pc, int actual_target, bool taken, bool was_correct) {
    total_branches++;
    if (was_correct) correct_predictions++;

    if (state.find(pc) == state.end()) {
        state[pc] = 1;
    }

    if (taken) {
        if (state[pc] < 3) state[pc]++;  
    } else {
        if (state[pc] > 0) state[pc]--;  
    }
}
