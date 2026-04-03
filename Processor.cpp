#include "Processor.h"
#include "helpers.h"
using namespace std;

Processor::Processor(ProcessorConfig& config) : lsq(config) {
    pc = 0;
    clock_cycle = 0;
    ARF.resize(config.num_regs, 0);
    RAT.resize(config.num_regs, -1); // initialize RAT to -1 indicating all architectural registers are initially mapped to themselves
    Memory.resize(config.mem_size, 0);

    adder_rs_size = config.adder_rs_size;
    mult_rs_size = config.mult_rs_size;
    div_rs_size = config.div_rs_size;
    logic_rs_size = config.logic_rs_size;
    br_rs_size = config.br_rs_size;
    lsq_rs_size = config.lsq_rs_size;
    rob_size = config.rob_size;

    config.memory_ptr = &Memory;

    // Instantiate Hardware Units
    // Adder
    // Multiplier
    // Divider
    // Branch Computation
    // Bitwise Logic
    // Load-Store Unit
    units.emplace_back(UnitType::ADDER, config);
    units.emplace_back(UnitType::MULTIPLIER, config);
    units.emplace_back(UnitType::DIVIDER, config);
    units.emplace_back(UnitType::BRANCH, config);
    units.emplace_back(UnitType::LOGIC, config);
    units.emplace_back(UnitType::LOADSTORE, config);
};

void Processor::loadProgram(const std::string& filename) {
    ifstream file(filename);

    if(!file.is_open()) {
        cerr << "Error opening file: " << filename << endl;
        return;
    }

    vector<string> lines;
    while(file) {
        string line;
        getline(file, line);
        // Strip Windows \r so label lookups don't get "while\r" instead of "while"
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if(!line.empty()) {
            lines.push_back(line);
        }
    }
    bool inMemTag = false;
    bool inTag = false;
    string currentTag = "";
    int currPc = 0;
    bool startofLine = false;
    // in first pass we will only identify all the labels and their corresponding PCs
    for(const string& line : lines) {
        for(char c : line) {
            if(!startofLine && (c == ' ' || c == '\t' || c == '\n')) {
                continue;
            }
            else if(!startofLine) {
                startofLine = true;
            }
            if(c == '#') break; // comment, ignore rest of line
            if(c == '.'){
                break; //Memory tag, ignore rest of line for now
            }
            else {
                inTag = true;
            }
            if(c == ':') {
                inTag = false;
                label_to_pc[currentTag] = currPc;
                currentTag = "";
                startofLine = false;
                break;
            }
            else if(c == ' ' || c == '\t' || c == '\n') {
                currPc++;
                currentTag = "";
                inTag = false;
                startofLine = false;
                break;
            }
            currentTag += c;
        }
    }
    inTag = false;
    currentTag = "";
    int memIndex = 0;
    // in second pass we will parse instructions and fill instruction memory
    for(const string& line : lines) {
        startofLine = false;   //  reset each line
        bool seenColon = false;     //  reset each line
        currentTag = "";
        //cout << "line: " << line << endl;
        for(int i=0; i<line.size(); i++) {
            if(!startofLine && (line[i]==' ' || line[i]=='\t' || line[i]=='\n')) continue;
            else if(!startofLine) startofLine = true;

            if(line[i] == '#') break;
            if(line[i] == '.') { inMemTag = true; continue; }
            if(inMemTag && line[i] == ':') {
                label_to_mem[currentTag] = memIndex;
                handleMemory(line, i, Memory, memIndex);
                //cout << "Seen memory label: " << currentTag << " at Memory[" << label_to_mem[currentTag] << "]" << memIndex << endl;
                inMemTag = false;
                currentTag = "";
                break;
            }
            if(line[i] == ':') {
                //cout << "Seen label: " << currentTag << endl;
                label_to_pc[currentTag] = inst_memory.size();
                seenColon = true;   //  mark that this line is a label
                currentTag = "";
                continue;
            }
            if(line[i] == ' ' || line[i] == '\t' || line[i] == '\n') {
                if(!seenColon) {    //  only dispatch if it's not a label line
                    //cout << "Processing instruction: " << line << endl;
                    Instruction currInst = handleInst(line, inst_memory, label_to_pc, label_to_mem);
                    inst_memory.push_back(currInst);
                }
                break;
            }
            currentTag += line[i];
        }
    }
}

