#include "BranchPredictor.h"

bool BranchPredictor::predict(int current_pc, int imm, OpCode op) {
    if (state.find(current_pc) == state.end()) {
        state[current_pc] = 2; // loops are taken by default
    }
    return state[current_pc] >= 2; // Taken when Weakly or Strongly Taken
}

void BranchPredictor::update(int pc, int actual_target, bool taken, bool was_correct) {
    total_branches++;
    if (was_correct) correct_predictions++;

    if (state.find(pc) == state.end()) {
        state[pc] = 2;
    }

    if (taken) {
        if (state[pc] < 3) state[pc]++;  // move toward Strongly Taken
    } else {
        if (state[pc] > 0) state[pc]--;  // move toward Strongly Not-Taken
    }
}