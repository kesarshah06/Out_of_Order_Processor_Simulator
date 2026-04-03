#pragma once
#include "Basics.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <iostream>

Instruction handleInst(const std::string& line,
                       std::vector<Instruction>& inst_memory,
                       std::unordered_map<std::string,int>& label_to_pc,
                       std::unordered_map<std::string,int>& label_to_mem);

void handleMemory    (const std::string& line, int index,
                      std::vector<int>& Memory, int& memIndex);
void handleArithmatic(const std::string& line, int index, Instruction& currInst);
void handleImmediate (const std::string& line, int index, Instruction& currInst);
void handleLoadStore (const std::string& line, int index, Instruction& currInst,
                      std::unordered_map<std::string,int>& label_to_mem);
void handleBranch    (const std::string& line, int index, Instruction& currInst,
                      std::unordered_map<std::string,int>& label_to_pc);
void handleJump      (const std::string& line, int index, Instruction& currInst,
                      std::unordered_map<std::string,int>& label_to_pc);
bool     isBranch    (const Instruction& inst);
UnitType getUnitType (const Instruction& inst);