void Processor::flush() {

};

void Processor::broadcastOnCDB() {};

void Processor::stageFetch() {

    if(pc >= inst_memory.size()) return; // no more instructions to fetch
    if(!fetch_buffer.empty()) return;

    Instruction inst = inst_memory[pc];
    fetch_buffer.push_back(inst);
    //cout << "Fetched instruction: " << inst_memory[pc].op << endl;
    pc++;
    if(isBranch(inst)) {
        int target_pc = inst.imm; // calculate the target PC for branch instructions
        bool prediction = bp.predict(inst.pc, inst.imm, inst.op); // get the branch prediction
        fetch_buffer[0].predicted_taken = prediction;
        if(prediction) {
            pc = target_pc; // if predicted taken, update PC to target
        }
    }

    if(inst.op == OpCode::J) {
        pc = inst.imm; // for jump instruction, update PC to target
    }
    
    return;
};

void Processor::stageDecode() {
    if(fetch_buffer.empty()) return; // nothing to fetch
    // for simplicity, we will fetch one instruction per cycle

    Instruction inst = fetch_buffer[0];

    if(ROB.size() >= rob_size) {
        return; // stall if ROB is full
    }

    //std::cout << "Fetch buffer size: " << fetch_buffer.size() << endl;
    //std::cout << "PC after fetch: " << pc << endl;
    // after fetching, we will have the instruction in the fetch buffer and we will process it in the decode stage
    ROBEntry newROBEntry;
    newROBEntry.validbit = true;
    newROBEntry.readybit = false;
    newROBEntry.arch_reg_id = inst.dest;
    newROBEntry.reg_value = 0; // will be updated when the instruction is executed
    newROBEntry.inst_pc = inst.pc; // store the PC of the instruction in the ROB entry for branch resolution
    newROBEntry.predicted_taken = inst.predicted_taken;
    newROBEntry.branch_taken = false;
    newROBEntry.branch_target = 0;
    newROBEntry.is_branch = false;     
    newROBEntry.branch_pc = -1;

    if (isBranch(inst)) {
        newROBEntry.is_branch = true;
        newROBEntry.branch_pc = inst.pc;
    }
    else {
        newROBEntry.is_branch = false;
    }
    if (inst.op == OpCode::LW) {
        if (!lsq.hasFreeEntry()) return;

        int base_rat = RAT[inst.src1];
        bool base_rdy;
        int base_val, base_tag;
        if (base_rat == -1) {
            base_rdy = true; base_val = ARF[inst.src1]; base_tag = -1;
        } else if (ROB[base_rat].readybit) {
            base_rdy = true; base_val = ROB[base_rat].reg_value; base_tag = -1;
        } else {
            base_rdy = false; base_val = 0; base_tag = base_rat;
        }

        int lw_rob_tag = (int)ROB.size();      
        if (inst.dest != -1 && inst.dest != 0)
            RAT[inst.dest] = lw_rob_tag;
        ROB.push_back(newROBEntry);
        fetch_buffer.erase(fetch_buffer.begin());
        lsq.addToLSQ(
            inst.op,
            lw_rob_tag, // rob tag
            base_val, base_rdy, base_tag,
            inst.imm, // offset
            0, false, -1 // data for store, not ready
        );
        return;
    }
    if (inst.op == OpCode::SW){
        if (!lsq.hasFreeEntry()) return;

        int base_rat = RAT[inst.src1];
        bool base_rdy;
        int base_val, base_tag;
        if (base_rat == -1) {
            base_rdy = true; base_val = ARF[inst.src1]; base_tag = -1;
        } else if (ROB[base_rat].readybit) {
            base_rdy = true; base_val = ROB[base_rat].reg_value; base_tag = -1;
        } else {
            base_rdy = false; base_val = 0; base_tag = base_rat;
        }

        int data_rat = RAT[inst.src2];
        bool data_rdy;
        int data_val, data_tag;
        if (data_rat == -1) {
            data_rdy = true; data_val = ARF[inst.src2]; data_tag = -1;
        } else if (ROB[data_rat].readybit) {
            data_rdy = true; data_val = ROB[data_rat].reg_value; data_tag = -1;
        } else {
            data_rdy = false; data_val = 0; data_tag = data_rat;
        }
        int sw_rob_tag = (int)ROB.size();
        fetch_buffer.erase(fetch_buffer.begin()); 
        ROB.push_back(newROBEntry);
        lsq.addToLSQ(
            inst.op,
            sw_rob_tag, // rob tag
            base_val, base_rdy, base_tag, // base value for store, will be updated in LSQ entry when address is computed
            inst.imm, // offset
            data_val, data_rdy, data_tag // store data
        );
        return;
    }
    RSEntry newRSEntry;
    newRSEntry.op = inst.op;
    newRSEntry.dest_rob_id = ROB.size(); // the index of the new entry in the ROB will be the tag for this instruction
    
    newRSEntry.src1_ready = false;
    newRSEntry.src2_ready = false;
    newRSEntry.src1_valid = true; 
    newRSEntry.src2_valid = true;
    newRSEntry.src1_tag = -1;
    newRSEntry.src2_tag = -1;
    newRSEntry.src1_value = 0;
    newRSEntry.src2_value = 0;

    if (inst.op == OpCode::J) {
        newRSEntry.src1_ready = true;
        newRSEntry.src2_ready = true;
        newRSEntry.src1_valid = false;
        newRSEntry.src2_valid = false;
        newRSEntry.target_pc = inst.imm;
    }
    else {
        if(inst.src1 != -1) { 
            // if there is a source register
            if(RAT[inst.src1] == -1) { 
                // if the source register is not renamed, it means it is ready in ARF
                newRSEntry.src1_value = ARF[inst.src1];
                newRSEntry.src1_ready = true;
            }
            else { 
                // if the source register is renamed, we need to check the ROB to see if it is ready
                int rob_id = RAT[inst.src1];
                if(ROB[rob_id].readybit) {
                    newRSEntry.src1_value = ROB[rob_id].reg_value;
                    newRSEntry.src1_ready = true;
                }
                else {
                    newRSEntry.src1_tag = rob_id; 
                    newRSEntry.src1_ready = false;
                }
            }
        }
        else {
            newRSEntry.src1_valid = false;
            newRSEntry.src1_ready = true; // no src1, treat as ready
        }

        if(isBranch(inst)) {
            newROBEntry.branch_pc = inst.pc;
            newROBEntry.predicted_taken = inst.predicted_taken;
            newRSEntry.target_pc = inst.imm; // for branch instructions, we will use the immediate field to store the target PC for easier access during execution
        }

        if(inst.op == OpCode::ADDI || inst.op == OpCode::SLTI || inst.op == OpCode::ANDI || inst.op == OpCode::ORI || inst.op == OpCode::XORI) {
            newRSEntry.src2_value = inst.imm;
            newRSEntry.src2_ready = true;
        }
        else if(inst.src2 != -1) { 
            // if there is a second source register
            if(RAT[inst.src2] == -1) { 
                // if the source register is not renamed, it means it is ready in ARF
                newRSEntry.src2_value = ARF[inst.src2];
                newRSEntry.src2_ready = true;
            }
            else { 
                // if the source register is renamed, we need to check the ROB to see if it is ready
                int rob_id = RAT[inst.src2];
                if(ROB[rob_id].readybit) {
                    newRSEntry.src2_value = ROB[rob_id].reg_value;
                    newRSEntry.src2_ready = true;
                }
                else {
                    newRSEntry.src2_tag = rob_id; 
                    newRSEntry.src2_ready = false;
                }
            }
        }
        else {
            newRSEntry.src2_valid = false;
            newRSEntry.src2_ready = true; // no src2, treat as ready
        }
    }

    UnitType unit = getUnitType(inst);
    ExecutionUnit* target_unit = findExecutionUnitByType(units, unit);
    if (target_unit == nullptr) {
        return;
    }
    if(inst.op != OpCode::J){
        bool rs_has_space = false;
        for (auto& slot : target_unit->RS[unit]) {
            if (!slot.busy) { rs_has_space = true; break; }
        }
        if (!rs_has_space) return; }// stall if no RS slot available in target unit}

    if (inst.dest != -1 && inst.dest != 0 &&
        inst.op != OpCode::SW &&
        !isBranch(inst) && inst.op != OpCode::J) { // if there is a destination register and it's not x0 and the instruction is not a store or branch or jump

        RAT[inst.dest] = ROB.size(); // rename the destination register to the new ROB entry
    }

    fetch_buffer.erase(fetch_buffer.begin()); // remove the instruction from fetch buffer
    ROB.push_back(newROBEntry); // add the instruction to the ROB

    if (inst.op == OpCode::J) {
        ROB.back().readybit = true;  // J has no data result, always ready to commit
    }

    if (inst.op != OpCode::J) {
        target_unit->addToRS(
            inst,
            newRSEntry.dest_rob_id,
            newRSEntry.src1_value,
            newRSEntry.src1_ready,
            newRSEntry.src1_tag,
            newRSEntry.src2_value,
            newRSEntry.src2_ready,
            newRSEntry.src2_tag
        );
    }
};

