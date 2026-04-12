#include "helpers.h"
using namespace std;

void handleMemory(const std::string& line, int index, std::vector<int>& Memory, int& memIndex) {
    int currVal = 0;
    bool inVal = false;
    bool startofLine = false;
    for(int i=index+1; i<line.size(); i++) {
        if(!startofLine && (line[i]==' ' || line[i]=='\t' || line[i]=='\n')) continue;
        else if(!startofLine) startofLine = true;
        if(line[i] == '#') break; // comment, ignore rest of line
        if(line[i] == ' ' || line[i] == '\t' || line[i] == '\n') {
            if(inVal) {
                Memory[memIndex] = currVal;
                memIndex++;
                inVal = false;
                currVal = 0;
                continue;
            }
        }
        else {
            inVal = true;
            currVal = currVal*10 + (line[i] - '0');
        }
    }
    if(inVal) {
        Memory[memIndex] = currVal;
        memIndex++;
    }
}

Instruction handleInst(const std::string& line, std::vector<Instruction>& inst_memory, std::unordered_map<std::string, int>& label_to_pc, std::unordered_map<std::string, int>& label_to_mem) {
    Instruction currInst;
    std::string opcode = "";
    bool gotOpcode = false;
    int pc = inst_memory.size();
    bool startofLine = false;
    currInst.dest = currInst.src1 = currInst.src2 = -1;
    currInst.imm = 0;

    for(int i=0; i<line.size(); i++) {
        if(!startofLine && (line[i]==' ' || line[i]=='\t' || line[i]=='\n')) continue;
        else if(!startofLine) startofLine = true;
        if(line[i] == '#') break; // comment, ignore rest of line
        if(line[i] == ' ' || line[i] == '\t' || line[i] == '\n') {
            for(char& c : opcode) c = tolower(c);
            //cout << "Opcode: " << opcode << endl;
            if(opcode == "add") {
                currInst.op = OpCode::ADD;
                // parse dest, src1, src2
                handleArithmatic(line, i, currInst);
            }
            else if(opcode == "sub") {
                currInst.op = OpCode::SUB;
                // parse dest, src1, src2
            handleArithmatic(line, i, currInst);
            }
            else if(opcode == "mul") {
                currInst.op = OpCode::MUL;
                // parse dest, src1, src2
                handleArithmatic(line, i, currInst);
            }
            else if(opcode == "div") {
                currInst.op = OpCode::DIV;
                // parse dest, src1, src2
                handleArithmatic(line, i, currInst);
            }
            else if(opcode == "rem") {
                currInst.op = OpCode::REM;
                // parse dest, src1, src2
                handleArithmatic(line, i, currInst);
            }
            else if(opcode == "addi") {
                currInst.op = OpCode::ADDI;
                // parse dest, src1, imm
                handleImmediate(line, i, currInst);
            }
            else if(opcode == "lw") {
                currInst.op = OpCode::LW;
                // parse dest, imm(src1)
                handleLoadStore(line, i, currInst, label_to_mem);
            }
            else if(opcode == "sw") {
                currInst.op = OpCode::SW;
                // parse src2, imm(src1)
                handleLoadStore(line, i, currInst, label_to_mem);
            }
            else if(opcode == "beq") {
                currInst.op = OpCode::BEQ;
                // parse src1, src2, label
                handleBranch(line, i, currInst, label_to_pc);
            }
            else if(opcode == "bne") {
                currInst.op = OpCode::BNE;
                // parse src1, src2, label
                handleBranch(line, i, currInst, label_to_pc);
            }
            else if(opcode == "blt") {
                currInst.op = OpCode::BLT;
                // parse src1, src2, label
                handleBranch(line, i, currInst, label_to_pc);
            }
            else if(opcode == "ble") {
                currInst.op = OpCode::BLE;
                // parse src1, src2, label
                handleBranch(line, i, currInst, label_to_pc);
            }
            else if(opcode == "j") {
                currInst.op = OpCode::J;
                // parse label
                handleJump(line, i, currInst, label_to_pc);
            }
            else if(opcode == "slt") {
                currInst.op = OpCode::SLT;
                // parse dest, src1, src2
                handleArithmatic(line, i, currInst);    
            }
            else if(opcode == "slti") {
                currInst.op = OpCode::SLTI;
                // parse dest, src1, imm
                handleImmediate(line, i, currInst);
            }
            else if(opcode == "and") {
                currInst.op = OpCode::AND;
                // parse dest, src1, src2
                handleArithmatic(line, i, currInst);    
            }
            else if(opcode == "or") {
                currInst.op = OpCode::OR;
                // parse dest, src1, src2
                handleArithmatic(line, i, currInst);    
            }
            else if(opcode == "xor") {
                currInst.op = OpCode::XOR;
                // parse dest, src1, src2
                handleArithmatic(line, i, currInst);    
            }
            else if(opcode == "andi") {
                currInst.op = OpCode::ANDI;
                // parse dest, src1, imm
                handleImmediate(line, i, currInst);
            }
            else if(opcode == "ori") {
                currInst.op = OpCode::ORI;
                // parse dest, src1, imm
                handleImmediate(line, i, currInst);
            }
            else if(opcode == "xori") {
                currInst.op = OpCode::XORI;
                // parse dest, src1, imm
                handleImmediate(line, i, currInst);
            }
            currInst.pc = pc;
            break;
        }
        if(line[i] != ' ' && line[i] != '\t' && line[i] != '\n') opcode += line[i];
    }
    
    return currInst;
}

