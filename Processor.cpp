#include "Processor.h"
#include "helpers.h"
using namespace std;


Processor::Processor(ProcessorConfig& config) : lsq(config) {
    pc = 0;
    clock_cycle = 0;
    ARF.resize(config.num_regs, 0);
    RAT.resize(config.num_regs, -1); // initialize RAT to -1 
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
        // strip Windows \r so label 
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
        if(inst.imm == -1) target_pc = pc;
        bool prediction = bp.predict(inst.pc, inst.imm, inst.op); // get the branch prediction
        fetch_buffer[0].predicted_taken = prediction;
        if(prediction) {
            pc = target_pc; // if predicted taken, update PC to target
        }
    }

    if(inst.op == OpCode::J) {
        if(inst.imm != -1) {
            pc = inst.imm; // for jump instruction, update PC to target
        }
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
    newROBEntry.inst_pc = inst.pc;
    newROBEntry.op = inst.op;
    newROBEntry.unique_id = next_instruction_id++;
 // store the PC of the instruction in the ROB entry for branch resolution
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
            newROBEntry.unique_id,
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
            newROBEntry.unique_id,
            base_val, base_rdy, base_tag, // base value for store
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
                // if the source register is not renamed it is ready in ARF
                newRSEntry.src1_value = ARF[inst.src1];
                newRSEntry.src1_ready = true;
            }
            else { 
                // if the source register is renamed we need to check the ROB to see if it is ready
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
            newRSEntry.src1_ready = true; // no src1 sotreat as ready
        }

        if(isBranch(inst)) {
            newROBEntry.branch_pc = inst.pc;
            newROBEntry.predicted_taken = inst.predicted_taken;
            newRSEntry.target_pc = inst.imm; // for branch instructions we will use the immediate field to store the target PC for easier access during execution
        }

        if(inst.op == OpCode::ADDI || inst.op == OpCode::SLTI || inst.op == OpCode::ANDI || inst.op == OpCode::ORI || inst.op == OpCode::XORI) {
            newRSEntry.src2_value = inst.imm;
            newRSEntry.src2_ready = true;
        }
        else if(inst.src2 != -1) { 
            // if there is a second source register
            if(RAT[inst.src2] == -1) { 
                // if the source register is not renamed it is ready in ARF
                newRSEntry.src2_value = ARF[inst.src2];
                newRSEntry.src2_ready = true;
            }
            else { 
                // if the source register is renamed we need to check the ROB to see if it is ready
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
            newRSEntry.src2_ready = true; // no src2 treat as ready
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
        if (!rs_has_space) return; }// stall if no RS slot available in target unit

    if (inst.dest != -1 && inst.dest != 0 &&
        inst.op != OpCode::SW &&
        !isBranch(inst) && inst.op != OpCode::J) { // if there is a destination register and it's not x0 

        RAT[inst.dest] = ROB.size(); // rename the destination register to the new ROB entry
    }

    fetch_buffer.erase(fetch_buffer.begin()); // remove the instruction from fetch buffer
    ROB.push_back(newROBEntry); // add the instruction to the ROB

    if (inst.op == OpCode::J) {
        ROB.back().readybit    = true;  // J has no data result; commit in next cycle
        ROB.back().ready_cycle = clock_cycle; // gate: can't commit same cycle as decode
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
    cdb.clear();

    // ── Step 1: Release RS entries that completed in the PREVIOUS cycle ──────────
    // Mirrors the reference's releaseCompletedRSEntries() called before execute.
    // Freed slots become visible to the Issue step below.
    for (auto& unit : units) {
        for (const auto& [tag, unitType] : unit.pending_removals) {
            unit.removeFromRSByTag(tag, unitType);
        }
        unit.pending_removals.clear();
    }

    // ── Step 2: Issue oldest ready instruction to each ALU pipeline ──────────────
    // Happens BEFORE execute/capture so newly woken entries (from last cycle's CDB)
    // are issuable, but entries woken by THIS cycle's CDB must wait until next cycle.
    for (auto& unit : units) {
        if (unit.name == UnitType::LOADSTORE) continue;
        int idx = unit.selectOldestReadyInstruction(unit.name);
        if (idx != -1) {
            auto& slot = unit.RS[unit.name][idx];
            if (!slot.in_pipeline && !unit.Pipeline.empty() &&
                unit.Pipeline.back() == std::nullopt) {
                slot.in_pipeline = true;
                unit.issueToPipeline(slot, cdb); // latency-1 dispatch; completes N+latency-1
            }
        }
    }

    // ── Step 3: Advance ALU pipelines (produce results → CDB) ──────────────────
    for (auto& unit : units) {
        if (unit.name == UnitType::LOADSTORE) continue;
        unit.advancePipeline(cdb); // pending_removals deferred; slots freed next cycle
    }

    // ── Step 4: Execute LSQ (single-decrement, in-order issue, 1 per cycle) ─────
    lsq.executeLSQCycle(cdb, Memory, ROB);

    // ── Step 5: Capture CDB → wake up RS/LSQ waiters ────────────────────────────
    // Happens AFTER issue so newly woken entries cannot be issued until next cycle.
    lsq.captureFromCDB_LSQ(cdb);
    for (auto& unit : units) {
        unit.captureFromCDB(cdb);
    }

    // ── Step 6: Update ROB from CDB ─────────────────────────────────────────────
    for (const Result& res : cdb.getResults()) {
        if (res.tag < (int)ROB.size()) {
            ROB[res.tag].readybit    = true;
            ROB[res.tag].reg_value   = res.value;
            ROB[res.tag].ready_cycle = clock_cycle; // commit gate uses this
            if (res.is_branch) {
                ROB[res.tag].branch_taken  = res.taken;
                ROB[res.tag].branch_target = res.target_pc;
            }
            if (res.has_exceptions) {
                ROB[res.tag].has_exception = true;
            }
        }
    }
}
bool Processor::stageCommit() {
    if (ROB.empty()) return true;

    ROBEntry& head = ROB[0];

    if (!head.readybit) return true;

    // Commit gate: cannot commit in the same cycle the result was produced
    // (matches reference: if (entry.ready_cycle == clock_cycle) return;)
    if (head.ready_cycle == clock_cycle) return true;

    // Check exception at commit
    if (head.has_exception) {
        exception = true;
        exception_inst_num = head.inst_pc + 1; // 1-indexed, saved before ROB flush
        ROB.clear();
        lsq.flush();
        fetch_buffer.clear();
        std::fill(RAT.begin(), RAT.end(), -1);
        return false; // treated like a flush → stageFetch will NOT run (avoids BP corrupting pc)
    }

    if(head.is_branch) {
        bool was_correct = (head.branch_taken == head.predicted_taken);
        bp.update(head.branch_pc, head.branch_target, head.branch_taken, was_correct);
        // If the branch was mispredicted we need to flush the pipeline and update the PC to the correct target
        if(!was_correct) {
            pc = head.branch_taken ? head.branch_target : (head.branch_pc + 1);
            ROB.clear(); lsq.flush(); fetch_buffer.clear();
            for(auto& unit : units) {
                for(auto& [u, slots] : unit.RS)
                    for(auto& slot : slots) {slot.busy = false; slot.in_pipeline = false;}
                for(auto& stage : unit.Pipeline) stage = std::nullopt;
            }
            std::fill(RAT.begin(), RAT.end(), -1);
       
            return false;
        }
    }
    // store instruction commit the store to memory
    if(head.inst_pc >= 0 && head.inst_pc < (int)inst_memory.size() &&
       inst_memory[head.inst_pc].op == OpCode::SW) {
        lsq.commitStore(Memory);
    }
    // for other instructions update the ARF and RAT
    int arch_reg_id = head.arch_reg_id;
    if(arch_reg_id > 0 && arch_reg_id < (int)ARF.size()) {
        ARF[arch_reg_id] = head.reg_value;
        if(RAT[arch_reg_id] == 0) RAT[arch_reg_id] = -1;
    }
    // Extract details for logging before erasing
    int log_pc = head.inst_pc;
    int log_val = head.reg_value;

    // remove the instruction from the ROB and update the RAT 
    ROB.erase(ROB.begin());
    lsq.decrementTags();
    for(auto& rat_entry : RAT)
        if(rat_entry > 0) rat_entry--;

    for(auto& unit : units) {
        unit.decrementPendingTags();
        for(auto& [u, slots] : unit.RS)
            for(auto& slot : slots) if(slot.busy) {
                if(slot.src1_tag > 0) slot.src1_tag--;
                if(slot.src2_tag > 0) slot.src2_tag--;
                if(slot.dest_rob_id > 0) slot.dest_rob_id--;
            }
        for(auto& stage : unit.Pipeline)
            if(stage.has_value() && stage->tag > 0) stage->tag--;
    }

    //cout << clock_cycle << ": " << "Committed instruction at PC " << log_pc << " updating ARF x" << arch_reg_id << " to value " << log_val << endl;
    return true;
}
bool Processor::step() {
    // Stage order matches reference exactly:
    // Execute → Decode → Commit → Fetch → clock_cycle++
    stageExecuteAndBroadcast();
    stageDecode();
    bool pipeline_not_flushed = stageCommit();
    if (pipeline_not_flushed) {
        stageFetch();
    }

    //debugPrintCycle();

    clock_cycle++;

    if (exception) return false;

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
        std::cout << "EXCEPTION raised by instruction " << exception_inst_num << std::endl;
    }
    std::cout << "Branch Predictor Stats: " << bp.correct_predictions << "/" << bp.total_branches << " correct.\n";
    // Print memory 50 values per line to match expected ans file format
    /*for (int i = 0; i < (int)Memory.size(); i++) {
        std::cout << Memory[i];
        if ((i + 1) % 50 == 0 || i + 1 == (int)Memory.size())
            std::cout << "\n";
        else
            std::cout << " ";
    }*/
}
void Processor::debugPrintCycle() {
auto getOpName = [](OpCode op) -> std::string {
switch(op) {
case OpCode::ADD: return "ADD"; case OpCode::SUB: return "SUB";
case OpCode::LW: return "LW"; case OpCode::SW: return "SW";
case OpCode::BEQ: return "BEQ"; case OpCode::BNE: return "BNE";
case OpCode::SLT: return "SLT"; case OpCode::J: return "J";
case OpCode::ADDI:return "ADDI";case OpCode::MUL: return "MUL";
case OpCode::DIV: return "DIV"; case OpCode::AND: return "AND";
case OpCode::OR: return "OR"; case OpCode::XOR: return "XOR";
default: return "OP_" + std::to_string((int)op);
}
};

std::cout << "\n" << std::string(60, '=') << "\n";
std::cout << " CYCLE: " << clock_cycle << " | PC: " << pc << " | Exception: " << (exception ? "YES" : "NO") << "\n";
std::cout << std::string(60, '-') << "\n";

// --- FETCH & DECODE ---
std::cout << std::left << std::setw(12) << "[FETCH]" ;
if (pc > 0 && pc <= (int)inst_memory.size()) {
auto& last_fetch = inst_memory[pc-1];
std::cout << "Fetched: [PC=" << last_fetch.pc << " " << getOpName(last_fetch.op) << "]";
} else {
std::cout << "Idle / Out of bounds";
}
std::cout << "\n";

std::cout << std::left << std::setw(12) << "[BUFFER]";
if (fetch_buffer.empty()) std::cout << "empty";
else {
for(auto& inst : fetch_buffer)
std::cout << "[" << getOpName(inst.op) << " PC=" << inst.pc << "] ";
}
std::cout << "\n";

// --- RAT ---
std::cout << std::left << std::setw(12) << "[RAT]";
bool renamed = false;
for (int i = 0; i < (int)RAT.size(); i++) {
if (RAT[i] != -1) {
std::cout << "x" << i << "->ROB[" << RAT[i] << "] ";
renamed = true;
}
}
if (!renamed) std::cout << "All registers in ARF";
std::cout << "\n";

// --- ROB ---
std::cout << std::left << std::setw(12) << "[ROB]";
if (ROB.empty()) std::cout << "empty";
else {
for (int i = 0; i < (int)ROB.size(); i++) {
std::cout << i << ":[" << (ROB[i].readybit ? "R" : "W")
<< " p" << ROB[i].inst_pc << "->x" << ROB[i].arch_reg_id << "=" << ROB[i].reg_value << "] ";
if(i == 4) { std::cout << "\n "; } // Wrap if long
}
}
std::cout << "\n";

// --- EXECUTION UNITS ---
const char* unitNames[] = {"ADDER","MULT","DIV","BRANCH","LOGIC"};
UnitType types[] = {UnitType::ADDER, UnitType::MULTIPLIER, UnitType::DIVIDER, UnitType::BRANCH, UnitType::LOGIC};
for (int i = 0; i < 5; i++) {
auto* unit = findExecutionUnitByType(units, types[i]);
if (!unit) continue;

auto& rs = unit->RS[types[i]];
bool active = false;
for (auto& s : rs) if (s.busy) active = true;
for (auto& p : unit->Pipeline) if (p.has_value()) active = true;

if (active) {
std::cout << std::left << std::setw(12) << ("[" + std::string(unitNames[i]) + "]");
// Show RS
std::cout << "RS: ";
for (auto& s : rs) {
if (!s.busy) continue;
std::cout << "{T" << s.dest_rob_id << " " << getOpName(s.op);
std::cout << (s.src1_ready ? " v" : " t") << (s.src1_ready ? std::to_string(s.src1_value) : std::to_string(s.src1_tag));
std::cout << (s.src2_ready ? " v" : " t") << (s.src2_ready ? std::to_string(s.src2_value) : std::to_string(s.src2_tag));
std::cout << "} ";
}
// Show Pipe
std::cout << " | Pipe: ";
for (auto& stage : unit->Pipeline) {
if (stage.has_value()) std::cout << "[T" << stage->r1 << stage->r2  << ":" << getOpName(stage->op) << "] ";
else std::cout << "[--] ";
}
std::cout << "\n";
}
}

// --- LSQ ---
if (!lsq.isEmpty()) {
std::cout << std::left << std::setw(12) << "[LSQ]";
lsq.debugPrint();
}

// --- CDB ---
std::cout << std::left << std::setw(12) << "[CDB]";
auto& res = cdb.getResults();
if (res.empty()) std::cout << "idle";
else {
for (auto& r : res) {
std::cout << "Broadcast: [ROB " << r.tag << " = " << r.value << (r.has_exceptions ? " EXC!" : "") << "] ";
}
}
std::cout << "\n" << std::string(60, '=') << "\n";
}