ExecutionUnit* Processor::findExecutionUnitByType(std::vector<ExecutionUnit>& units, UnitType type) {
    for (auto& unit : units) {
        if (unit.name == type) {
            return &unit;
        }
    }
    return nullptr;
}

void Processor::stageExecuteAndBroadcast() {

    cdb.clear(); // clear CDB at the beginning of the execute stage

    for (auto& unit : units) {
        if (unit.name == UnitType::LOADSTORE) continue;
        unit.executeCycle(cdb);   // calls advancePipeline → produceResult → cdb
    }
    lsq.executeLSQCycle(cdb, Memory);

    // finding an instruction that has both source values ready in the RS of 
    // each unit and issuing it to the pipeline of the corresponding unit. 
    // We issue at most one instruction per unit per cycle, prioritising the oldest (lowest ROB tag).
    for(auto& unit : units) {
        if (unit.name == UnitType::LOADSTORE) continue;
        int idx = unit.selectOldestReadyInstruction(unit.name);
        if(idx != -1) {
            if(!unit.Pipeline.empty() && !unit.Pipeline.back().has_value()){
                unit.issueToPipeline(unit.RS[unit.name][idx]);
                unit.removeFromRS(idx, unit.name);
            }
        }
    }

    // 1. Update ROB from CDB results first
    bool exception_this_cycle = false;
    for(const Result& res : cdb.getResults()) {
        if(res.tag < (int)ROB.size()) {
            ROB[res.tag].readybit  = true;
            ROB[res.tag].reg_value = res.value;
            if (res.is_branch) {
                ROB[res.tag].branch_taken  = res.taken;
                ROB[res.tag].branch_target = res.target_pc;
            }
            if (res.has_exceptions) {
                exception = true;
                exception_this_cycle = true;
            }
        }
    }

    // If exception detected, flush all pipelines now so they don't re-broadcast next cycle
    if (exception_this_cycle) {
        for (auto& unit : units) {
            for (auto& stage : unit.Pipeline) stage = std::nullopt;
        }
    }

    // 2. Forward CDB results to RS entries and LSQ so they can wake up next cycle
    lsq.captureFromCDB_LSQ(cdb);
    for(auto& unit : units) {
        unit.captureFromCDB(cdb);
    }
};

