#include "Processor.h"
#include "helpers.h"
using namespace std;

static ExecutionUnit* findExecutionUnitByType(std::vector<ExecutionUnit>& units, UnitType type) {
    for (auto& unit : units) {
        if (unit.name == type) {
            return &unit;
        }
    }
    return nullptr;
}

Processor::Processor(ProcessorConfig& config) {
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
}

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

void Processor::flush() {};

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
    UnitType unit = getUnitType(inst);
    ExecutionUnit* target_unit = findExecutionUnitByType(units, unit);
    if (target_unit == nullptr) {
        return;
    }

    if(ROB.size() >= rob_size) {
        return; // stall if ROB is full
    }

    //cout << "Fetched instruction: " << inst.op << endl;
    //cout << "Fetch buffer size: " << fetch_buffer.size() << endl;
    //cout << "PC after fetch: " << pc << endl;
    // after fetching, we will have the instruction in the fetch buffer and we will process it in the decode stage
    ROBEntry newROBEntry;
    newROBEntry.validbit = true;
    newROBEntry.readybit = false;
    newROBEntry.arch_reg_id = inst.dest;
    newROBEntry.reg_value = 0; // will be updated when the instruction is executed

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
    }

    if(inst.op == OpCode::SW) {
        if(RAT[inst.src2] == -1) {
            newRSEntry.src2_value = ARF[inst.src2];
            newRSEntry.src2_ready = true;
        }
        else {
            newRSEntry.src2_tag = RAT[inst.src2];
            newRSEntry.src2_ready = false;
        }
    }

    if (inst.dest != -1 && inst.dest != 0 &&
        inst.op != OpCode::SW &&
        !isBranch(inst)) {

        RAT[inst.dest] = ROB.size(); // rename the destination register to the new ROB entry
    }

    const bool dispatched = target_unit->addToRS(
        inst,
        newRSEntry.dest_rob_id,
        newRSEntry.src1_value,
        newRSEntry.src1_ready,
        newRSEntry.src2_value,
        newRSEntry.src2_ready
    );
    if (!dispatched) {
        return; // selected unit RS is full, stall decode
    }

    fetch_buffer.erase(fetch_buffer.begin()); // remove the instruction from fetch buffer
    ROB.push_back(newROBEntry); // add the instruction to the ROB
};

void Processor::stageExecuteAndBroadcast() {};

void Processor::stageCommit() {};

bool Processor::step() {
    clock_cycle++;
    stageCommit();
    stageExecuteAndBroadcast();
    stageDecode();
    stageFetch();
    // halt when pipeline is drained and no more instructions
    bool done = fetch_buffer.empty() &&
                ROB.empty() &&
                pc >= (int)inst_memory.size();
    return !done;
}

void Processor::dumpArchitecturalState() {
    std::cout << "\n=== ARCHITECTURAL STATE (CYCLE " << clock_cycle << ") ===\n";
    for (int i = 0; i < ARF.size(); i++) {
        std::cout << "x" << i << ": " << std::setw(4) << ARF[i] << " | ";
        if ((i+1) % 8 == 0) std::cout << std::endl;
    }
    if (exception) {
        std::cout << "EXCEPTION raised by instruction " << pc + 1 << std::endl;
    }
    std::cout << "Branch Predictor Stats: " << bp.correct_predictions << "/" << bp.total_branches << " correct.\n";
}
