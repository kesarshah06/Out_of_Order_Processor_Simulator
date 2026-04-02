#include "BranchPredictor.h"

bool BranchPredictor::predict(int current_pc, int imm, OpCode op) {
    if (state.find(current_pc) == state.end()) {
        state[current_pc] = 0; 
    }
    return state[current_pc] < 2; 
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