void Processor::stageCommit() {
    if(ROB.empty()) return; // nothing to commit

    if(exception) {
        pc = ROB[0].inst_pc; // set PC to the instruction that caused the exception
        ROB.clear();
        lsq.flush();
        fetch_buffer.clear();
        for(auto& unit : units) {
            for(auto& [u, slots] : unit.RS) {
                for(auto& slot : slots) {
                    slot.busy = false;
                }
            }
            for (auto& stage : unit.Pipeline) stage = std::nullopt;
        }
        
        std::fill(RAT.begin(), RAT.end(), -1);
        //exception = false;
        return;
    }
    ROBEntry& head = ROB[0];
    if(!head.readybit) {
        return; // head of ROB is not ready to commit
    }

    if(head.is_branch) { // if the instruction at the head of the ROB is a branch (but not a jump since jump is unconditional and doesn't require branch prediction)
        bool was_correct = (head.branch_taken == head.predicted_taken);
        bp.update(head.branch_pc, head.branch_target, head.branch_taken, was_correct);

        if (!was_correct) {
            pc = head.branch_taken ? head.branch_target : (head.branch_pc + 1);
            ROB.clear();
            lsq.flush();
            fetch_buffer.clear();
            for(auto& unit : units) {
                for(auto& [u, slots] : unit.RS)
                    for(auto& slot : slots) slot.busy = false;
                for(auto& stage : unit.Pipeline) stage = std::nullopt;
            }
            std::fill(RAT.begin(), RAT.end(), -1);
            return; // don't continue commit processing this cycle
        }
        
    }

    if (head.inst_pc >= 0 && head.inst_pc < (int)inst_memory.size() &&
        inst_memory[head.inst_pc].op == OpCode::SW) {
        lsq.commitStore(Memory); 
    }
    
    int arch_reg_id = head.arch_reg_id;
    int value = head.reg_value;

    if (arch_reg_id > 0 && arch_reg_id < (int)ARF.size()) {
        ARF[arch_reg_id] = head.reg_value;
        // Only free RAT if this ROB entry is still the latest writer
        if (RAT[arch_reg_id] == 0) { 
            RAT[arch_reg_id] = -1;
        }
    }

    // branch update

    ROB.erase(ROB.begin()); // remove the head of the ROB
    //now need to decrement all ROB tags in RAT and RS by 1 since we removed the head of the ROB

    lsq.decrementTags();
    for(auto& rat_entry : RAT) {
        if(rat_entry > 0) {
            rat_entry--; // decrement all ROB tags in RAT by 1 since we removed the head of the ROB
        }
    }

    for(auto& unit : units) {
        for(auto& [u, slots] : unit.RS) {
            for(auto& slot : slots) {
                if(slot.busy) {
                    if(slot.src1_tag > 0) slot.src1_tag--; // decrement source tags in RS by 1
                    if(slot.src2_tag > 0) slot.src2_tag--;
                    if(slot.dest_rob_id > 0) slot.dest_rob_id--; // decrement dest tag in RS by 1
                }
            }
        }
        for(auto& stage : unit.Pipeline) {
            if(stage.has_value()) {
                if(stage->tag > 0) stage->tag--; // decrement tags in pipeline by 1
            }
        }
    }
};

