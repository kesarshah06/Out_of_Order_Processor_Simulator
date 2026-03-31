#pragma once
#include <iostream>
#include <vector>
#include <string>
#include "Basics.h"

class LoadStoreQueue {
public:
    // LSQ reservation station
    int latency;
    
    bool has_result = false; // result flag
    bool has_exception = false; // exception flag
    int store_data = 0;
    //dependency handling
    void capture(int tag, int val);
    void captureFromCDB(const CommonDataBus& cdb);
    bool isReady(int index) const;
    //core cycle
    void executeCycle(std::vector<int>& Memory);
    //queue helpers
    void addToLSQ(const Instruction& instr, int rob_tag);
    bool hasFreeEntry() const;
    bool isEmpty() const;
    int getHeadIndex() const;
    void popHead();
    //execution helpers
    void executeLoad(int index, std::vector<int>& Memory, CommonDataBus& cdb);
    void executeStore(int index);
    
};