void handleArithmatic(const string& line, int index, Instruction& currInst) {
    // parse dest, src1, src2
    string currNum = "";
    int numCount = 0;
    for(int i=index; i<line.size(); i++) {
        if(line[i] == '#') break; // comment, ignore rest of line
        if(line[i] == ' ' || line[i] == '\t' || line[i] == '\n' || line[i] == ',' ) {
            if(currNum != "") {
                if(numCount == 0) {
                    currInst.dest = stoi(currNum);
                }
                else if(numCount == 1) {
                    currInst.src1 = stoi(currNum);
                }
                else if(numCount == 2) {
                    currInst.src2 = stoi(currNum);
                }
                currNum = "";
                numCount++;
            }
        }
        else {
            if(line[i] != 'x' && line[i] != ' '  && line[i] != '\n') currNum += line[i];
        }
        if(numCount == 3) break;
    }
    if(currNum != "") {
        if(numCount == 0) currInst.dest = stoi(currNum);
        else if(numCount == 1) currInst.src1 = stoi(currNum);
        else if(numCount == 2) currInst.src2 = stoi(currNum);
    }

}

void handleImmediate(const string& line, int index, Instruction& currInst) {
    // parse dest, src1, imm
    string currNum = "";
    int numCount = 0;
    for(int i=index; i<line.size(); i++) {
        if(line[i] == '#') break; // comment, ignore rest of line
        if(line[i] == ' ' || line[i] == '\t' || line[i] == '\n' || line[i] == ',' ) {
            if(currNum != "") {
                if(numCount == 0) {
                    currInst.dest = stoi(currNum);
                }
                else if(numCount == 1) {
                    currInst.src1 = stoi(currNum);
                }
                else if(numCount == 2) {
                    currInst.imm = stoi(currNum);
                }
                currNum = "";
                numCount++;
            }
        }
        else {
            if(line[i] != 'x' && line[i] != ' '  && line[i] != '\n') currNum += line[i];
        }
        if(numCount == 3) break;
    }
    if(currNum != "") {
        if(numCount == 0) currInst.dest = stoi(currNum);
        else if(numCount == 1) currInst.src1 = stoi(currNum);
        else if(numCount == 2) currInst.imm = stoi(currNum);
    }
}

void handleLoadStore(const string& line, int index, Instruction& currInst, unordered_map<string, int>& label_to_mem) {
    // parse dest/src2, imm(src1)
    string currNum = "";
    int numCount = 0;
    string immStr = "";
    for(int i=index; i<line.size(); i++) {
        if(line[i] == '#') break; // comment, ignore rest of line
        if(line[i] == ' ' || line[i] == '\t' || line[i] == '\n' || line[i] == ')' || line[i] == '(' || line[i] == ',') {
            if(numCount == 0) {
                if(currNum != "") {
                    if(currInst.op == OpCode::LW) currInst.dest = stoi(currNum);
                    else currInst.src2 = stoi(currNum);
                    currNum = "";
                    numCount++;
                }
            }
            else if(numCount == 1) {
                if(immStr != "") {
                    if(isdigit(immStr[0]) || immStr[0] == '-') {
                        currInst.imm = stoi(immStr);
                    }
                    else {
                        currInst.imm = label_to_mem[immStr];
                    }
                    immStr = "";
                    numCount++;
                }
            }
            else if(numCount == 2) {
                if(currNum != "") {
                    currInst.src1 = stoi(currNum);
                    currNum = "";
                    numCount++;
                }
            }
        }
        else {
            if(line[i] != 'x' && line[i] != ' '  && line[i] != '\n' && numCount != 1) currNum += line[i];
            else if(numCount == 1) immStr += line[i];
        }
        if(numCount == 3) break;
    }
    if(numCount == 2 && immStr != "") {
        currInst.imm = label_to_mem[immStr];
    }
    if(numCount == 0 && currNum != "") {
        currInst.src2 = stoi(currNum);
    }
    else if(numCount == 1 && currNum != "") {
        currInst.src1 = stoi(currNum);
    }

}

