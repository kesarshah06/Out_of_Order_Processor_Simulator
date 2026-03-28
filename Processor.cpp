#include "Processor.h"
#include "helpers.h"
using namespace std;

Processor::Processor(ProcessorConfig& config) {
    pc = 0;
    clock_cycle = 0;
    ARF.resize(config.num_regs, 0);
    Memory.resize(config.mem_size);

    // Instantiate Hardware Units
    // Adder
    // Multiplier
    // Divider
    // Branch Computation
    // Bitwise Logic
    // Load-Store Unit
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
                label_to_mem[currentTag] = Memory.size();
                handleMemory(line, i, Memory);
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

void Processor::stageFetch() {};

void Processor::stageDecode() {};

void Processor::stageExecuteAndBroadcast() {};

void Processor::stageCommit() {};

bool Processor::step() {
    clock_cycle++;
    return true; // return false if CPU has no more to do after this cycle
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