bool Processor::step() {
    clock_cycle++;
    stageFetch();
    stageDecode();
    stageExecuteAndBroadcast();
    stageCommit();

    // If an exception was handled this cycle (ROB flushed), stop simulation
    if (exception && ROB.empty()) return false;

    bool done = fetch_buffer.empty() && ROB.empty() &&
                lsq.isEmpty() && pc >= (int)inst_memory.size();
    return !done;
}

void Processor::dumpArchitecturalState() {
    std::cout << "\n=== ARCHITECTURAL STATE (CYCLE " << clock_cycle << ") ===\n";
    for (int i = 0; i < (int)ARF.size(); i++) {
        std::cout << "x" << i << ": " << std::setw(4) << ARF[i] << " | ";
        if ((i+1) % 8 == 0) std::cout << std::endl;
    }
    if (exception) {
        std::cout << "EXCEPTION raised by instruction " << pc + 1 << std::endl;
    }
    std::cout << "Branch Predictor Stats: " << bp.correct_predictions << "/" << bp.total_branches << " correct.\n";
    // Print memory 50 values per line to match expected ans file format
    for (int i = 0; i < (int)Memory.size(); i++) {
        std::cout << Memory[i];
        if ((i + 1) % 50 == 0 || i + 1 == (int)Memory.size())
            std::cout << "\n";
        else
            std::cout << " ";
    }
}