void handleBranch(const string& line, int index, Instruction& currInst, unordered_map<string, int>& label_to_pc) {
    // parse src1, src2, label
    string currNum = "";
    int numCount = 0;
    string label = "";
    for(int i=index; i<line.size(); i++) {
        if(line[i] == '#') break; // comment, ignore rest of line
        if(line[i] == ' ' || line[i] == '\t' || line[i] == '\n' || line[i] == ')' || line[i] == '(' || line[i] == ',') {
            if(numCount == 0) {
                if(currNum != "") {
                    currInst.src1 = stoi(currNum);
                    currNum = "";
                    numCount++;
                }
            }
            else if(numCount == 2) {
                if(label != "") {
                    if(label_to_pc.find(label) != label_to_pc.end()) {
                        currInst.imm = label_to_pc[label];
                    }
                    else {
                        currInst.imm =  -1;// need to set to the next available PC in case label is defined later in the code
                            
                    }
                    label = "";
                    numCount++;
                }
            }
            else if(numCount == 1) {
                if(currNum != "") {
                    currInst.src2 = stoi(currNum);
                    currNum = "";
                    numCount++;
                }
            }
        }
        else {
            if(line[i] != 'x' && line[i] != ' '  && line[i] != '\n' && numCount != 2) currNum += line[i];
            else if(numCount == 2 && line[i] != ',' && line[i] != ' ' && line[i] != '\t' && line[i] != '\n') label += line[i];
        }
        if(numCount == 3) break;
    }
    if(numCount == 2 && label != "") {
        currInst.imm = label_to_pc[label];
    }
}

void handleJump(const string& line, int index, Instruction& currInst, unordered_map<string, int>& label_to_pc) {
    // parse label
    string label = "";
    for(int i=index; i<line.size(); i++) {
        if(line[i] == '#') break; // comment, ignore rest of line
        if(line[i] == ' ' || line[i] == '\t' || line[i] == '\n') {
            if(label != "") {
                currInst.imm = label_to_pc[label];
                label = "";
            }
        }
        else {
            if(line[i] != ' '  && line[i] != '\n') label += line[i];
        }
    }
    if(label != "") {
        currInst.imm = label_to_pc[label];
    }
}

bool isBranch(const Instruction& inst) {
    return (inst.op == OpCode::BEQ || inst.op == OpCode::BNE || inst.op == OpCode::BLT || inst.op == OpCode::BLE);
}

UnitType getUnitType(const Instruction& inst) {
    if(inst.op == OpCode::ADD || inst.op == OpCode::SUB || inst.op == OpCode::SLT || inst.op == OpCode::ADDI || inst.op == OpCode::SLTI) {
        return UnitType::ADDER;
    }
    else if(inst.op == OpCode::MUL) {
        return UnitType::MULTIPLIER;
    }
    else if(inst.op == OpCode::DIV || inst.op == OpCode::REM) {
        return UnitType::DIVIDER;
    }
    else if(inst.op == OpCode::LW || inst.op == OpCode::SW) {
        return UnitType::LOADSTORE;
    }
    else if(isBranch(inst) || inst.op == OpCode::J) {
        return UnitType::BRANCH;
    }
    else if(inst.op == OpCode::AND || inst.op == OpCode::OR || inst.op == OpCode::XOR || inst.op == OpCode::ANDI || inst.op == OpCode::ORI || inst.op == OpCode::XORI) {
        return UnitType::LOGIC; // can be handled by adder unit
    }
    // default case (should not happen for valid instructions)
    return UnitType::ADDER;
}

